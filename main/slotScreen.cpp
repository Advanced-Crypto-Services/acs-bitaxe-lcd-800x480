// "Lucky Block": a free-play slot machine screen.
//
// Players win points only. Points have no cash value, and there is no way to
// buy spins or turn points into sats. Spins come from:
//   - SLOT_FREE_SPINS_PER_DAY free spins, reset at local midnight
//   - 1 bonus spin per SLOT_SHARES_PER_BONUS_SPIN accepted shares
//   - SLOT_BEST_DIFF_BONUS_SPINS bonus spins when the miner sets a new best difficulty
//
// Start a spin with a downward swipe on the reels, the SPIN button, or the
// optional lever on the Sensor header (see slotHardware.cpp).
//
// The reels use a stepped "tick" roll: each step swaps a label's text inside
// three 152x180 boxes. It never animates a large area (DESIGN.md §12).
#include <Arduino.h>
#include <TimeLib.h>
#include <lvgl.h>
#include <nvs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "BAP.h"
#include "UIHandler.h"
#include "UIScreens.h"
#include "UIThemes.h"
#include "slotScreen.h"

#define SLOT_NVS_NAMESPACE "uiSlots"
#define SLOT_NVS_POINTS "points"
#define SLOT_NVS_FREE "freeSpins"
#define SLOT_NVS_BONUS "bonusSpins"
#define SLOT_NVS_DAY "lastDay"
#define SLOT_NVS_BEST_DIFF "bestDiff"

#define SLOT_STEP_MS 70           // one reel step; about 14 steps per second
#define SLOT_FIRST_STOP_STEPS 12  // left reel stops after about 0.85 s
#define SLOT_STOP_GAP_STEPS 6     // each next reel stops about 0.4 s later
#define SLOT_FLASH_MS 250
#define SLOT_FLASH_TOGGLES 8

#define REEL_W 152
#define REEL_H 180
#define REEL_GAP 12
#define REEL_Y 40
#define SPIN_BTN_W 112

lv_obj_t* slotsMainContainer = nullptr;
lv_timer_t* slotSpinTimer = nullptr;

// Reel strip. Each symbol appears as many times as its weight:
// # x8, BAR x5, Bitcoin x3, 7 x2 (18 stops).
static const uint8_t kStrip[] = {
    SLOT_SYMBOL_HASH,    SLOT_SYMBOL_BAR,   SLOT_SYMBOL_HASH,    SLOT_SYMBOL_BITCOIN, SLOT_SYMBOL_HASH,
    SLOT_SYMBOL_BAR,     SLOT_SYMBOL_SEVEN, SLOT_SYMBOL_HASH,    SLOT_SYMBOL_BAR,     SLOT_SYMBOL_HASH,
    SLOT_SYMBOL_BITCOIN, SLOT_SYMBOL_HASH,  SLOT_SYMBOL_BAR,     SLOT_SYMBOL_HASH,    SLOT_SYMBOL_SEVEN,
    SLOT_SYMBOL_BAR,     SLOT_SYMBOL_HASH,  SLOT_SYMBOL_BITCOIN,
};
static const uint8_t kStripLen = sizeof(kStrip) / sizeof(kStrip[0]);

static lv_obj_t* reelBox[SLOT_REEL_COUNT];
static lv_obj_t* reelLabel[SLOT_REEL_COUNT];
static lv_obj_t* reelBtcBarTop[SLOT_REEL_COUNT];
static lv_obj_t* reelBtcBarBottom[SLOT_REEL_COUNT];
static lv_obj_t* spinButton = nullptr;
static lv_obj_t* spinButtonLabel = nullptr;
static lv_obj_t* pointsLabel = nullptr;
static lv_obj_t* resultLabel = nullptr;
static lv_obj_t* spinsLabel = nullptr;

static uint8_t reelPos[SLOT_REEL_COUNT] = { 0, 6, 3 };     // current strip index
static uint8_t reelTarget[SLOT_REEL_COUNT] = { 0, 6, 3 };  // where each reel stops
static uint8_t reelStopStep[SLOT_REEL_COUNT];
static uint16_t spinStep = 0;
static bool spinning = false;
static bool idle = true;  // no spin yet since boot: the result line shows a hint

