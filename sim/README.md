# LCD desktop simulator

Run the real LCD screen code on your computer. Edit a screen, save, and see the change in about one second. You do not need to build or flash firmware.

The simulator compiles the firmware's UI files from `../main` without changes. It uses the same LVGL version (8.4, from `../managed_components`), the same LVGL settings (read from `../sdkconfig`, as on the device), fonts and `data/` images. Small shims replace the Arduino, ESP-IDF and hardware calls.

![Home screen](docs/home.png)

## Setup

macOS:

```bash
brew install cmake sdl2
brew install watchexec   # optional: instant reload in watch mode
```

Ubuntu / Debian:

```bash
sudo apt install cmake build-essential libsdl2-dev zlib1g-dev
```

Without SDL2 the build still works, but only for headless screenshots.

## Daily use

Run all commands from this `sim/` folder.

| Task | Command |
|---|---|
| Build | `make` |
| Open the window | `make run` |
| Open on another screen | `make run SCREEN=mining` |
| Rebuild and relaunch on every save | `make watch` |
| Save a PNG of one screen | `make shot SCREEN=home` → `out/home.png` |
| Save PNGs of every screen | `make shots` |
| Design-system PNGs for every theme | `make gallery` → `out/gallery/<theme>/*.png` |
| Files for the Design System artifact | `make design-system`, then `make design-system BLOBS=...` |
| Use another state | `make run FIXTURE=fixtures/overheat.json` |
| Use another theme | `make run THEME=bitaxe-red` |
| Bigger window | `make run ZOOM=2` |

Screens: `home`, `mining`, `activity`, `bitcoin`, `settings`.

Gallery pages: `tokens` (colour tokens, opacities, icons) and `type` (the six fonts with their line boxes). They read every value from the live theme, so they always match the firmware. `make gallery` renders both pages plus every screen for each theme, and skips themes whose assets are missing.

In the window, click to touch. Press **S** to save a screenshot and **Q** to quit.

The window shows each LCD pixel as a sharp square block, also on Retina screens. Drag the window edge to resize it: the image scales by whole numbers only (1×, 2×, 3×) and gets black borders if needed. The panel has only 800×480 pixels, so a bigger window shows bigger pixels, not more detail.

You can also call the binary directly. Run `./build/lcd-sim --help` for all options.

```bash
./build/lcd-sim --screen activity --fixture fixtures/offline.json --screenshot out/offline.png
```

## Fixtures (mock data)

A fixture is a JSON file that sets what the miner would send over BAP. It also sets mempool data, WiFi state, NVS values and the clock. See `fixtures/default.json` for every field.

- `"extends": "default.json"` loads another fixture first. Then you only list the fields that change. See `fixtures/overheat.json`.
- `"time": "2026-12-06T14:32:00"` freezes the clock, so screenshots repeat exactly. Use `"time": "host"` to follow your computer's clock.
- `"nvs"` keys are `"namespace/key"`, for example `"uiThemes/themePreset": 0`.
- Units follow BAP: input voltage and domain voltage in mV, current in mA, hashrate in GH/s.

Included fixtures: `default`, `overheat`, `block-found`, `offline`.

## How it works

| Firmware file | In the simulator |
|---|---|
| `UIScreens.cpp`, `homescreen.cpp`, other screens, `UIThemes.cpp`, `BAP.cpp`, `NVS.cpp`, `Clock.cpp`, fonts | Compiled unchanged |
| `main.cpp` | `src/sim_main.cpp` repeats its startup steps and the once-per-second work |
| `lvgl_port_v8.cpp` | `src/sim_display.cpp`: an SDL window, or memory only for headless runs |
| `mempoolAPI.c`, `wifiFeatures.cpp`, `httpServer.cpp`, `lcdSettings.cpp` | `src/stubs/`: data comes from the fixture |
| Arduino, SPIFFS, NVS, WiFi, FreeRTOS | `shims/`: SPIFFS reads the repo `data/` folder; NVS is kept in memory (`--nvs file.json` keeps it between runs) |

`Serial2` acts as the miner end of the BAP link. It ACKs every frame the UI sends, so settings writes do not time out. Run with `--verbose` to see each register the UI writes.

Headless runs use a virtual clock: `delay()` advances time without sleeping. A screenshot takes about 0.1 s.

## Limits

The simulator shows layout, colors, fonts, images and text exactly as LVGL draws them. It does **not** show:

- frame rate, RGB panel tearing, or PSRAM bandwidth
- heap and PSRAM limits (the host has much more memory)
- touch feel on the real panel
- UART timing and real BAP traffic

Check on a device before you merge UI changes. Use `idf.py app-flash` so you do not rewrite the 3 MB SPIFFS partition each time.

