#include "gallery.h"

#include <cstdio>

#include "UIThemes.h"
#include "lvgl.h"

namespace {

constexpr lv_coord_t kMargin = 24;
constexpr lv_opa_t kCaptionOpa = 160;

// An object with no theme styles (no padding, radius, background or border).
lv_obj_t* plain(lv_obj_t* parent) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t* text(lv_obj_t* parent, const lv_font_t* font, lv_color_t color, const char* s) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, s);
    lv_obj_set_style_text_font(l, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(l, color, LV_PART_MAIN);
    return l;
}

lv_obj_t* caption(lv_obj_t* parent, const uiTheme_t* t, const char* s) {
    lv_obj_t* l = text(parent, t->fontMedium16, t->textColor, s);
    lv_obj_set_style_text_opa(l, kCaptionOpa, LV_PART_MAIN);
    return l;
}

// The colour as the panel shows it, after RGB565 quantisation.
void hex(char* buf, size_t n, lv_color_t c) {
    snprintf(buf, n, "#%06X", (unsigned)(lv_color_to32(c) & 0xFFFFFF));
}

lv_obj_t* newScreen(const uiTheme_t* t) {
    lv_obj_t* scr = lv_obj_create(nullptr);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, t->backgroundColor, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    return scr;
}

void header(lv_obj_t* scr, const uiTheme_t* t, const char* page) {
    char buf[96];
    snprintf(buf, sizeof buf, "%s - %s", t->themeName ? t->themeName : "theme", page);
    lv_obj_t* title = text(scr, t->fontMedium24, t->textColor, buf);
    lv_obj_set_pos(title, kMargin, 16);
    lv_obj_t* spec = caption(scr, t, "800x480  RGB565");
    lv_obj_align(spec, LV_ALIGN_TOP_RIGHT, -kMargin, 20);
}

