// ACS LCD simulator: runs the real LVGL screen code from ../main on a desktop.
//
//   lcd-sim                               window, home screen, default fixture
//   lcd-sim --screen mining               start on another screen
//   lcd-sim --fixture fixtures/overheat.json
//   lcd-sim --screenshot out/home.png     render headless and save a PNG
//
// Startup mirrors app_main() in main/main.cpp, minus the hardware.
#include <lvgl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "homeCarousel.h"
#include "Arduino.h"
#include "SPIFFS.h"
#include "sim_clock.h"
#include "sim_display.h"
#include "fixture.h"
#include "gallery.h"
#include "tree_dump.h"
#include "BAP.h"
#include "NVS.h"
#include "UIThemes.h"
#include "UIScreens.h"
#include "UIHandler.h"
#include "Clock.h"
#include "mempoolAPI.h"
#include "spiffsDriver.h"
#include "tutorialScreen.h"
#include "UISharedAssets.h"
#include "wifiFeatures.h"

#ifndef SIM_DIR
#define SIM_DIR "."
#endif
#ifndef SIM_DATA_DIR
#define SIM_DATA_DIR "../data"
#endif

void sim_nvs_set_u32(const char* nsKey, uint32_t v);
void sim_nvs_load_file(const char* path);

namespace {
struct Options {
    std::string screen = "home";
    std::string fixture = SIM_DIR "/fixtures/default.json";
    std::string dataDir = SIM_DATA_DIR;
    std::string screenshot;
    std::string dump;
    std::string nvsFile;
    int theme = -1;
    bool headless = false;
    bool strictTheme = false;
    int settleMs = 1500;
    int zoom = 1;
    int homeView = 0;
};

const struct { const char* name; ScreenType type; } kScreens[] = {
    {"home", activeScreenHome},         {"mining", activeScreenMining},
    {"activity", activeScreenActivity}, {"bitcoin", activeScreenBitcoinNews},
    {"settings", activeScreenSettings},
};
const char* kThemes[] = {"acs", "bitaxe-red", "jade", "blue", "solo-satoshi", "solo-mining-co", "tbc", "tbc-alt"};

void usage() {
    printf(
        "usage: lcd-sim [options]\n"
        "  --screen NAME      home | mining | activity | bitcoin | settings (default: home)\n"
        "                     gallery pages: tokens | type\n"
        "  --fixture FILE     JSON state to show (default: fixtures/default.json)\n"
        "  --theme NAME|N     acs, bitaxe-red, jade, blue, solo-satoshi, solo-mining-co, tbc, tbc-alt\n"
        "  --strict-theme     exit with code 3 if the theme falls back (missing assets)\n"
        "  --home-view N      home carousel view 0-5: time, price, network hashrate, best difficulty, difficulty, halving\n"
        "  --screenshot FILE  render headless, write a PNG, then exit\n"
        "  --dump FILE        render headless, write the LVGL object tree as JSON, then exit\n"
        "  --settle MS        virtual time to run before the screenshot (default: 1500)\n"
        "  --headless         no window (use with --screenshot)\n"
        "  --zoom N           window scale factor (default: 1)\n"
        "  --data DIR         folder that stands in for SPIFFS (default: repo data/)\n"
        "  --nvs FILE         keep NVS values in this JSON file between runs\n"
        "  --verbose          show the firmware's Serial and ESP_LOGI output\n");
}

bool parse(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* name) -> const char* {
            if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", name); exit(2); }
            return argv[++i];
        };
        if (a == "--screen") o.screen = next("--screen");
        else if (a == "--home-view") o.homeView = atoi(next("--home-view"));
        else if (a == "--fixture") o.fixture = next("--fixture");
        else if (a == "--data") o.dataDir = next("--data");
        else if (a == "--screenshot") { o.screenshot = next("--screenshot"); o.headless = true; }
        else if (a == "--dump") { o.dump = next("--dump"); o.headless = true; }
        else if (a == "--settle") o.settleMs = atoi(next("--settle"));
        else if (a == "--headless") o.headless = true;
        else if (a == "--zoom") o.zoom = atoi(next("--zoom"));
        else if (a == "--nvs") o.nvsFile = next("--nvs");
        else if (a == "--verbose") sim_log_verbose = 1;
        else if (a == "--strict-theme") o.strictTheme = true;
        else if (a == "--theme") {
            const char* v = next("--theme");
            o.theme = -1;
            for (int t = 0; t < 8; ++t) if (!strcmp(v, kThemes[t])) o.theme = t;
            if (o.theme < 0 && v[0] >= '0' && v[0] <= '9') o.theme = atoi(v);
            if (o.theme < 0 || o.theme > 7) { fprintf(stderr, "unknown theme '%s'\n", v); return false; }
        } else if (a == "-h" || a == "--help") { usage(); exit(0); }
        else { fprintf(stderr, "unknown option '%s'\n", a.c_str()); usage(); return false; }
    }
    return true;
}

