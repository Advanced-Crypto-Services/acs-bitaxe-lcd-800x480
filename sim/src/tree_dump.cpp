#include "tree_dump.h"

#include <cstdio>
#include <string>

#include "UIThemes.h"
#include "lvgl.h"

namespace {

struct ClassName { const lv_obj_class_t* cls; const char* name; };
const ClassName kClasses[] = {
    {&lv_label_class, "label"},     {&lv_img_class, "img"},         {&lv_btn_class, "btn"},
    {&lv_chart_class, "chart"},     {&lv_bar_class, "bar"},         {&lv_slider_class, "slider"},
    {&lv_switch_class, "switch"},   {&lv_textarea_class, "textarea"}, {&lv_keyboard_class, "keyboard"},
    {&lv_btnmatrix_class, "btnmatrix"}, {&lv_line_class, "line"},   {&lv_dropdown_class, "dropdown"},
    {&lv_roller_class, "roller"},   {&lv_checkbox_class, "checkbox"}, {&lv_tabview_class, "tabview"},
    {&lv_list_class, "list"},       {&lv_list_btn_class, "listbtn"}, {&lv_list_text_class, "listtext"},
    {&lv_qrcode_class, "qrcode"},   {&lv_msgbox_class, "msgbox"},   {&lv_spinbox_class, "spinbox"},
    {&lv_arc_class, "arc"},         {&lv_table_class, "table"},     {&lv_spinner_class, "spinner"},
    {&lv_led_class, "led"},         {&lv_imgbtn_class, "imgbtn"},   {&lv_obj_class, "obj"},
};

const char* className(const lv_obj_t* o) {
    const lv_obj_class_t* c = lv_obj_get_class(o);
    for (auto& k : kClasses) if (k.cls == c) return k.name;
    return "other";
}

void str(FILE* f, const char* s) {
    fputc('"', f);
    for (; s && *s; ++s) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '"' || ch == '\\') fprintf(f, "\\%c", ch);
        else if (ch == '\n') fputs("\\n", f);
        else if (ch < 0x20) fprintf(f, "\\u%04x", ch);
        else fputc(ch, f);
    }
    fputc('"', f);
}

// A colour as a theme token name when it equals one, else as "#RRGGBB".
std::string color(lv_color_t c, const uiTheme_t* t) {
    uint32_t v = lv_color_to32(c) & 0xFFFFFF;
    struct { const char* n; lv_color_t c; } tok[] = {
        {"primaryColor", t->primaryColor}, {"secondaryColor", t->secondaryColor},
        {"backgroundColor", t->backgroundColor}, {"textColor", t->textColor},
        {"borderColor", t->borderColor},
    };
    for (auto& k : tok) if ((lv_color_to32(k.c) & 0xFFFFFF) == v) return k.n;
    char buf[8];
    snprintf(buf, sizeof buf, "#%06X", (unsigned)v);
    return buf;
}

std::string font(const lv_font_t* f, const uiTheme_t* t) {
    struct { const char* n; const lv_font_t* f; } tok[] = {
        {"fontMedium16", t->fontMedium16}, {"fontMedium24", t->fontMedium24},
        {"fontExtraBold32", t->fontExtraBold32}, {"fontExtraBold56", t->fontExtraBold56},
        {"fontExtraBold72", t->fontExtraBold72}, {"fontExtraBold144", t->fontExtraBold144},
    };
    for (auto& k : tok) if (k.f == f) return k.n;
    char buf[32];
    if (f == &lv_font_montserrat_16) return "montserrat16";
    if (f == &lv_font_montserrat_14) return "montserrat14";
    snprintf(buf, sizeof buf, "other:%d", f ? (int)lv_font_get_line_height(f) : 0);
    return buf;
}