void tokensPage(lv_obj_t* scr, const uiTheme_t* t) {
    header(scr, t, "tokens");

    // Colour tokens.
    struct { const char* name; lv_color_t c; } colors[] = {
        {"primaryColor", t->primaryColor},   {"secondaryColor", t->secondaryColor},
        {"backgroundColor", t->backgroundColor}, {"textColor", t->textColor},
        {"borderColor", t->borderColor},
    };
    // 3-column grid: swatch on the left, token name and hex on the right.
    const lv_coord_t sw = 56, colW = 252, rowH = 72, y0 = 64;
    for (int i = 0; i < 5; ++i) {
        lv_coord_t x = kMargin + (i % 3) * colW;
        lv_coord_t y = y0 + (i / 3) * rowH;
        lv_obj_t* s = plain(scr);
        lv_obj_set_size(s, sw, sw);
        lv_obj_set_pos(s, x, y);
        lv_obj_set_style_radius(s, 16, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s, colors[i].c, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
        // Outline so a swatch that equals the background stays visible.
        lv_obj_set_style_border_width(s, 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(s, t->textColor, LV_PART_MAIN);
        lv_obj_set_style_border_opa(s, LV_OPA_30, LV_PART_MAIN);

        lv_obj_t* n = text(scr, t->fontMedium16, t->textColor, colors[i].name);
        lv_obj_set_pos(n, x + sw + 12, y + 4);
        char buf[16];
        hex(buf, sizeof buf, colors[i].c);
        lv_obj_t* h = caption(scr, t, buf);
        lv_obj_set_pos(h, x + sw + 12, y + 4 + 24);
    }

    // Opacity and border tokens.
    char a[48], b[48];
    snprintf(a, sizeof a, "defaultOpacity\n%u / 255", (unsigned)t->defaultOpacity);
    snprintf(b, sizeof b, "backgroundOpacity\n%u / 255", (unsigned)t->backgroundOpacity);
    struct { const char* label; lv_opa_t fill; int border; } boxes[] = {
        {a, t->defaultOpacity, 0}, {b, t->backgroundOpacity, 0},
        {"border 1 px\ncontent box", LV_OPA_TRANSP, 1}, {"border 2 px\nmain area", LV_OPA_TRANSP, 2},
    };
    const lv_coord_t bw = 176, bh = 80, bstep = 188, by = 224;
    for (int i = 0; i < 4; ++i) {
        lv_obj_t* box = plain(scr);
        lv_obj_set_size(box, bw, bh);
        lv_obj_set_pos(box, kMargin + i * bstep, by);
        lv_obj_set_style_radius(box, 16, LV_PART_MAIN);
        lv_obj_set_style_bg_color(box, t->primaryColor, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(box, boxes[i].fill, LV_PART_MAIN);
        lv_obj_set_style_border_width(box, boxes[i].border, LV_PART_MAIN);
        lv_obj_set_style_border_color(box, t->borderColor, LV_PART_MAIN);
        lv_obj_t* l = text(box, t->fontMedium16, t->textColor, boxes[i].label);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_center(l);
    }

    // Icons, tinted the way the firmware tints them (UISharedAssets.cpp).
    const char* nav[] = {"S:/house.png", "S:/pickaxe.png", "S:/activity.png", "S:/bitcoin.png",
                         "S:/settings56by56.png"};
    const char* status[] = {"S:/bitcoin40x40.png", "S:/plugZap40x40.png", "S:/cpu40x40.png",
                            "S:/temp40x40.png", "S:/brightness40x40.png", "S:/wifi40x40.png"};
    const lv_coord_t iy = 344;
    auto icon = [&](const char* src, lv_coord_t x, lv_coord_t y) {
        lv_obj_t* img = lv_img_create(scr);
        lv_img_set_src(img, src);
        lv_obj_set_pos(img, x, y);
        lv_obj_set_style_img_recolor(img, t->primaryColor, LV_PART_MAIN);
        lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, LV_PART_MAIN);
    };
    for (int i = 0; i < 5; ++i) icon(nav[i], kMargin + i * 72, iy);
    for (int i = 0; i < 6; ++i) icon(status[i], 416 + i * 60, iy + 8);
    lv_obj_t* c1 = caption(scr, t, "nav icons 56x56");
    lv_obj_set_pos(c1, kMargin, iy + 56 + 16);
    lv_obj_t* c2 = caption(scr, t, "status icons 40x40");
    lv_obj_set_pos(c2, 416, iy + 56 + 16);
}

void typePage(lv_obj_t* scr, const uiTheme_t* t) {
    struct { const char* token; const lv_font_t* f; const char* sample; } rows[] = {
        {"fontMedium16", t->fontMedium16, "Hashrate 512 GH/s  Temp 58\xC2\xB0" "C"},
        {"fontMedium24", t->fontMedium24, "Accepted shares 1,204"},
        {"fontExtraBold32", t->fontExtraBold32, "512.4 GH/s"},
        {"fontExtraBold56", t->fontExtraBold56, "58\xC2\xB0" "C  1.19 V"},
        {"fontExtraBold72", t->fontExtraBold72, "873,412"},
        {"fontExtraBold144", t->fontExtraBold144, "21:45"},
    };
    lv_coord_t y = 6;
    const lv_coord_t gap = 6, w = 800 - 2 * kMargin;
    for (auto& r : rows) {
        lv_coord_t lh = lv_font_get_line_height(r.f);
        // The row box is the font's line box, so designers see the real height.
        lv_obj_t* row = plain(scr);
        lv_obj_set_size(row, w, lh);
        lv_obj_set_pos(row, kMargin, y);
        lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(row, t->borderColor, LV_PART_MAIN);
        lv_obj_set_style_border_opa(row, LV_OPA_20, LV_PART_MAIN);

        lv_obj_t* s = text(row, r.f, t->primaryColor, r.sample);
        lv_obj_set_pos(s, 0, 0);

        char buf[64];
        snprintf(buf, sizeof buf, "%s  %d px line", r.token, (int)lh);
        lv_obj_t* c = caption(row, t, buf);
        lv_obj_align(c, LV_ALIGN_TOP_RIGHT, -8, (lh - 24) / 2 > 0 ? (lh - 24) / 2 : 0);
        y += lh + gap;
    }
}

}  // namespace

bool gallery_is_page(const std::string& name) { return name == "tokens" || name == "type"; }

void gallery_show(const std::string& name) {
    const uiTheme_t* t = getCurrentTheme();
    lv_obj_t* scr = newScreen(t);
    if (name == "tokens") tokensPage(scr, t);
    else typePage(scr, t);
    lv_scr_load(scr);
}
