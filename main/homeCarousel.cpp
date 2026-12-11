// Touch 2.0 home carousel.
// One full-screen layer with six views. Tap the screen to go to the next view.
// Layout numbers come from the approved "Look2" design boards (800x480).
#include <Arduino.h>
#include <TimeLib.h>
#include <lvgl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "homeCarousel.h"
#include "UIScreens.h"
#include "UIHandler.h"
#include "UIThemes.h"
#include "BAP.h"
#include "mempoolAPI.h"
#include "lvgl_port_v8.h"

namespace {

// Layout (px). Text is placed by its baseline.
const lv_coord_t kScreenW = 800;
const lv_coord_t kScreenH = 480;
const lv_coord_t kTitleBaseline = 102;
const lv_coord_t kHeroBaseline = 264;
const lv_coord_t kHeroSmallBaseline = 252;  // 112 px date sits in the same band as the 144 px numbers
const lv_coord_t kDetailBaseline = 338;
const lv_coord_t kFooterBaseline = 448;
const lv_coord_t kUnitGap = 12;
const lv_coord_t kBarW = 320;
const lv_coord_t kBarH = 4;
const lv_coord_t kBarY = 374;
const lv_coord_t kFooterGap = 12;
const lv_coord_t kDotSize = 12;
const lv_coord_t kMenuTouch = 72;
const uint32_t kHalvingInterval = 210000;
const uint32_t kSecondsPerBlock = 600;
const uint32_t kTimeIsSet = 946684800;  // 2000-01-01; before this, SNTP has not set the clock

lv_obj_t* root = nullptr;
lv_obj_t* titleLabel = nullptr;
lv_obj_t* heroLabel = nullptr;
lv_obj_t* unitLabel = nullptr;
lv_obj_t* detailLabel = nullptr;
lv_obj_t* barTrack = nullptr;
lv_obj_t* barFill = nullptr;
lv_obj_t* footerDot = nullptr;
lv_obj_t* footerStatus = nullptr;
lv_obj_t* footerHashrate = nullptr;
lv_obj_t* footerTemp = nullptr;
homeView_t currentView = HOME_VIEW_TIME;

struct ViewText {
    char title[24];
    char hero[20];
    char unit[8];
    char detail[64];
    int barPercentX10;   // -1: no bar
    bool smallHero;      // use the 112 px font
};

lv_coord_t topForBaseline(const lv_font_t* font, lv_coord_t baseline)
{
    return baseline - (font->line_height - font->base_line);
}

lv_coord_t textWidth(const char* text, const lv_font_t* font, lv_coord_t letterSpace)
{
    lv_point_t size;
    lv_txt_get_size(&size, text, font, letterSpace, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t color)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
    lv_label_set_text(label, "");
    return label;
}

lv_obj_t* makeRect(lv_obj_t* parent, lv_coord_t w, lv_coord_t h, lv_color_t color)
{
    lv_obj_t* rect = lv_obj_create(parent);
    lv_obj_remove_style_all(rect);
    lv_obj_set_size(rect, w, h);
    lv_obj_set_style_bg_color(rect, color, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(rect, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return rect;
}

// 98450 -> "98,450"
void withCommas(char* out, size_t n, uint32_t value)
{
    char digits[16];
    snprintf(digits, sizeof digits, "%lu", (unsigned long)value);
    size_t len = strlen(digits), o = 0;
    for (size_t i = 0; i < len && o + 2 < n; ++i) {
        out[o++] = digits[i];
        if ((len - i - 1) % 3 == 0 && i + 1 < len) out[o++] = ',';
    }
    out[o] = '\0';
}

// 1.09e14 -> "109" + "T". Three significant digits.
void scaled(double value, char* number, size_t n, char* prefix)
{
    static const char kPrefix[] = {'\0', 'k', 'M', 'G', 'T', 'P', 'E', 'Z'};
    int i = 0;
    while (value >= 1000.0 && i < 7) { value /= 1000.0; ++i; }
    if (value >= 100.0) snprintf(number, n, "%d", (int)lround(value));
    else if (value >= 10.0) snprintf(number, n, "%.1f", value);
    else snprintf(number, n, "%.2f", value);
    *prefix = kPrefix[i];
}

// "48.2M" -> "48.2" and "M"
void splitDiff(const char* in, char* number, size_t n, char* suffix, size_t sn)
{
    size_t i = 0;
    while (in[i] && (isdigit((unsigned char)in[i]) || in[i] == '.') && i + 1 < n) { number[i] = in[i]; ++i; }
    number[i] = '\0';
    while (in[i] == ' ') ++i;
    snprintf(suffix, sn, "%s", in + i);
}

void upper(char* s)
{
    for (; *s; ++s) *s = (char)toupper((unsigned char)*s);
}

void fillView(homeView_t view, ViewText& t)
{
    memset(&t, 0, sizeof t);
    t.barPercentX10 = -1;
    MempoolApiState* api = getMempoolState();
    const bool timeSet = now() >= kTimeIsSet;

    switch (view) {
    case HOME_VIEW_TIME: {
        if (!timeSet) {
            snprintf(t.title, sizeof t.title, "TIME");
            snprintf(t.hero, sizeof t.hero, "--:--");
            snprintf(t.detail, sizeof t.detail, "Syncing time");
            break;
        }
        static const char* const kDays[] = {"", "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
        uint8_t w = weekday();
        snprintf(t.title, sizeof t.title, "%s", w <= 7 ? kDays[w] : "");
        snprintf(t.hero, sizeof t.hero, "%d:%02d", hourFormat12(), minute());
        snprintf(t.unit, sizeof t.unit, "%s", isAM() ? "AM" : "PM");
        snprintf(t.detail, sizeof t.detail, "%s %d, %d", monthStr(month()), day(), year());
        break;
    }
    case HOME_VIEW_PRICE: {
        snprintf(t.title, sizeof t.title, "USD/BTC");
        if (!api->priceValid || api->priceUSD == 0) {
            snprintf(t.hero, sizeof t.hero, "$--");
            break;
        }
        char price[16];
        withCommas(price, sizeof price, api->priceUSD);
        snprintf(t.hero, sizeof t.hero, "$%s", price);
        // 1000 sats = price / 100,000 dollars
        uint32_t cents = (api->priceUSD + 500) / 1000;
        snprintf(t.detail, sizeof t.detail, "1000 sats = ~$%lu.%02lu", (unsigned long)(cents / 100), (unsigned long)(cents % 100));
        break;
    }
    case HOME_VIEW_NETWORK_HASHRATE: {
        snprintf(t.title, sizeof t.title, "NETWORK HASHRATE");
        if (!api->networkHashrateValid || api->networkHashrate <= 0) {
            snprintf(t.hero, sizeof t.hero, "--");
        } else {
            char prefix;
            scaled(api->networkHashrate, t.hero, sizeof t.hero, &prefix);
            snprintf(t.unit, sizeof t.unit, "%cH/s", prefix);
        }
        if (api->blockHeightValid && api->blockHeight > 0) {
            char height[16];
            withCommas(height, sizeof height, api->blockHeight);
            snprintf(t.detail, sizeof t.detail, "Block %s", height);
        }
        break;
    }
    case HOME_VIEW_BEST_DIFFICULTY: {
        snprintf(t.title, sizeof t.title, "BEST DIFFICULTY");
        char number[16], suffix[8];
        splitDiff(IncomingData.mining.bestDiff, number, sizeof number, suffix, sizeof suffix);
        if (number[0] == '\0') {
            snprintf(t.hero, sizeof t.hero, "--");
        } else {
            snprintf(t.hero, sizeof t.hero, "%s", number);
            snprintf(t.unit, sizeof t.unit, "%s", suffix);
        }
        splitDiff(IncomingData.mining.sessionDiff, number, sizeof number, suffix, sizeof suffix);
        if (number[0] != '\0') snprintf(t.detail, sizeof t.detail, "Session best %s %s", number, suffix);
        break;
    }
    case HOME_VIEW_DIFFICULTY: {
        snprintf(t.title, sizeof t.title, "DIFFICULTY");
        if (!api->networkDifficultyValid || api->networkDifficulty <= 0) {
            snprintf(t.hero, sizeof t.hero, "--");
            break;
        }
        char prefix;
        scaled(api->networkDifficulty, t.hero, sizeof t.hero, &prefix);
        snprintf(t.unit, sizeof t.unit, "%c", prefix);
        if (api->difficultyChangePercentValid && api->remainingTimeToDifficultyAdjustmentValid) {
            long days = lround(api->remainingTimeToDifficultyAdjustment / 86400.0);
            if (days < 1) snprintf(t.detail, sizeof t.detail, "%+.1f%% in less than 1 day", api->difficultyChangePercent);
            else snprintf(t.detail, sizeof t.detail, "%+.1f%% in %ld %s", api->difficultyChangePercent, days, days == 1 ? "day" : "days");
        }
        if (api->difficultyProgressPercentValid) t.barPercentX10 = (int)lround(api->difficultyProgressPercent * 10.0);
        break;
    }
    case HOME_VIEW_HALVING: {
        snprintf(t.title, sizeof t.title, "NEXT HALVING");
        t.smallHero = true;
        if (!api->blockHeightValid || api->blockHeight == 0) {
            snprintf(t.hero, sizeof t.hero, "--");
            break;
        }
        uint32_t inEpoch = api->blockHeight % kHalvingInterval;
        uint32_t blocksLeft = kHalvingInterval - inEpoch;
        uint32_t secondsLeft = blocksLeft * kSecondsPerBlock;   // estimate: 10 minutes per block
        unsigned long daysLeft = secondsLeft / 86400UL;
        int percentX10 = (int)(((uint64_t)inEpoch * 1000 + kHalvingInterval / 2) / kHalvingInterval);
        if (timeSet) {
            tmElements_t tm;
            breakTime(now() + secondsLeft, tm);
            char mon[4];
            snprintf(mon, sizeof mon, "%s", monthShortStr(tm.Month));
            upper(mon);
            snprintf(t.hero, sizeof t.hero, "%.3s %d", mon, tmYearToCalendar(tm.Year));
        } else {
            snprintf(t.hero, sizeof t.hero, "--");
        }
        snprintf(t.detail, sizeof t.detail, "%lu days left, %d.%d%% of epoch complete", daysLeft, percentX10 / 10, percentX10 % 10);
        t.barPercentX10 = percentX10;
        break;
    }
    default:
        break;
    }
}

void setText(lv_obj_t* label, const char* text)
{
    // Do not invalidate the label when the text is the same.
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

void layoutFooter(const touch2Palette_t* pal)
{
    const float hashrate = IncomingData.mining.hashrate;
    const bool mining = hashrate > 0;
    char buf[24];

    lv_obj_set_style_bg_color(footerDot, mining ? pal->statusOk : pal->statusBad, LV_PART_MAIN);
    setText(footerStatus, mining ? "Mining" : "Not mining");
    if (hashrate >= 1000) snprintf(buf, sizeof buf, "%.2f TH/s", hashrate / 1000.0f);
    else snprintf(buf, sizeof buf, "%d GH/s", (int)lroundf(hashrate));
    setText(footerHashrate, buf);
    snprintf(buf, sizeof buf, "%d\xC2\xB0""C", (int)IncomingData.monitoring.temperatures[0]);
    setText(footerTemp, buf);

    const lv_font_t* font = getCurrentTheme()->fontMedium16;
    lv_coord_t wStatus = textWidth(lv_label_get_text(footerStatus), font, 0);
    lv_coord_t wHash = textWidth(lv_label_get_text(footerHashrate), font, 0);
    lv_coord_t wTemp = textWidth(lv_label_get_text(footerTemp), font, 0);
    lv_coord_t total = kDotSize + kFooterGap + wStatus + kFooterGap + wHash + kFooterGap + wTemp;
    lv_coord_t x = (kScreenW - total) / 2;
    lv_coord_t y = topForBaseline(font, kFooterBaseline);
    // Dot centre sits on the x-height middle of the text.
    lv_obj_set_pos(footerDot, x, kFooterBaseline - 7 - kDotSize / 2);
    x += kDotSize + kFooterGap;
    lv_obj_set_pos(footerStatus, x, y);
    x += wStatus + kFooterGap;
    lv_obj_set_pos(footerHashrate, x, y);
    x += wHash + kFooterGap;
    lv_obj_set_pos(footerTemp, x, y);
}

void render()
{
    if (!root) return;
    const uiTheme_t* theme = getCurrentTheme();
    const touch2Palette_t* pal = getTouch2Palette();
    ViewText t;
    fillView(currentView, t);

    // Title: spaced capitals, centred. The last letter also carries 4 px of space; shift to compensate.
    setText(titleLabel, t.title);
    lv_coord_t wTitle = textWidth(t.title, theme->fontMedium16, 4);
    lv_obj_set_pos(titleLabel, (kScreenW - wTitle) / 2, topForBaseline(theme->fontMedium16, kTitleBaseline));

    // Hero: the number is centred alone. The unit hangs to its right on the same baseline.
    const lv_font_t* heroFont = t.smallHero ? pal->fontExtraBold112 : theme->fontExtraBold144;
    if (lv_obj_get_style_text_font(heroLabel, LV_PART_MAIN) != heroFont) {
        lv_obj_set_style_text_font(heroLabel, heroFont, LV_PART_MAIN);
    }
    setText(heroLabel, t.hero);
    lv_coord_t wHero = textWidth(t.hero, heroFont, 0);
    lv_coord_t heroBaseline = t.smallHero ? kHeroSmallBaseline : kHeroBaseline;
    lv_coord_t xHero = (kScreenW - wHero) / 2;
    lv_obj_set_pos(heroLabel, xHero, topForBaseline(heroFont, heroBaseline));

    setText(unitLabel, t.unit);
    lv_obj_set_pos(unitLabel, xHero + wHero + kUnitGap, topForBaseline(theme->fontExtraBold56, heroBaseline));

    setText(detailLabel, t.detail);
    lv_coord_t wDetail = textWidth(t.detail, theme->fontMedium24, 0);
    lv_obj_set_pos(detailLabel, (kScreenW - wDetail) / 2, topForBaseline(theme->fontMedium24, kDetailBaseline));

    if (t.barPercentX10 < 0) {
        lv_obj_add_flag(barTrack, LV_OBJ_FLAG_HIDDEN);
    } else {
        int p = t.barPercentX10 > 1000 ? 1000 : t.barPercentX10;
        lv_obj_clear_flag(barTrack, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(barFill, (lv_coord_t)((kBarW * p + 500) / 1000));
    }

    layoutFooter(pal);
}

void onTap(lv_event_t*)
{
    currentView = (homeView_t)((currentView + 1) % HOME_VIEW_COUNT);
    render();
}

void onMenu(lv_event_t*)
{
    // The 2.0 menu is not built yet. Open the current settings screen.
    switchToScreen(activeScreenSettings);
}

}  // namespace

void homeCarousel(void)
{
    const uiTheme_t* theme = getCurrentTheme();
    const touch2Palette_t* pal = getTouch2Palette();

    // Full-screen layer above the status bar and the nav rail.
    root = lv_obj_create(screenObjs.background);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, kScreenW, kScreenH);
    lv_obj_set_pos(root, 0, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(root, pal->bgTop, LV_PART_MAIN);
    lv_obj_set_style_bg_grad_color(root, pal->bgBottom, LV_PART_MAIN);
    lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_VER, LV_PART_MAIN);
    // Test the sdkconfig value: include/lv_conf.h redefines LV_DITHER_GRADIENT in this file.
#ifdef CONFIG_LV_DITHER_GRADIENT
    lv_obj_set_style_bg_dither_mode(root, LV_DITHER_ORDERED, LV_PART_MAIN);
#endif
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(root, onTap, LV_EVENT_CLICKED, NULL);

    titleLabel = makeLabel(root, theme->fontMedium16, pal->muted);
    lv_obj_set_style_text_letter_space(titleLabel, 4, LV_PART_MAIN);
    heroLabel = makeLabel(root, theme->fontExtraBold144, pal->ink);
    unitLabel = makeLabel(root, theme->fontExtraBold56, pal->accent);
    detailLabel = makeLabel(root, theme->fontMedium24, pal->muted);

    barTrack = makeRect(root, kBarW, kBarH, pal->hairline);
    lv_obj_set_pos(barTrack, (kScreenW - kBarW) / 2, kBarY);
    barFill = makeRect(barTrack, 0, kBarH, pal->accent);
    lv_obj_set_pos(barFill, 0, 0);

    footerDot = makeRect(root, kDotSize, kDotSize, pal->statusOk);
    lv_obj_set_style_radius(footerDot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    footerStatus = makeLabel(root, theme->fontMedium16, pal->ink);
    footerHashrate = makeLabel(root, theme->fontMedium16, pal->muted);
    footerTemp = makeLabel(root, theme->fontMedium16, pal->muted);

    // Menu button, top right: three lines inside a 72 px touch area.
    lv_obj_t* menu = lv_obj_create(root);
    lv_obj_remove_style_all(menu);
    lv_obj_set_size(menu, kMenuTouch, kMenuTouch);
    lv_obj_set_pos(menu, kScreenW - kMenuTouch - 8, 4);
    lv_obj_clear_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(menu, onMenu, LV_EVENT_CLICKED, NULL);
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* line = makeRect(menu, 30, 3, pal->ink);
        // Screen position: right edge at 768 (32 px margin), lines at y 30, 39, 48.
        lv_obj_set_pos(line, kMenuTouch + 8 - 32 - 30, 26 + i * 9);
    }

    render();

    // UIHandler pauses and resumes this timer with the home screen.
    screenObjs.clockTimer = lv_timer_create([](lv_timer_t*) {
        if (lvgl_port_lock(10)) {
            render();
            lvgl_port_unlock();
        }
    }, 1000, NULL);
}

void homeCarouselShow(bool show)
{
    if (!root) return;
    if (show) {
        lv_obj_clear_flag(root, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(root);
        render();
    } else {
        lv_obj_add_flag(root, LV_OBJ_FLAG_HIDDEN);
    }
}

void homeCarouselSetView(homeView_t v)
{
    if (v >= HOME_VIEW_COUNT) return;
    currentView = v;
    render();
}