void node(FILE* f, lv_obj_t* o, const uiTheme_t* t, int depth) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const lv_part_t M = LV_PART_MAIN;
    fprintf(f, "%*s{\"type\":\"%s\",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d", depth, "", className(o),
            (int)a.x1, (int)a.y1, (int)lv_area_get_width(&a), (int)lv_area_get_height(&a));

    if (lv_obj_get_style_opa(o, M) != LV_OPA_COVER) fprintf(f, ",\"opa\":%d", lv_obj_get_style_opa(o, M));
    lv_opa_t bgOpa = lv_obj_get_style_bg_opa(o, M);
    if (bgOpa) fprintf(f, ",\"bg\":\"%s\",\"bgOpa\":%d", color(lv_obj_get_style_bg_color(o, M), t).c_str(), bgOpa);
    lv_coord_t bw = lv_obj_get_style_border_width(o, M);
    if (bw && lv_obj_get_style_border_opa(o, M))
        fprintf(f, ",\"border\":\"%s\",\"borderW\":%d,\"borderOpa\":%d,\"borderSide\":%d",
                color(lv_obj_get_style_border_color(o, M), t).c_str(), bw, lv_obj_get_style_border_opa(o, M),
                lv_obj_get_style_border_side(o, M));
    lv_coord_t r = lv_obj_get_style_radius(o, M);
    if (r) fprintf(f, ",\"radius\":%d", r);

    if (lv_obj_check_type(o, &lv_label_class)) {
        fputs(",\"text\":", f);
        str(f, lv_label_get_text(o));
        fprintf(f, ",\"font\":\"%s\",\"color\":\"%s\",\"align\":%d",
                font(lv_obj_get_style_text_font(o, M), t).c_str(),
                color(lv_obj_get_style_text_color(o, M), t).c_str(), lv_obj_get_style_text_align(o, M));
        if (lv_obj_get_style_text_opa(o, M) != LV_OPA_COVER) fprintf(f, ",\"textOpa\":%d", lv_obj_get_style_text_opa(o, M));
    }
    if (lv_obj_check_type(o, &lv_img_class)) {
        const void* src = lv_img_get_src(o);
        if (src && lv_img_src_get_type(src) == LV_IMG_SRC_FILE) { fputs(",\"src\":", f); str(f, (const char*)src); }
        if (lv_obj_get_style_img_recolor_opa(o, M))
            fprintf(f, ",\"recolor\":\"%s\",\"recolorOpa\":%d",
                    color(lv_obj_get_style_img_recolor(o, M), t).c_str(), lv_obj_get_style_img_recolor_opa(o, M));
    }
    if (lv_obj_check_type(o, &lv_chart_class)) {
        fprintf(f, ",\"points\":%d,\"line\":\"%s\",\"lineW\":%d", (int)lv_chart_get_point_count(o),
                color(lv_obj_get_style_line_color(o, LV_PART_ITEMS), t).c_str(),
                lv_obj_get_style_line_width(o, LV_PART_ITEMS));
        const lv_chart_t* ch = (const lv_chart_t*)o;
        fprintf(f, ",\"range\":[%d,%d],\"pad\":[%d,%d,%d,%d],\"ticks\":{\"font\":\"%s\",\"color\":\"%s\",\"major\":%d}",
                ch->ymin[0], ch->ymax[0], lv_obj_get_style_pad_left(o, M), lv_obj_get_style_pad_top(o, M),
                lv_obj_get_style_pad_right(o, M), lv_obj_get_style_pad_bottom(o, M),
                font(lv_obj_get_style_text_font(o, LV_PART_TICKS), t).c_str(),
                color(lv_obj_get_style_text_color(o, LV_PART_TICKS), t).c_str(), ch->tick[0].major_cnt);
        fputs(",\"series\":[", f);
        bool firstSeries = true;
        for (lv_chart_series_t* s = lv_chart_get_series_next(o, nullptr); s; s = lv_chart_get_series_next(o, s)) {
            fprintf(f, "%s{\"color\":\"%s\",\"y\":[", firstSeries ? "" : ",", color(s->color, t).c_str());
            firstSeries = false;
            lv_coord_t* ys = lv_chart_get_y_array(o, s);
            uint16_t n = lv_chart_get_point_count(o);
            for (uint16_t i = 0; i < n; ++i) fprintf(f, "%s%d", i ? "," : "", ys[i] == LV_CHART_POINT_NONE ? -1 : ys[i]);
            fputs("]}", f);
        }
        fputs("]", f);
    }
    if (lv_obj_check_type(o, &lv_checkbox_class)) {
        fputs(",\"text\":", f);
        str(f, lv_checkbox_get_text(o));
        fprintf(f, ",\"checked\":%s,\"font\":\"%s\",\"color\":\"%s\",\"indicator\":\"%s\"",
                lv_obj_has_state(o, LV_STATE_CHECKED) ? "true" : "false",
                font(lv_obj_get_style_text_font(o, M), t).c_str(), color(lv_obj_get_style_text_color(o, M), t).c_str(),
                color(lv_obj_get_style_border_color(o, LV_PART_INDICATOR), t).c_str());
    }
    if (lv_obj_check_type(o, &lv_dropdown_class)) {
        char sel[64];
        lv_dropdown_get_selected_str(o, sel, sizeof sel);
        fputs(",\"text\":", f);
        str(f, sel);
        fprintf(f, ",\"font\":\"%s\",\"color\":\"%s\"", font(lv_obj_get_style_text_font(o, M), t).c_str(),
                color(lv_obj_get_style_text_color(o, M), t).c_str());
    }
    if (lv_obj_check_type(o, &lv_textarea_class)) {
        fputs(",\"placeholder\":", f);
        str(f, lv_textarea_get_placeholder_text(o));
    }
    if (lv_obj_check_type(o, &lv_btnmatrix_class)) {
        const lv_btnmatrix_t* bm = (const lv_btnmatrix_t*)o;
        fputs(",\"buttons\":[", f);
        for (uint16_t i = 0; i < bm->btn_cnt; ++i) { if (i) fputc(',', f); str(f, lv_btnmatrix_get_btn_text(o, i)); }
        fprintf(f, "],\"selected\":%d,\"font\":\"%s\",\"color\":\"%s\"", (int)lv_btnmatrix_get_selected_btn(o),
                font(lv_obj_get_style_text_font(o, LV_PART_ITEMS), t).c_str(),
                color(lv_obj_get_style_text_color(o, LV_PART_ITEMS), t).c_str());
    }
    if (lv_obj_check_type(o, &lv_bar_class) || lv_obj_check_type(o, &lv_slider_class))
        fprintf(f, ",\"value\":%d,\"min\":%d,\"max\":%d,\"indicator\":\"%s\"", (int)lv_bar_get_value(o),
                (int)lv_bar_get_min_value(o), (int)lv_bar_get_max_value(o),
                color(lv_obj_get_style_bg_color(o, LV_PART_INDICATOR), t).c_str());

    uint32_t n = lv_obj_get_child_cnt(o);
    bool first = true;
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t* c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        fputs(first ? ",\"children\":[\n" : ",\n", f);
        first = false;
        node(f, c, t, depth + 1);
    }
    if (!first) fprintf(f, "\n%*s]", depth, "");
    fputc('}', f);
}

}  // namespace

bool tree_dump(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return false;
    const uiTheme_t* t = getCurrentTheme();
    fputs("{\"theme\":", f);
    str(f, t->themeName);
    fputs(",\"screen\":\n", f);
    node(f, lv_scr_act(), t, 0);
    fputs(",\n\"top\":\n", f);
    node(f, lv_layer_top(), t, 0);
    fputs("}\n", f);
    return fclose(f) == 0;
}
