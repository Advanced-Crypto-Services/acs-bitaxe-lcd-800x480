#pragma once

#include "lvgl.h"
#include "modelConfig.h"
// Theme presets
typedef enum {
    THEME_ACS_DEFAULT = 0, 
    THEME_BITAXE_RED = 1,
    THEME_BLOCKSTREAM_JADE = 2,
    THEME_BLOCKSTREAM_BLUE = 3,
    THEME_SOLO_SATOSHI = 4,
    THEME_SOLO_MINING_CO = 5,
    THEME_TBC = 6,
    THEME_TBC_ALT = 7,
} themePreset_t;


// Theme structure to hold all colors
typedef struct {
    lv_color_t primaryColor;      // Main brand color
    lv_color_t secondaryColor;    // Secondary brand color
    lv_color_t backgroundColor;   // Background color
    lv_color_t textColor;         // Text color
    lv_color_t borderColor;       // Border color
    uint8_t defaultOpacity;       // Default opacity for elements
    uint8_t backgroundOpacity;    // Background opacity
    lv_font_t* fontExtraBold144;
    lv_font_t* fontExtraBold72;
    lv_font_t* fontExtraBold56;
    lv_font_t* fontExtraBold32;
    lv_font_t* fontMedium24;
    lv_font_t* fontMedium16;
    const char* background;
    const char* logo1;
    const char* logo2;
    const char* themePreview;
    themePreset_t themePreset;
    const char* themeName;

} uiTheme_t;



// Touch 2.0 palette (home carousel). One dark look; the accent will become a user setting.
typedef struct {
    lv_color_t bgTop;        // Background fade, top stop
    lv_color_t bgBottom;     // Background fade, bottom stop
    lv_color_t ink;          // Main text (warm white)
    lv_color_t muted;        // Titles, details, footer values
    lv_color_t accent;       // Units and progress bar fill
    lv_color_t hairline;     // Progress bar track
    lv_color_t statusOk;     // Footer dot, mining
    lv_color_t statusBad;    // Footer dot, not mining
    lv_font_t* fontExtraBold112;  // Halving date only
} touch2Palette_t;

const touch2Palette_t* getTouch2Palette(void);

// Function declarations
void initializeTheme(themePreset_t preset);
void setCustomTheme(uiTheme_t newTheme);
themePreset_t getCurrentThemePreset(void);
bool isThemeAvailable(themePreset_t theme);
uiTheme_t* getCurrentTheme(void);
void applyThemeToObject(lv_obj_t* obj, bool includeBorder);

extern uiTheme_t currentTheme;
