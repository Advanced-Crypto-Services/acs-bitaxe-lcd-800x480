# ACS Bitaxe LCD (800x480) firmware

ESP32-S3 firmware for the Waveshare 4.3" touch LCD add-on. LVGL 8.4 + Arduino-as-component on ESP-IDF 5.1. The UI gets miner data from esp-miner over a UART register protocol (BAP, see `main/BAP.cpp` and `include/BAP.h`).

## Commands

ESP-IDF v5.1.4, target esp32s3 (`sdkconfig`). Keep the version in step across `dependencies.lock`, `.devcontainer/Dockerfile` and `.github/workflows/ci.yml`.

Run these without the board:

```bash
idf.py build                  # firmware + SPIFFS image from data/; CI runs this too
make -C sim shots             # every screen as a PNG in sim/out/ (see below)
make -C sim design-system-check && make -C sim figma-check
git clang-format              # format only the lines you changed (.clang-format)
idf.py clang-check            # clang-tidy on the firmware sources (.clang-tidy)
```

These need the board on USB. Do not run them unless the user says the board is attached:

```bash
idf.py -p <PORT> flash monitor   # flash firmware + SPIFFS, then open the serial log
```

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

## Keep the design system and Figma in sync (required)

The code is the source of truth. Two mirrors must always match it:
- the **"ACS Bitaxe LCD (public firmware)" Design System artifact** (https://claude.ai/artifact/4DytUbaxHxugbT1xMiQ8Ba)
- the **Figma file "ACS Bitaxe V2"** (https://www.figma.com/design/CN1rOa29DX0lZefxL5KAo1)

A change affects the design if it touches a UI file in `main/` (screens, `UIThemes.cpp`, `UISharedAssets.cpp`, `UIScreens.cpp`, fonts), `include/UIThemes.h`, an image in `data/`, `DESIGN.md`, the `CONFIG_LV_*` lines in `sdkconfig`, or the gallery and generator in `sim/`.

After such a change, in the same task and before you report it done:

1. Run `make -C sim design-system-check`. If it fails, re-sync the artifact as "Design System artifact" in `sim/README.md` says. Commit `sim/design-system.lock.json` with the change.
2. Run `make -C sim figma-check`. If it fails, update the Figma file for the same change: variables for tokens, components for shared UI, and the affected screens ("Figma file" in `sim/README.md`). Then run `make -C sim figma-accept` and commit `sim/figma.lock.json`.
3. In your summary, give both check results and the Figma changes. If a sync could not run (no access, a tool failure), say so. Do not report the task done.

Do not edit the artifact by hand. Its page is read-only (`"editing": "code"`): change the code, then re-sync.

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
