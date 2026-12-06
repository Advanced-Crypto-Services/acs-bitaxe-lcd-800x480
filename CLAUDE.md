# ACS Bitaxe LCD (800x480) firmware

ESP32-S3 firmware for the Waveshare 4.3" touch LCD add-on. LVGL 8.4 + Arduino-as-component on ESP-IDF 5.1. The UI gets miner data from esp-miner over a UART register protocol (BAP, see `main/BAP.cpp` and `include/BAP.h`).

## UI design rules

Read `DESIGN.md` before any UI, wireframe or design work. It holds the layout grid, tokens, fonts and hardware limits. These rules are not negotiable without the owner's approval:

- Use only theme colour tokens (`uiTheme_t`) and the six font tokens. No raw hex, no new font sizes.
- No shadows, blur, multi-stop gradients, whole-object opacity, image zoom or rotation, or large-area animation.
- Icons are single-colour 40x40 or 56x56 PNGs; at most one full-screen image per screen.
- Text is ASCII 32-126. `°` exists only in `fontMedium16` and `fontExtraBold56`.
- Touch areas are at least 64x64 px.
- LVGL settings come from `sdkconfig` (`CONFIG_LV_CONF_SKIP=y`), not `include/lv_conf.h`.
- If a request breaks a rule, say which rule and propose an option that fits. Do not build it silently.
- Update `DESIGN.md` when you add a component, token or font, or change the layout grid.

## Check UI changes with the desktop simulator

Build and flash take minutes. Use the simulator in `sim/` for every UI change:

```bash
make -C sim shot SCREEN=home        # writes sim/out/home.png; open it to check the result
make -C sim shots                   # all screens
make -C sim shot SCREEN=home FIXTURE=fixtures/overheat.json
```

- Look at the PNG after each change. Do not report a UI change as done without a screenshot.
- Add a fixture in `sim/fixtures/` to show a state (alarms, offline, edge-case values).
- A new UI source file must also go into `FW_SOURCES` in `sim/CMakeLists.txt`.
- The simulator cannot show frame rate, memory limits or touch feel. Say so when a change could affect them.

See `sim/README.md` for details.