bool screenFromName(const std::string& n, ScreenType& out) {
    for (auto& s : kScreens) if (n == s.name) { out = s.type; return true; }
    return false;
}

// Work main.cpp does once per second.
void perSecond(bool fixedTime) {
    if (!fixedTime) keepClockTime();
    showOverheatOverlay();
    showBlockFoundOverlay();
}
}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parse(argc, argv, opt)) return 2;
    ScreenType startScreen = activeScreenHome;
    const bool galleryPage = gallery_is_page(opt.screen);
    if (!galleryPage && !screenFromName(opt.screen, startScreen)) { fprintf(stderr, "unknown screen '%s'\n", opt.screen.c_str()); return 2; }

    sim_clock_set_virtual(opt.headless);
    SPIFFS.setRoot(opt.dataDir.c_str());
    if (!opt.nvsFile.empty()) sim_nvs_load_file(opt.nvsFile.c_str());

    initializeBAPBuffers();
    initializeMempoolState();
    initializeResponseBuffer();
    setupBAP();

    FixtureTime ft;
    if (!fixture_load(opt.fixture.c_str(), &ft)) return 1;
    if (opt.theme >= 0) sim_nvs_set_u32("uiThemes/" NVS_KEY_THEME, (uint32_t)opt.theme);

    lv_init();
    if (!sim_display_init(opt.headless, opt.zoom)) return 1;
    lv_png_init();
    initSpiffsDriver();
    initializeNVS();
    initializeTheme(loadThemeFromNVS());
    if (opt.theme >= 0 && (int)getCurrentThemePreset() != opt.theme) {
        fprintf(stderr, "[sim] theme '%s' is not available (missing assets); using '%s'\n",
                kThemes[opt.theme], kThemes[(int)getCurrentThemePreset()]);
        if (opt.strictTheme) return 3;
    }

    if (ft.fixed) setTime(ft.hour, ft.minute, ft.second, ft.day, ft.month, ft.year);
    else keepClockTime();

    listNetworks();  // main.cpp scans before building the UI
    initalizeOneScreen();
    if (loadSettingsFromNVSasU16(NVS_KEY_TUTORIAL_COMPLETED) == 0) {
        lv_obj_add_flag(statusBarObj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(leftTab, LV_OBJ_FLAG_HIDDEN);
        tutorialScreen();
    } else {
        // Same call as main.cpp. It matters: settingsScreen() leaves
        // activeScreen == activeScreenSettings during init, so this call is
        // what actually makes the home screen the active one.
        switchToScreen(activeScreenHome);
        if (startScreen != activeScreenHome) switchToScreen(startScreen);
        else if (opt.homeView > 0) homeCarouselSetView((homeView_t)opt.homeView);
    }
    if (galleryPage) gallery_show(opt.screen);

    uint32_t last = millis();
    const uint32_t loopStart = last;
    uint32_t lastSecond = 0;
    bool firstSecond = true;
    unsigned shotCount = 0;
    while (true) {
        uint32_t now = millis();
        lv_tick_inc(now - last);
        last = now;
        if (firstSecond || now - lastSecond >= 1000) {
            perSecond(ft.fixed);
            lastSecond = now;
            firstSecond = false;
        }
        lv_timer_handler();

        if (opt.headless) {
            if (now - loopStart >= (uint32_t)opt.settleMs) break;
            sim_clock_advance(5);
        } else {
            if (!sim_display_poll()) break;
            if (sim_display_take_screenshot_request()) {
                char path[64];
                snprintf(path, sizeof path, "screenshot-%02u.png", ++shotCount);
                if (sim_display_save_png(path)) printf("[sim] saved %s\n", path);
            }
            delay(5);
        }
    }

    int rc = 0;
    if (!opt.screenshot.empty()) {
        lv_refr_now(nullptr);
        if (sim_display_save_png(opt.screenshot.c_str())) printf("[sim] wrote %s\n", opt.screenshot.c_str());
        else rc = 1;
    }
    if (!opt.dump.empty()) {
        if (tree_dump(opt.dump.c_str())) printf("[sim] wrote %s\n", opt.dump.c_str());
        else rc = 1;
    }
    sim_display_shutdown();
    return rc;
}
