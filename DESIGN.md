# DESIGN.md: UI rules for the 800x480 LCD

These rules keep every design inside what this hardware draws well. They apply to wireframes, design artifacts, Figma files and LVGL code. Numbers come from the code; the file and line follow each one so you can check it.

**Hardware:** ESP32-S3 at 240 MHz, Waveshare 4.3" ST7262 RGB panel (800x480, about 217 PPI), GT911 capacitive touch, 8 MB flash, octal PSRAM. **Software:** LVGL 8.4, software rendering only (no GPU), RGB565 colour.

> **The device builds LVGL from `sdkconfig`, not from `include/lv_conf.h`** (`CONFIG_LV_CONF_SKIP=y`, `sdkconfig:2455`). When you need an LVGL setting, read `sdkconfig`. See [Simulator vs device config](#simulator-vs-device-config).

## 1. Hard rules

Do not break these without the owner's approval. Each one has a cost on the device.

1. **Canvas is 800x480 at 1x.** Design at 1x, whole pixels only. No fractional positions, no @2x assets.
2. **Use only the six theme fonts** (§4). A new size or weight is a new C file in flash. The app slot is about 81% full.
3. **Use only theme colour tokens** (§3). No raw hex values in screens. Every colour must work in all eight themes.
4. **No shadows, no blur, no gradients with more than 2 stops, no opacity on whole objects or groups, no image zoom or rotation.** See §6 for why.
5. **No animation of large areas.** No animated screen changes, no sliding panels, no full-screen fades. The panel scans at about 21 Hz. One approved exception: the stepped reels on the slot screen (§12).
6. **Icons are single-colour PNG silhouettes** with alpha, at 40x40 (status bar) or 56x56 (nav). The firmware tints them with the theme colour; the PNG colour is ignored.
7. **At most one full-screen image per screen.** One 800x480 PNG decodes to about 1.5 MB of PSRAM.
8. **Text uses ASCII 32-126 only.** The Inter fonts have no other glyphs. `°` exists only in `fontMedium16` and `fontExtraBold56`. `LV_SYMBOL_*` icons do not exist in any Inter font.
9. **Touch areas are at least 64x64 px.** A smaller visible element is fine if `lv_obj_set_ext_click_area` grows the hit area.
10. **Every UI change gets a simulator screenshot** (`make -C sim shot SCREEN=...`) before it counts as done.

## 2. Layout grid

```
 0                                                              800
 +---------------------------------------------------------------+ 0
 |  status bar: y 8, height 49, 40 px icons, labels fontMedium16 |
 +---------------------------------------------------------------+ 57
 |                                                               |
 +------+--------------------------------------------+-----------+ 90
 | nav  |  main area: x 100-744, y 90-450 (644x360)  |           |
 | x0   |  padding 20 -> inner 604x320               |           |
 | w88  |                                            |           |
 | 56px |                                            |           |
 | icons|                                            |           |
 +------+--------------------------------------------+-----------+ 450
 +---------------------------------------------------------------+ 480
```

| Region | Bounds | Source |
|---|---|---|
| Status bar | 800x49 at y 8; 40 px icons; 4 px icon-to-label gap; labels 112 px wide (temp and brightness 80) | `UISharedAssets.cpp:184` |
| Left nav | 88x360 at x 0, y 90; five 56 px icons, 20 px gap, x 16; hit area +10 px per side (76x76, no overlap) | `UISharedAssets.cpp:89` |
| Main area | 644x360, x 100-744, y 90-450; padding 20, radius 10, border 2 | `UISharedAssets.cpp:400` |
| Main area (Settings) | 644x392 | `UIScreens.cpp:1073` |
| Quad layout | four 295x165 boxes, 1 px border; title fontMedium24 at top +16, value fontExtraBold32 at bottom -16 | `UIScreens.cpp:150`, `:191` |
| Graph layout | 632x352 box; 600x248 line chart, 50 points, 4 px line | `UIScreens.cpp:2610`, `:2631` |
| Settings tab bar | 72 px, at the bottom | `UIScreens.cpp:1066` |

Rules for new work:
- Place content inside the main area. Do not overlap the status bar or the nav.
- Use spacing in multiples of 4 px.
- Corner radius: 16 for boxes, fields, buttons and dialogs. 24 for keyboard keys. 8 or 12 for bars. Fully round for sliders and radios.
- Border width: 1 for content boxes, 2 for the main area. Thicker borders are for emphasis only.
- Layouts use fixed positions (`lv_obj_set_pos`, `lv_obj_align`). Flex and grid are enabled but unused. Keep to fixed positions unless a list grows with data.

## 3. Colour tokens

A theme is a `uiTheme_t` (`include/UIThemes.h:19`). A design may use only these fields:

| Token | Use |
|---|---|
| `primaryColor` | Main values, icons, active states |
| `secondaryColor` | Accents, second data series |
| `backgroundColor` | Screen and box fill |
| `textColor` | All body text |
| `borderColor` | Box and divider lines |
| `defaultOpacity` (80 / 255, about 31%) | Inactive elements |
| `backgroundOpacity` (40 / 255, about 16%) | Box fills over the background image |

The eight presets live in `main/UIThemes.cpp`. Two of them use the same colour for primary, text and border (ACS_DEFAULT, BLOCKSTREAM_BLUE). Do not rely on primary and text being different colours.

Status colours (overheat, block found, offline) are not tokens yet. Before you add one, add it to `uiTheme_t` and to all eight presets.

**RGB565:** the panel shows 5-6-5 bit colour. Similar colours merge, and smooth gradients band. Pick colours that stay distinct after the 565 conversion. The simulator shows this exactly.

**Partial fill opacity is fine on small objects.** The code already uses 50% (overlays), 80% (fields, keyboard), 70/30% (bars) and 30% (tab buttons).

## 4. Fonts

All fonts are Inter, made with `lv_font_conv`, range 32-126, with kerning pairs. Use the token name in designs and code.

| Token | Real size | Line height | Glyph extras | Use |
|---|---|---|---|---|
| `fontMedium16` | **19 px** (file `interMedium16_19px (1).c`) | 24 | `°` | Labels, status bar, body text |
| `fontMedium24` | 24 px | 29 | none | Box titles, settings |
| `fontExtraBold32` | 32 px | 38 | none | Values in boxes |
| `fontExtraBold56` | 56 px | 68 | `°` | Large values |
| `fontExtraBold72` | 72 px | 86 | none | Block height |
| `fontExtraBold144` | 144 px | 173 | none | Clock only |

- The smallest text is 19 px. Do not go smaller; the panel is read from about arm's length.
- `fontMedium16` is 19 px, not 16. Draw it at 19 px in wireframes.
- Montserrat 14, 16, 24, 32 and 48 are compiled for LVGL symbols only. Do not use them for text.
- A new font file costs flash. `fontExtraBold144` alone is 1.06 MB of C source. Ask before adding one, and remove an old one if you can.

## 5. Images

- All images are PNG files in `data/`, served from SPIFFS as `S:/name.png`. The SPIFFS path buffer is 32 characters (`spiffsDriver.cpp:13`), so keep file names short.
- The PNG decoder unpacks to RGBA at 4 bytes per pixel. A 56x56 icon costs 12.5 KB; an 800x480 background costs 1.5 MB.
- Name files by their real size: `name40x40.png`. Check the size matches the name.
- Use flat art. Photos and noise compress badly and look poor in RGB565.
- Logos are full colour and are not tinted. Icons are tinted (rule 6).
- SPIFFS is 3 MB; `data/` uses about 0.59 MB today.

## 6. Effects and why they are limited

| Effect | Status | Reason |
|---|---|---|
| Drop shadow | Not allowed | Shadow cache is 0 (`sdkconfig:2498`). Software shadows are redrawn on every refresh. |
| Blur, backdrop blur | Not possible | LVGL 8 has no blur. |
| Gradient | 2 stops max, use rarely | Gradient cache is 0 and there is no dithering, so RGB565 bands. A mask gradient was removed "due to performance" (`UIScreens.cpp:621`). |
| Opacity on a whole object or group | Not allowed | It needs a layer. The layer buffer is 1 KB (`sdkconfig:2500`), so LVGL draws it in many slow chunks. |
| Image zoom or rotation | Not allowed | Software transform of every pixel on every redraw. |
| Arcs, meters, canvas | Avoid | Anti-aliased arcs are costly. None are used today. |
| Press feedback | Built in | The LVGL theme grows a pressed object with an 80 ms transition. Do not add more. |

## 7. Motion and refresh

- LVGL refreshes every 40 ms at most (`sdkconfig:2484`). The panel scans at about 21 Hz (9 MHz pixel clock).
- The display uses two full frame buffers in direct mode. Every flush waits for VSYNC. A large changed area forces a full-screen copy (`lvgl_port_v8.cpp:221`).
- Keep changed areas small. Update labels, not whole boxes.
- Refresh rates in use: status bar and stat labels 500 ms, clock 1 s, charts 2 s. Do not update text faster than 500 ms. Exception: the slot reels step every 70 ms while they spin (§12).
- No `lv_anim` is used. Screen and tab changes use `LV_ANIM_OFF`. Keep it that way unless a device test shows a smooth result.

## 8. Components

Reuse these before you build something new. Add a new reusable component to this list.

| Component | Function | Where |
|---|---|---|
| Status bar | `statusBar` | `UISharedAssets.cpp:184` |
| Left nav | `lvglTabIcons` | `UISharedAssets.cpp:89` |
| Main area | `mainContainer` | `UISharedAssets.cpp:400` |
| Background image | `backgroundImage` | `UISharedAssets.cpp:174` |
| Four-box grid | `quadContainer`, `quadContainerContent` | `UIScreens.cpp:150`, `:191` |
| Line chart box | `graphContainer`, `graphContainerContent` | `UIScreens.cpp:2610`, `:2631` |
| Overlays | confirm, overheat, block found | `UIScreens.cpp:1865`, `:1938`, `:2488` |
| Slot reels and SPIN button | `slotScreen` | `slotScreen.cpp` |

## 9. Design workflow

1. Start from the current screen: run `make -C sim shot SCREEN=<name>` and use the PNG as the base. For tokens, fonts and icons, use `make -C sim gallery`; it renders the `tokens` and `type` pages from the real build for every theme.
2. Design at 800x480, 1x. Name every colour by token and every text style by font token.
3. Label each element with its LVGL type (label, image, container, bar, chart, button).
4. Check the design against §1 before you write code.
5. Build it in `main/`, reusing §8 components.
6. Run `make -C sim shot` for every theme that changes the look. Compare it with the design.
7. Test on a device for anything in §10.

## 10. What the simulator cannot show

The simulator draws the same pixels as LVGL. It cannot show:
- frame rate, tearing or redraw cost
- PSRAM and heap limits
- touch feel
- panel gamma, contrast and viewing angle

Test on a device before you merge a change that adds motion, a large image, a new font, a larger changed area or a faster update.

### Simulator vs device config

The simulator builds LVGL from the same `sdkconfig` as the device. `sim/CMakeLists.txt` turns the `CONFIG_LV_*` lines into a header at configure time, so a change to `sdkconfig` reaches the simulator on the next build. The only simulator overrides: an LVGL assert aborts instead of halting, and `-DSIM_PERF_MONITOR=ON` turns on the FPS overlay.

## 11. Known issues that affect design

- BLOCKSTREAM_JADE, BLOCKSTREAM_BLUE and SOLO_SATOSHI point to images that are not in `data/`. They fall back to the default theme.
- SOLO_MINING_CO has malformed hex values in `UIThemes.cpp:177` (`0xc5900F1`, `0xffffffff`).
- TBC uses `logo1 = "na.png"` with no `S:` prefix.
- `temp40x40.png` is 16x36.
- TBC_ALT uses dark blue `#00448B` as primary on `#181410`, so icons and values have low contrast. Text at reduced opacity is also hard to read in BITAXE_RED.
- The Bitcoin nav icon sits on top of Home in the first slot. Home shows only when you are away from the Home screen.
- The home clock box is 672 px wide, wider than the 644 px main area.
- `fontMedium16` is compiled from a file named `interMedium16_19px (1).c`. The real 16 px file is unused.
- `include/lvgl_port_v8.h:7` and `include/fonts.h:4` include `include/lv_conf.h`. In a file that has already loaded LVGL, this redefines `LV_*` macros with `lv_conf.h` values, which differ from `sdkconfig` (default font, press effect, Montserrat sizes). The simulator copies this behaviour.
- Chart axis labels on the Mining screen use the default font (Montserrat 16), not an Inter token.
- `LV_USE_DEMO_BENCHMARK 01` (octal 1) is on, and `main.cpp` includes the demos. That costs flash.

## 12. Slot machine screen ("Lucky Block")

A free-play slot machine in `main/slotScreen.cpp`, reached from the fifth nav icon (`slots56x56.png`). Players win points only. Points have no cash value, cannot be bought, and cannot be turned into sats. Do not add a paid spin or a sats prize without a legal review: a paid spin with a prize is likely regulated gambling.

**Layout (main area, inner 604x320):**

| Element | Bounds | Font / token |
|---|---|---|
| Title "LUCKY BLOCK" | top left | `fontMedium24`, `textColor` |
| Points | top right | `fontMedium24`, `primaryColor` |
| Three reels | 152x180 each, 12 px gap, y 40; radius 16, border 1 | box `backgroundColor` at `backgroundOpacity`, `borderColor` |
| SPIN button | 112x180, right of the reels | `primaryColor` fill, label `fontMedium24` in `backgroundColor`; fill at `defaultOpacity` when there are no spins |
| Result line | under the reels, centred, 488 px wide | `fontExtraBold32`, `primaryColor` |
| Spins left / how to earn | bottom left / bottom right | `fontMedium16`, `textColor` |

**Symbols are text, not images.** `7`, `#` and `B` use `fontExtraBold144`; `BAR` uses `fontExtraBold56`. The Bitcoin sign is the `B` plus two 12x16 bars in `primaryColor` above and below its stem. No new font or image was needed.

**Motion (approved exception to rule 5).** A spin steps each reel's label every 70 ms (about 14 steps per second). Only the three reel boxes redraw, about 20% of the screen. The reels stop left to right at about 0.85 s, 1.25 s and 1.65 s. A win flashes the winning reels' border (1 px to 4 px, `primaryColor`) 8 times at 250 ms. There is no `lv_anim`, no scrolling strip and no full-screen effect. **Test on a device**: the simulator cannot show tearing or frame rate.

**Input.** A downward swipe on the reels, the SPIN button, or an optional lever. The lever is a switch from the Sensor header pin (GPIO6) to GND, with the internal pull-up (`slotHardware.cpp`). A pull on Home, Mining, Activity or Bitcoin jumps to this screen and spins.

**Spins and payouts.** 5 free spins a day, refilled at local midnight. 1 bonus spin per 500 accepted shares, and 3 for a new best difficulty (bonus spins cap at 99). Free spins are used first. Payouts: 777 = 1000, Bitcoin x3 = 500, BAR x3 = 100, # x3 = 50, two Bitcoin = 25, one Bitcoin = 5. State is in NVS namespace `uiSlots`.