static lv_timer_t* flashTimer = nullptr;
static uint8_t flashCount = 0;
static bool flashReel[SLOT_REEL_COUNT];

// Persistent state (NVS namespace "uiSlots").
static uint32_t points = 0;
static uint8_t freeSpins = SLOT_FREE_SPINS_PER_DAY;
static uint16_t bonusSpins = 0;
static uint32_t lastDay = 0;  // yyyymmdd of the last daily reset
static double storedBestDiff = 0;
static bool haveStoredBestDiff = false;

// Session state for the share bonus.
static int lastAcceptedShares = -1;  // -1 until the first reading after boot
static uint32_t shareCarry = 0;      // shares counted toward the next bonus spin

// ---------------------------------------------------------------------------
// Pure helpers
// ---------------------------------------------------------------------------

uint32_t slotPayout(const uint8_t reels[SLOT_REEL_COUNT])
{
    const uint8_t a = reels[0], b = reels[1], c = reels[2];
    if (a == b && b == c) {
        switch (a) {
            case SLOT_SYMBOL_SEVEN:
                return 1000;  // 777 jackpot
            case SLOT_SYMBOL_BITCOIN:
                return 500;
            case SLOT_SYMBOL_BAR:
                return 100;
            case SLOT_SYMBOL_HASH:
                return 50;
            default:
                return 0;
        }
    }
    uint8_t btc = 0;
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        if (reels[i] == SLOT_SYMBOL_BITCOIN)
            btc++;
    }
    if (btc == 2)
        return 25;
    if (btc == 1)
        return 5;
    return 0;
}

double slotParseDifficulty(const char* text)
{
    if (text == nullptr || text[0] == '\0')
        return 0;
    char* end = nullptr;
    double value = strtod(text, &end);
    if (end == text)
        return 0;
    while (*end == ' ')
        end++;
    switch (*end) {
        case 'k':
        case 'K':
            value *= 1e3;
            break;
        case 'M':
            value *= 1e6;
            break;
        case 'G':
            value *= 1e9;
            break;
        case 'T':
            value *= 1e12;
            break;
        case 'P':
            value *= 1e15;
            break;
        case 'E':
            value *= 1e18;
            break;
        default:
            break;
    }
    return value;
}

static uint32_t todayKey()
{
    // Skip the daily reset until the clock has a real date.
    if (year() < 2024)
        return 0;
    return (uint32_t)year() * 10000 + (uint32_t)month() * 100 + (uint32_t)day();
}

static uint16_t totalSpins()
{
    return (uint16_t)freeSpins + bonusSpins;
}