## Adding a new firmware source file

If you add a UI `.cpp` file to `main/CMakeLists.txt`, also add it to `FW_SOURCES` in `sim/CMakeLists.txt`. If the file calls new hardware APIs, add a shim in `shims/` or a stub in `src/stubs/`.

## Design System artifact

`scripts/design_system.py` builds the files of the "ACS Bitaxe LCD" Design System artifact from the firmware: colour tokens parsed from `main/UIThemes.cpp`, layout and type tokens, `DESIGN.md`, component cards and every screen rendered per theme. `design-system.lock.json` (committed) records what was last published: each image's hash and upload id, and each generated file's hash.

The artifact is https://claude.ai/artifact/Me9niXoByZPvXrHcaF2djT (slug in `ARTIFACT` at the top of the script). It belongs to the ACS claude.ai organization. A session signed in to another organization gets a 403 and cannot re-sync it. In that case, publish a new copy: create an artifact from the Design System type, upload every image (reset the lock to `{"artifact": {}, "assets": {}, "files": {}}`), run phase 2 without `INDEX`, and update `ARTIFACT`, this line and `CLAUDE.md`.

| Task | Command |
|---|---|
| Is the artifact in sync with the code? | `make design-system-check` (exit 1 if not) |
| Phase 1: render, list changed images | `make design-system` |
| Phase 2: write files, list what to publish | `make design-system BLOBS=<ids.json> INDEX=<live index>` |
| After publishing: record it | `make design-system-accept`, then commit the lock |

To re-sync (Claude Code does this when asked to "re-sync the ACS Bitaxe LCD design system"):

1. Run `make design-system`. It lists the images that changed.
2. Upload only those images to the artifact. Save a JSON map of each key to its new upload id (`{}` if none).
3. Read the artifact's live `project/design-system.json` and save it.
4. Run `make design-system BLOBS=<map> INDEX=<saved index>`. It lists the files to publish.
5. Publish those files, then `project/design-system.json` alone, last.
6. Run `make design-system-accept` and commit `sim/design-system.lock.json`.
7. Run `make design-system-check`. It must report "in sync".

Renders are deterministic (fixed fixture clock, virtual time), so an unchanged screen never shows as changed.

## Figma file

The Figma file "ACS Bitaxe V2" (https://www.figma.com/design/CN1rOa29DX0lZefxL5KAo1) mirrors the code on three pages. Its other pages are older hand-made work and are not synced.

| Page | Contents |
|---|---|
| DS / Foundations | `Theme` variables (5 colours, 2 opacities; one mode per `uiTheme_t` preset), `Layout` variables (grid, radius, border), the six font text styles, a specimen |
| DS / Components | Icons (PNG mask tinted by `primaryColor`), backgrounds, StatusBar, LeftNav, QuadBox, GraphCard, Button, TextField, SettingsTabBar, the two overlays |
| DS / Screens | Home, Mining, Activity, Bitcoin, the overheat and block-found states, the six Settings tabs, and Activity in every theme |

The build reads the device's own layout. `lcd-sim --dump FILE` writes the LVGL object tree of a screen as JSON: geometry, styles, text, images and charts, with colours and fonts named by their tokens. Colours that are not tokens stay raw, and the builder reports them.

| Task | Command |
|---|---|
| Does Figma still match the code? | `make figma-check` (exit 1 if not) |
| Dump every screen state to `out/tree/` | `make figma-tree` |
| Write the use_figma script for one build task | `make figma-payload TASK=components` (or `screens`, `settings`) |
| After updating Figma: record it | `make figma-accept`, then commit `figma.lock.json` |

`figma.lock.json` holds the Figma ids (pages, variables, styles, components) and a hash of each build input: the theme tokens, the tree dumps and `scripts/figma/*.js`.

To re-sync after a design change:

1. Run `make figma-check`. It names the inputs that changed.
2. Update only the affected Figma assets with the Figma MCP `use_figma` tool. Change variables in place, and edit components in place so their instances update. Rebuild a screen only if its layout changed.
3. For a new component or screen, add it to `scripts/figma/*.js` and run its task. A task skips assets that exist.
4. Record new ids in `figma.lock.json`, run `make figma-accept`, and commit the lock.

Builder notes:
- `setBoundVariableForPaint` drops the paint opacity, so `paint()` in `lib.js` sets the opacity after it binds the variable.
- Status colours (#FF0000), the list separator (#E6E2E6), the chart axis grey and the placeholder grey are not tokens yet. They stay raw in Figma until `uiTheme_t` gets them.
- Figma's Inter differs slightly from the `lv_font_conv` bitmaps. About 3 to 6% of pixels differ from the simulator render, almost all of them at glyph edges.