// Refills the free spins on the first check of a new local day.
// Returns true if it changed anything.
static bool applyDailyReset()
{
    const uint32_t today = todayKey();
    if (today == 0 || today == lastDay)
        return false;
    lastDay = today;
    freeSpins = SLOT_FREE_SPINS_PER_DAY;
    return true;
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

static void saveState()
{
    nvs_handle_t h;
    if (nvs_open(SLOT_NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK)
        return;
    nvs_set_u32(h, SLOT_NVS_POINTS, points);
    nvs_set_u8(h, SLOT_NVS_FREE, freeSpins);
    nvs_set_u16(h, SLOT_NVS_BONUS, bonusSpins);
    nvs_set_u32(h, SLOT_NVS_DAY, lastDay);
    if (haveStoredBestDiff) {
        char buf[32];
        snprintf(buf, sizeof buf, "%.0f", storedBestDiff);
        nvs_set_str(h, SLOT_NVS_BEST_DIFF, buf);
    }
    nvs_commit(h);
    nvs_close(h);
}

static void loadState()
{
    nvs_handle_t h;
    if (nvs_open(SLOT_NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK)
        return;
    nvs_get_u32(h, SLOT_NVS_POINTS, &points);
    nvs_get_u8(h, SLOT_NVS_FREE, &freeSpins);
    nvs_get_u16(h, SLOT_NVS_BONUS, &bonusSpins);
    nvs_get_u32(h, SLOT_NVS_DAY, &lastDay);
    char buf[32];
    size_t len = sizeof buf;
    if (nvs_get_str(h, SLOT_NVS_BEST_DIFF, buf, &len) == ESP_OK) {
        storedBestDiff = strtod(buf, nullptr);
        haveStoredBestDiff = true;
    }
    nvs_close(h);
    if (freeSpins > SLOT_FREE_SPINS_PER_DAY)
        freeSpins = SLOT_FREE_SPINS_PER_DAY;
    if (bonusSpins > SLOT_MAX_BONUS_SPINS)
        bonusSpins = SLOT_MAX_BONUS_SPINS;
}

static void addBonusSpins(uint16_t n)
{
    bonusSpins = (uint16_t)std::min<uint32_t>(SLOT_MAX_BONUS_SPINS, (uint32_t)bonusSpins + n);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

static void setReelSymbol(uint8_t reel, uint8_t symbol)
{
    uiTheme_t* theme = getCurrentTheme();
    lv_obj_t* label = reelLabel[reel];
    const bool btc = symbol == SLOT_SYMBOL_BITCOIN;

    switch (symbol) {
        case SLOT_SYMBOL_SEVEN:
            lv_label_set_text(label, "7");
            lv_obj_set_style_text_font(label, theme->fontExtraBold144, LV_PART_MAIN);
            lv_obj_set_style_text_color(label, theme->primaryColor, LV_PART_MAIN);
            break;
        case SLOT_SYMBOL_BITCOIN:
            lv_label_set_text(label, "B");
            lv_obj_set_style_text_font(label, theme->fontExtraBold144, LV_PART_MAIN);
            lv_obj_set_style_text_color(label, theme->primaryColor, LV_PART_MAIN);
            break;
        case SLOT_SYMBOL_BAR:
            lv_label_set_text(label, "BAR");
            lv_obj_set_style_text_font(label, theme->fontExtraBold56, LV_PART_MAIN);
            lv_obj_set_style_text_color(label, theme->textColor, LV_PART_MAIN);
            break;
        default:
            lv_label_set_text(label, "#");
            lv_obj_set_style_text_font(label, theme->fontExtraBold144, LV_PART_MAIN);
            lv_obj_set_style_text_color(label, theme->textColor, LV_PART_MAIN);
            break;
    }
    lv_obj_center(label);

    // The two short bars turn the "B" into a Bitcoin sign.
    if (btc) {
        lv_obj_clear_flag(reelBtcBarTop[reel], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(reelBtcBarBottom[reel], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(reelBtcBarTop[reel], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(reelBtcBarBottom[reel], LV_OBJ_FLAG_HIDDEN);
    }
}

static void setReelHighlight(uint8_t reel, bool on)
{
    uiTheme_t* theme = getCurrentTheme();
    lv_obj_set_style_border_width(reelBox[reel], on ? 4 : 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(reelBox[reel], on ? theme->primaryColor : theme->borderColor, LV_PART_MAIN);
}

static void updateLabels()
{
    if (pointsLabel == nullptr)
        return;
    lv_label_set_text_fmt(pointsLabel, "%lu PTS", (unsigned long)points);

    if (bonusSpins > 0) {
        lv_label_set_text_fmt(spinsLabel, "%u FREE + %u BONUS SPINS", (unsigned)freeSpins, (unsigned)bonusSpins);
    } else {
        lv_label_set_text_fmt(spinsLabel, "%u FREE SPINS TODAY", (unsigned)freeSpins);
    }

    if (idle) {
        lv_label_set_text(resultLabel, totalSpins() > 0 ? "SWIPE DOWN TO SPIN" : "NO SPINS LEFT TODAY");
    }

    uiTheme_t* theme = getCurrentTheme();
    const bool canSpin = totalSpins() > 0 && !spinning;
    lv_obj_set_style_bg_opa(spinButton, canSpin ? (lv_opa_t)LV_OPA_COVER : (lv_opa_t)theme->defaultOpacity,
                            LV_PART_MAIN);
}

// ---------------------------------------------------------------------------
// Spinning
// ---------------------------------------------------------------------------

static void flashTimerCallback(lv_timer_t* timer)
{
    flashCount++;
    const bool on = (flashCount % 2) == 1;
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        if (flashReel[i])
            setReelHighlight(i, on || flashCount >= SLOT_FLASH_TOGGLES);
    }
    if (flashCount >= SLOT_FLASH_TOGGLES)
        lv_timer_pause(timer);
}

static void showOutcome(const uint8_t symbols[SLOT_REEL_COUNT], uint32_t won)
{
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        flashReel[i] = false;
        setReelHighlight(i, false);
    }

    if (won == 0) {
        lv_label_set_text(resultLabel, totalSpins() > 0 ? "NO WIN. SPIN AGAIN" : "NO WIN");
        return;
    }

    const bool three = symbols[0] == symbols[1] && symbols[1] == symbols[2];
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        flashReel[i] = three || symbols[i] == SLOT_SYMBOL_BITCOIN;
    }

    if (three && symbols[0] == SLOT_SYMBOL_SEVEN) {
        lv_label_set_text_fmt(resultLabel, "JACKPOT! +%lu PTS", (unsigned long)won);
    } else if (three && symbols[0] == SLOT_SYMBOL_BITCOIN) {
        lv_label_set_text_fmt(resultLabel, "BLOCK FOUND! +%lu PTS", (unsigned long)won);
    } else {
        lv_label_set_text_fmt(resultLabel, "WIN +%lu PTS", (unsigned long)won);
    }

    flashCount = 0;
    if (flashTimer == nullptr) {
        flashTimer = lv_timer_create(flashTimerCallback, SLOT_FLASH_MS, NULL);
    } else {
        lv_timer_reset(flashTimer);
        lv_timer_resume(flashTimer);
    }
    flashTimerCallback(flashTimer);
}

void slotShowResult(const uint8_t reels[SLOT_REEL_COUNT])
{
    idle = false;
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++)
        setReelSymbol(i, reels[i]);
    showOutcome(reels, slotPayout(reels));
    if (flashTimer) {
        // Static result: leave the highlight on.
        lv_timer_pause(flashTimer);
        for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
            if (flashReel[i])
                setReelHighlight(i, true);
        }
    }
    updateLabels();
}

static void spinTimerCallback(lv_timer_t* timer)
{
    spinStep++;
    bool anySpinning = false;
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        if (spinStep < reelStopStep[i]) {
            reelPos[i] = (uint8_t)((reelPos[i] + 1) % kStripLen);
            setReelSymbol(i, kStrip[reelPos[i]]);
            anySpinning = true;
        } else if (spinStep == reelStopStep[i]) {
            reelPos[i] = reelTarget[i];
            setReelSymbol(i, kStrip[reelPos[i]]);
        }
    }
    if (anySpinning)
        return;

    lv_timer_pause(timer);
    spinning = false;

    uint8_t symbols[SLOT_REEL_COUNT];
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++)
        symbols[i] = kStrip[reelPos[i]];
    const uint32_t won = slotPayout(symbols);
    points += won;
    if (won > 0)
        saveState();
    showOutcome(symbols, won);
    updateLabels();
}

bool slotStartSpin()
{
    if (spinning || slotsMainContainer == nullptr)
        return false;
    applyDailyReset();  // a spin just after midnight uses the new day's spins
    if (totalSpins() == 0) {
        lv_label_set_text(resultLabel, "NO SPINS LEFT TODAY");
        return false;
    }

    // Spend a free spin first, then a bonus spin. Save before the result so a
    // reboot mid-spin cannot give the spin back.
    if (freeSpins > 0) {
        freeSpins--;
    } else {
        bonusSpins--;
    }
    saveState();

    if (flashTimer)
        lv_timer_pause(flashTimer);
    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        setReelHighlight(i, false);
        reelTarget[i] = (uint8_t)slotRandom(kStripLen);
        reelStopStep[i] = (uint8_t)(SLOT_FIRST_STOP_STEPS + SLOT_STOP_GAP_STEPS * i);
    }
    spinStep = 0;
    spinning = true;
    idle = false;
    lv_label_set_text(resultLabel, "GOOD LUCK...");
    updateLabels();

    if (slotSpinTimer == nullptr) {
        slotSpinTimer = lv_timer_create(spinTimerCallback, SLOT_STEP_MS, NULL);
    } else {
        lv_timer_reset(slotSpinTimer);
        lv_timer_resume(slotSpinTimer);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Bookkeeping: daily reset, share bonus, best difficulty, lever
// ---------------------------------------------------------------------------

static void bookkeepingTimerCallback(lv_timer_t* timer)
{
    bool changed = applyDailyReset();

    // Accepted shares are a session count from the miner. Count only new
    // shares; a drop means the miner restarted and counts from zero again.
    const int accepted = IncomingData.mining.acceptedShares;
    if (accepted > 0) {
        if (lastAcceptedShares < 0) {
            lastAcceptedShares = accepted;  // first reading after boot: baseline only
        } else if (accepted != lastAcceptedShares) {
            const uint32_t gained =
                accepted > lastAcceptedShares ? (uint32_t)(accepted - lastAcceptedShares) : (uint32_t)accepted;
            lastAcceptedShares = accepted;
            shareCarry += gained;
            if (shareCarry >= SLOT_SHARES_PER_BONUS_SPIN) {
                addBonusSpins(
                    (uint16_t)std::min<uint32_t>(shareCarry / SLOT_SHARES_PER_BONUS_SPIN, SLOT_MAX_BONUS_SPINS));
                shareCarry %= SLOT_SHARES_PER_BONUS_SPIN;
                changed = true;
            }
        }
    }

    // A new all-time best difficulty earns bonus spins. The first value seen
    // is only stored, so a fresh device does not get a bonus for old history.
    const double best = slotParseDifficulty(IncomingData.mining.bestDiff);
    if (best > 0) {
        if (!haveStoredBestDiff) {
            storedBestDiff = best;
            haveStoredBestDiff = true;
            changed = true;
        } else if (best > storedBestDiff * 1.0001) {
            storedBestDiff = best;
            addBonusSpins(SLOT_BEST_DIFF_BONUS_SPINS);
            if (!spinning) {
                idle = false;
                lv_label_set_text_fmt(resultLabel, "NEW BEST! +%u SPINS", SLOT_BEST_DIFF_BONUS_SPINS);
            }
            changed = true;
        }
    }

    if (changed) {
        saveState();
        updateLabels();
    }
}

static void leverTimerCallback(lv_timer_t* timer)
{
    if (!slotLeverPulled())
        return;

    // A pull on any main screen jumps to the slots and spins.
    switch (activeScreen) {
        case activeScreenSlots:
            break;
        case activeScreenHome:
        case activeScreenMining:
        case activeScreenActivity:
        case activeScreenBitcoinNews:
            switchToScreen(activeScreenSlots);
            break;
        default:
            return;  // setup, tutorial, settings: ignore
    }
    slotStartSpin();
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------

static void spinButtonEventHandler(lv_event_t* e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
        slotStartSpin();
}

static void reelsGestureEventHandler(lv_event_t* e)
{
    if (lv_event_get_code(e) != LV_EVENT_GESTURE)
        return;
    lv_indev_t* indev = lv_indev_get_act();
    if (indev == nullptr)
        return;
    if (lv_indev_get_gesture_dir(indev) == LV_DIR_BOTTOM) {
        lv_indev_wait_release(indev);
        slotStartSpin();
    }
}

// ---------------------------------------------------------------------------
// Screen
// ---------------------------------------------------------------------------

void slotScreen()
{
    uiTheme_t* theme = getCurrentTheme();
    lv_obj_t* parent = slotsMainContainer;

    loadState();

    lv_obj_t* title = lv_label_create(parent);
    lv_label_set_text(title, "LUCKY BLOCK");
    lv_obj_set_style_text_font(title, theme->fontMedium24, LV_PART_MAIN);
    lv_obj_set_style_text_color(title, theme->textColor, LV_PART_MAIN);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 0);

    pointsLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(pointsLabel, theme->fontMedium24, LV_PART_MAIN);
    lv_obj_set_style_text_color(pointsLabel, theme->primaryColor, LV_PART_MAIN);
    lv_obj_align(pointsLabel, LV_ALIGN_TOP_RIGHT, 0, 0);

    // Reels sit in one container so a swipe anywhere on them spins.
    lv_obj_t* reels = lv_obj_create(parent);
    lv_obj_set_size(reels, 3 * REEL_W + 2 * REEL_GAP, REEL_H);
    lv_obj_set_pos(reels, 0, REEL_Y);
    lv_obj_set_style_bg_opa(reels, LV_OPA_0, LV_PART_MAIN);
    lv_obj_set_style_border_width(reels, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(reels, 0, LV_PART_MAIN);
    lv_obj_clear_flag(reels, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(reels, reelsGestureEventHandler, LV_EVENT_GESTURE, NULL);

    for (uint8_t i = 0; i < SLOT_REEL_COUNT; i++) {
        lv_obj_t* box = lv_obj_create(reels);
        reelBox[i] = box;
        lv_obj_set_size(box, REEL_W, REEL_H);
        lv_obj_set_pos(box, i * (REEL_W + REEL_GAP), 0);
        lv_obj_set_style_radius(box, 16, LV_PART_MAIN);
        lv_obj_set_style_bg_color(box, theme->backgroundColor, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(box, theme->backgroundOpacity, LV_PART_MAIN);
        lv_obj_set_style_border_color(box, theme->borderColor, LV_PART_MAIN);
        lv_obj_set_style_border_width(box, 1, LV_PART_MAIN);
        lv_obj_set_style_pad_all(box, 0, LV_PART_MAIN);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);  // presses go to the reels container

        reelLabel[i] = lv_label_create(box);

        // Bitcoin-sign bars above and below the stem of the "B".
        for (uint8_t b = 0; b < 2; b++) {
            lv_obj_t* bar = lv_obj_create(box);
            lv_obj_set_size(bar, 12, 16);
            lv_obj_set_style_radius(bar, 0, LV_PART_MAIN);
            lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN);
            lv_obj_set_style_bg_color(bar, theme->primaryColor, LV_PART_MAIN);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
            lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_align(bar, b == 0 ? LV_ALIGN_TOP_MID : LV_ALIGN_BOTTOM_MID, -14, b == 0 ? 20 : -20);
            if (b == 0)
                reelBtcBarTop[i] = bar;
            else
                reelBtcBarBottom[i] = bar;
        }
        setReelSymbol(i, kStrip[reelPos[i]]);
    }

    spinButton = lv_btn_create(parent);
    lv_obj_set_size(spinButton, SPIN_BTN_W, REEL_H);
    lv_obj_set_pos(spinButton, 3 * REEL_W + 3 * REEL_GAP + 4, REEL_Y);
    lv_obj_set_style_radius(spinButton, 16, LV_PART_MAIN);
    lv_obj_set_style_bg_color(spinButton, theme->primaryColor, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(spinButton, 0, LV_PART_MAIN);
    lv_obj_add_event_cb(spinButton, spinButtonEventHandler, LV_EVENT_CLICKED, NULL);

    spinButtonLabel = lv_label_create(spinButton);
    lv_label_set_text(spinButtonLabel, "SPIN");
    lv_obj_set_style_text_font(spinButtonLabel, theme->fontMedium24, LV_PART_MAIN);
    lv_obj_set_style_text_color(spinButtonLabel, theme->backgroundColor, LV_PART_MAIN);
    lv_obj_center(spinButtonLabel);

    resultLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(resultLabel, theme->fontExtraBold32, LV_PART_MAIN);
    lv_obj_set_style_text_color(resultLabel, theme->primaryColor, LV_PART_MAIN);
    lv_obj_set_width(resultLabel, 3 * REEL_W + 2 * REEL_GAP);
    lv_label_set_long_mode(resultLabel, LV_LABEL_LONG_DOT);  // one line, never wraps into the footer
    lv_obj_set_style_text_align(resultLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_pos(resultLabel, 0, REEL_Y + REEL_H + 16);

    spinsLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(spinsLabel, theme->fontMedium16, LV_PART_MAIN);
    lv_obj_set_style_text_color(spinsLabel, theme->textColor, LV_PART_MAIN);
    lv_obj_align(spinsLabel, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t* earnLabel = lv_label_create(parent);
    lv_label_set_text_fmt(earnLabel, "+1 SPIN PER %u SHARES", SLOT_SHARES_PER_BONUS_SPIN);
    lv_obj_set_style_text_font(earnLabel, theme->fontMedium16, LV_PART_MAIN);
    lv_obj_set_style_text_color(earnLabel, theme->textColor, LV_PART_MAIN);
    lv_obj_align(earnLabel, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    updateLabels();

    slotLeverInit();
    lv_timer_create(bookkeepingTimerCallback, 1000, NULL);
    lv_timer_create(leverTimerCallback, 30, NULL);
}
