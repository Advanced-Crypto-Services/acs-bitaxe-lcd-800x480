#!/usr/bin/env python3
"""Build the Design System artifact's files from the firmware and the simulator.

The artifact must stay in sync with the code. sim/design-system.lock.json (committed) records
what was last published: each image's sha256 and upload id, and each generated file's sha256.

  (no args)       Phase 1. Render every screen, compare images with the lock, and write
                  out/design-system/assets.json; its "upload" map lists only changed images.
  --blobs FILE    Phase 2. FILE maps the uploaded keys to their new ids (may be {}). Writes
                  out/design-system/project/ and lock.next.json, and prints the files to publish.
  --index FILE    With --blobs: the artifact's current project/design-system.json, read just
                  before publishing, so its keys are kept and only lastChange and assets change.
  --accept        After a successful publish: copy lock.next.json over the committed lock.
  --check         Render and regenerate, then exit 1 if the artifact is out of date.

Colour values come from main/UIThemes.cpp; every picture comes from the real LVGL build.
Run from sim/:  make design-system | make design-system BLOBS=f INDEX=f | make design-system-check
"""
import argparse
import datetime as dt
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

SIM = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(SIM)
OUT = os.path.join(SIM, "out", "design-system")
PROJ = os.path.join(OUT, "project")
BIN = os.path.join(SIM, "build", "lcd-sim")
FIXTURES = os.path.join(SIM, "fixtures")
LOCK = os.path.join(SIM, "design-system.lock.json")
LOCK_NEXT = os.path.join(OUT, "lock.next.json")
ARTIFACT = {"slug": "a726b567-cf2a-47bb-a597-222164662116", "title": "ACS Bitaxe LCD",
            "url": "https://claude.ai/artifact/Me9niXoByZPvXrHcaF2djT"}

# themeName in UIThemes.cpp -> simulator theme id (same order as kThemes in sim_main.cpp)
THEMES = [
    ("THEME_ACS_DEFAULT", "acs", "ACS Default"),
    ("THEME_BITAXE_RED", "bitaxe-red", "Bitaxe Red"),
    ("THEME_BLOCKSTREAM_JADE", "jade", "Blockstream Jade"),
    ("THEME_BLOCKSTREAM_BLUE", "blue", "Blockstream Blue"),
    ("THEME_SOLO_SATOSHI", "solo-satoshi", "Solo Satoshi"),
    ("THEME_SOLO_MINING_CO", "solo-mining-co", "Solo Mining Co"),
    ("THEME_TBC", "tbc", "TBC"),
    ("THEME_TBC_ALT", "tbc-alt", "TBC Alt"),
]
COLOR_FIELDS = ["primaryColor", "secondaryColor", "backgroundColor", "textColor", "borderColor"]
PAGES = ["tokens", "type", "home", "mining", "activity", "bitcoin", "settings", "slots"]
OVERLAYS = [("overheat", "overheat.json"), ("block-found", "block-found.json")]
ICONS = ["house.png", "pickaxe.png", "activity.png", "bitcoin.png", "slots56x56.png", "settings56by56.png",
         "bitcoin40x40.png", "plugZap40x40.png", "cpu40x40.png", "temp40x40.png",
         "brightness40x40.png", "wifi40x40.png"]
LOGOS = ["Logos.png", "openSourceBitcoinMining.png", "TBCLogo.png", "soloMiningCo.png",
         "publicPool200x200.png"]
BACKGROUNDS = ["UIBackgroundACSDEFAULT.png", "UIBackgroundBITAXERED.png", "UIBackgroundTBC.png"]


# ---------------------------------------------------------------- source data
def parse_themes():
    """Colour fields and opacities per themeName, as lv_color_hex() truncates them (24 bits)."""
    src = open(os.path.join(REPO, "main", "UIThemes.cpp")).read()
    themes = {}
    # Both `(uiTheme_t){...}` and `static const uiTheme_t defaultTheme = {...}`.
    for m in re.finditer(r"(?:\(uiTheme_t\)\s*|uiTheme_t\s+\w+\s*=\s*)\{(.*?)\};", src, re.S):
        body = m.group(1)
        name = re.search(r'\.themeName\s*=\s*"([A-Z_]+)"', body)
        if not name:
            continue
        t = {}
        for f in COLOR_FIELDS:
            v = re.search(r"\.%s\s*=\s*lv_color_hex\((0x[0-9A-Fa-f]+)\)" % f, body)
            if v:
                t[f] = int(v.group(1), 16) & 0xFFFFFF
        for f in ("defaultOpacity", "backgroundOpacity"):
            v = re.search(r"\.%s\s*=\s*(\d+)" % f, body)
            if v:
                t[f] = int(v.group(1))
        themes.setdefault(name.group(1), t)
    missing = [n for n, _, _ in THEMES if n not in themes]
    if missing:
        sys.exit("design_system.py: no theme block for %s in UIThemes.cpp" % ", ".join(missing))
    return themes


def panel(rgb):
    """The colour after RGB565 quantisation, expanded the way lv_color_to32() does."""
    r, g, b = (rgb >> 19) & 0x1F, (rgb >> 10) & 0x3F, (rgb >> 3) & 0x1F
    return ((r * 263 + 7) >> 5) << 16 | ((g * 259 + 3) >> 6) << 8 | ((b * 263 + 7) >> 5)


def luminance(rgb):
    def ch(c):
        c /= 255
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
    return 0.2126 * ch(rgb >> 16 & 255) + 0.7152 * ch(rgb >> 8 & 255) + 0.0722 * ch(rgb & 255)


def contrast(a, b):
    la, lb = sorted((luminance(panel(a)), luminance(panel(b))), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def hx(v):
    return "#%06x" % v


def git(*args):
    return subprocess.run(["git", "-C", REPO, *args], capture_output=True, text=True).stdout.strip()


# ---------------------------------------------------------------- phase 1
def render():
    """Gallery pages and screens per theme (make gallery), plus overlay states."""
    subprocess.run(["make", "-s", "-C", SIM, "gallery"], check=True)
    gallery = os.path.join(SIM, "out", "gallery")
    available = [tid for _, tid, _ in THEMES if os.path.isdir(os.path.join(gallery, tid))]
    for tid in available:
        for name, fx in OVERLAYS:
            out = os.path.join(gallery, tid, name + ".png")
            subprocess.run([BIN, "--screen", "home", "--fixture", os.path.join(FIXTURES, fx),
                            "--theme", tid, "--strict-theme", "--screenshot", out],
                           check=True, capture_output=True)
    return available


def sha_file(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


def load_lock():
    if os.path.isfile(LOCK):
        return json.load(open(LOCK))
    return {"artifact": ARTIFACT, "assets": {}, "files": {}}


def phase1():
    available = render()
    gallery = os.path.join(SIM, "out", "gallery")
    data = os.path.join(REPO, "data")
    assets = {}
    for tid in available:
        for p in PAGES + [n for n, _ in OVERLAYS]:
            assets["Screens/%s/%s.png" % (tid, p)] = os.path.join(gallery, tid, p + ".png")
    for group, files in (("Icons", ICONS), ("Logos", LOGOS), ("Backgrounds", BACKGROUNDS)):
        for f in files:
            assets["%s/%s" % (group, f)] = os.path.join(data, f)
    for k, path in assets.items():
        if not os.path.isfile(path):
            sys.exit("design_system.py: missing %s for %s" % (path, k))
    locked = load_lock()["assets"]
    upload = {k: p for k, p in assets.items() if locked.get(k, {}).get("sha256") != sha_file(p)}
    removed = sorted(k for k in locked if k not in assets)
    os.makedirs(OUT, exist_ok=True)
    json.dump({"available": available, "assets": assets, "upload": upload, "removed": removed},
              open(os.path.join(OUT, "assets.json"), "w"), indent=1)
    print("[design-system] %d of %d images changed and need upload (%s)" %
          (len(upload), len(assets), os.path.join(OUT, "assets.json")))
    for k in upload:
        print("  upload  %s" % k)
    for k in removed:
        print("  gone    %s (no longer rendered; remove its record)" % k)
    return upload, removed


# ---------------------------------------------------------------- phase 2
def write(rel, text):
    path = os.path.join(PROJ, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def tokens_json(themes, available, meta):
    ids = [tid for _, tid, _ in THEMES]
    usage = {
        "primaryColor": "Main values, icons (tinted at full strength), active states, chart series.",
        "secondaryColor": "Accents and a second data series.",
        "backgroundColor": "Screen and box fill. Boxes over the background image use it at opacity-background.",
        "textColor": "All body text, labels and values.",
        "borderColor": "Box outlines (border-content), the main area (border-main) and chart baselines.",
    }
    pairs = {"textColor": 4.5, "primaryColor": 3.0, "secondaryColor": 3.0, "borderColor": 3.0}
    colors = []
    for f in COLOR_FIELDS:
        value, notes = {}, []
        for name, tid, label in THEMES:
            v = themes[name][f]
            value[tid] = hx(v)
            if panel(v) != v:
                notes.append("%s shows %s on the panel" % (label, hx(panel(v))))
            if f in pairs:
                c = contrast(v, themes[name]["backgroundColor"])
                if c < pairs[f]:
                    notes.append("%s fails %.1f:1 on backgroundColor (%.2f:1)" % (label, pairs[f], c))
        u = usage[f]
        if notes:
            u += " Panel and contrast: " + "; ".join(notes) + "."
        colors.append({"name": f, "value": value, "usage": u[:1000]})

    def tok(name, value, use):
        return {"name": name, "value": value, "usage": use}

    acs = themes["THEME_ACS_DEFAULT"]
    return {
        "name": "ACS Bitaxe LCD",
        "version": 1,
        "meta": meta,
        "color": {
            "themes": [{"id": tid, "name": label + ("" if tid in available else " (falls back to ACS)")}
                       for _, tid, label in THEMES],
            "tokens": colors,
        },
        "type": {
            "fonts": [],
            "families": {"inter": "Inter, system-ui, sans-serif"},
            "groups": [{
                "name": "Device fonts",
                "family": "inter",
                "styles": [
                    {"name": "fontMedium16", "fontSize": "19px", "lineHeight": "24px", "fontWeight": 500,
                     "sample": "Hashrate 512 GH/s  58°C",
                     "usage": "Labels, status bar, body text. Named 16 but compiled at 19 px (interMedium16_19px). Has the degree sign."},
                    {"name": "fontMedium24", "fontSize": "24px", "lineHeight": "29px", "fontWeight": 500, "opticalSize": 24,
                     "sample": "Accepted shares 1,204", "usage": "Box titles, settings rows, chart titles."},
                    {"name": "fontExtraBold32", "fontSize": "32px", "lineHeight": "38px", "fontWeight": 800, "opticalSize": 28,
                     "sample": "512.4 GH/s", "usage": "Values in quad boxes."},
                    {"name": "fontExtraBold56", "fontSize": "56px", "lineHeight": "68px", "fontWeight": 800, "opticalSize": 28,
                     "sample": "58°C  1.19 V", "usage": "Large values. Has the degree sign."},
                    {"name": "fontExtraBold72", "fontSize": "72px", "lineHeight": "86px", "fontWeight": 800, "opticalSize": 32,
                     "sample": "873,412", "usage": "Block height on Home."},
                    {"name": "fontExtraBold144", "fontSize": "144px", "lineHeight": "173px", "fontWeight": 800, "opticalSize": 32,
                     "sample": "21:45", "usage": "The Home clock only. 1.06 MB of C source: never add another size this large."},
                ],
            }],
        },
        "spacing": {"tokens": [
            tok("space-4", "4px", "Icon-to-label gap in the status bar. New spacing is a multiple of 4."),
            tok("space-8", "8px", "Status bar top offset; small gaps."),
            tok("space-16", "16px", "Text inset inside boxes (quad titles and values, chart labels)."),
            tok("space-20", "20px", "Main area padding (theme default for this display)."),
            tok("space-24", "24px", "Screen margin and settings padding."),
            tok("space-nav", "20px", "Gap between the five 56 px nav icons (5 x 56 + 4 x 20 = 360)."),
        ]},
        "radius": {"tokens": [
            tok("radius-bar-sm", "8px", "Thin progress bars."),
            tok("radius-main", "10px", "The main area (theme default)."),
            tok("radius-bar", "12px", "Thick progress bars."),
            tok("radius-md", "16px", "Boxes, fields, buttons and dialogs. The default radius."),
            tok("radius-key", "24px", "Keyboard keys."),
            tok("radius-round", "50%", "Slider knobs and radio buttons."),
        ]},
        "layout": {"note": "Fixed positions on the 800x480 canvas, from UISharedAssets.cpp and UIScreens.cpp.", "tokens": [
            tok("canvas-width", "800px", "Panel width. Design at 1x, whole pixels."),
            tok("canvas-height", "480px", "Panel height."),
            tok("statusbar-height", "49px", "Status bar, top of screen at y 8."),
            tok("nav-width", "88px", "Left nav column at x 0, y 90, 360 px tall."),
            tok("main-x", "100px", "Main area left edge."),
            tok("main-y", "90px", "Main area top edge."),
            tok("main-width", "644px", "Main area width (inner 604 after padding)."),
            tok("main-height", "360px", "Main area height (392 on Settings)."),
            tok("quad-width", "295px", "One box of the four-box grid."),
            tok("quad-height", "165px", "One box of the four-box grid."),
            tok("icon-nav", "56px", "Nav icon size."),
            tok("icon-status", "40px", "Status bar icon size."),
            tok("touch-min", "64px", "Smallest touch area. Grow small elements with lv_obj_set_ext_click_area."),
        ]},
        "borderWidth": {"tokens": [
            tok("border-content", "1px", "Content boxes (quad, chart box)."),
            tok("border-main", "2px", "The main area."),
            tok("border-chart", "4px", "Chart baseline."),
        ]},
        "opacity": {"note": "LVGL opacity is 0-255; values here are that number / 255. Fill opacity only: never on a whole object.", "tokens": [
            tok("opacity-default", "%.3f" % (acs["defaultOpacity"] / 255), "defaultOpacity (%d/255). Inactive elements." % acs["defaultOpacity"]),
            tok("opacity-background", "%.3f" % (acs["backgroundOpacity"] / 255), "backgroundOpacity (%d/255). Box fills over the background image." % acs["backgroundOpacity"]),
            tok("opacity-overlay", "0.5", "Semi-transparent overlay fills."),
            tok("opacity-field", "0.8", "Text fields and the keyboard."),
            tok("opacity-label", "0.878", "Status bar price label text (224/255)."),
        ]},
    }


def contrast_table(themes, available):
    rows = ["| Theme | On device | text / bg | primary / bg | border / bg |", "|---|---|---|---|---|"]
    for name, tid, label in THEMES:
        t = themes[name]
        def cell(f, need):
            c = contrast(t[f], t["backgroundColor"])
            return ("%.1f:1" % c) + ("" if c >= need else " **fails %.1f**" % need)
        rows.append("| %s | %s | %s | %s | %s |" % (
            label, "yes" if tid in available else "falls back to ACS (assets missing)",
            cell("textColor", 4.5), cell("primaryColor", 3.0), cell("borderColor", 3.0)))
    return "\n".join(rows)


def readme(themes, available, meta, n_assets):
    return f"""# ACS Bitaxe LCD

The UI of the ACS Bitaxe 4.3" touch LCD: an 800x480 RGB panel driven by an ESP32-S3 with LVGL 8.4. Every picture in this system was rendered by the real firmware UI code in the desktop simulator, so what you see here is what the panel draws, pixel for pixel. Colours are the panel's RGB565 colours.

**Read the hard rules before you design anything.** This is a small, slow, software-rendered screen. Designs that ignore its limits cannot be built, or they run badly.

## Hard rules

1. The canvas is **800x480 at 1x** (`canvas-width`, `canvas-height`). Whole pixels only, no @2x assets.
2. Use only the **six font styles** in Typography. A new size is a new font file in flash, and the app slot is about 81% full.
3. Use only the **five colour tokens**. Every design must work in every theme: switch themes on this page to check.
4. **No** shadows, blur, gradients with more than 2 stops, opacity on whole groups, image zoom or rotation, or animation of large areas.
5. Icons are **single-ink PNG silhouettes** at `icon-status` (40) or `icon-nav` (56). The firmware tints them with `primaryColor`.
6. At most **one full-screen image** per screen. An 800x480 PNG decodes to 1.5 MB of PSRAM.
7. Text is **ASCII 32-126** only. The degree sign exists only in `fontMedium16` and `fontExtraBold56`.
8. Touch areas are at least `touch-min` (64x64).

The full rules, with the reason and source line for each, are in the **DESIGN.md** section.

## Wireframing for this screen

- Start from a real screen: the **Screens** asset group holds every screen in every available theme (`Screens/<theme>/<screen>.png`), plus the `tokens` and `type` pages and two overlay states. Draw on top of it.
- Keep to the layout grid: status bar at the top (`statusbar-height`), nav on the left (`nav-width`), content in the main area (`main-x`, `main-y`, `main-width`, `main-height`).
- Name every colour by token and every text style by font style. Label each element with its LVGL type: label, image, container, bar, chart or button.
- A box of content is a `quad` (`quad-width` x `quad-height`) or a chart box. Reuse the components before you invent one.
- Update text no faster than every 500 ms, and keep changed areas small.
- Hand the wireframe to Claude Code with the screen name. It builds it in `main/`, renders it with `make -C sim shot`, and compares.

## Colour

Five tokens per theme, from `uiTheme_t` in `main/UIThemes.cpp`. Two themes (ACS Default, Blockstream Blue) use one colour for primary, text and border, so never rely on primary and text being different.

The panel shows RGB565 colour: close colours merge and gradients band. Contrast below is measured on the panel colours.

{contrast_table(themes, available)}

Status colours (warning, error, success) are not tokens yet. Add one to `uiTheme_t` and to all eight presets before you use it.

## Typography

One family, Inter, pre-rendered into bitmap fonts with `lv_font_conv`. The device cannot draw any size or weight that is not listed. Line heights are the font's own; LVGL does not use CSS line height. Text may sit 1-2 px away from where a browser puts it: the screenshots are the truth.

## Iconography

Icons are PNG silhouettes with alpha. The firmware recolours them with `primaryColor` at full strength, so the ink in the file is ignored. Nav icons are 56x56, status icons 40x40. Name the file by its real size (`name40x40.png`).

## Components

The cards show real renders of the firmware's shared UI functions for the current theme. They are static pictures, not code: the components are LVGL C++, built in `main/`.

## Source

Built from `{meta['repo']}` at `{meta['ref']}` by `sim/scripts/design_system.py`: colour values parsed from `main/UIThemes.cpp`, {n_assets} images rendered by the simulator or copied from `data/`.

**Not synced:** Inter font files (the device fonts are C bitmaps; Inter is named as a hosted family). Themes Blockstream Jade, Blockstream Blue and Solo Satoshi have no screenshots, because their image assets are missing from `data/` and the device falls back to ACS Default. Their colour tokens are the values in the code.

To refresh: run `make -C sim design-system` in the repository and ask Claude Code to re-sync this system.
"""


COMPONENTS = [
    # name, group, screen, crop (x, y, w, h), summary, body
    ("StatusBar", "Layout", "home", (0, 0, 800, 64),
     "The top bar: BTC price, power, hashrate, temperature, brightness and Wi-Fi, refreshed every 500 ms.",
     "Built by `statusBar()` in `main/UISharedAssets.cpp:184`. 800x49 at y 8. Each item is a 40 px icon (`icon-status`), a 4 px gap (`space-4`) and a `fontMedium16` label, 112 px wide (temperature and brightness 80), clipped. Wi-Fi sits at the right edge with a 48 px larger touch area.\n\nThe consumer supplies nothing: it reads miner data from BAP registers. Do not add items; the bar is full."),
    ("LeftNav", "Layout", "home", (0, 80, 100, 384),
     "The left navigation column of 56 px icons.",
     "Built by `lvglTabIcons()` in `main/UISharedAssets.cpp:89`. 88x360 at x 0, y 90. Five 56 px icons (`icon-nav`) with a 20 px gap (`space-nav`): Home or Bitcoin, Mining, Activity, Slots, Settings. Each touch area grows by 10 px per side (76x76, no overlap). Tinted `primaryColor`.\n\nThe first slot shows Bitcoin on the Home screen and Home on every other screen."),
    ("MainArea", "Layout", "home", (90, 80, 664, 380),
     "The content region every screen draws into: 644x360 with padding 20 and radius 10.",
     "Built by `mainContainer()` in `main/UISharedAssets.cpp:400`. x 100-744, y 90-450 (`main-x`, `main-y`, `main-width`, `main-height`), padding `space-20`, radius `radius-main`, border `border-main`. Inner area 604x320. Settings resizes it to 644x392.\n\nKnown issue: the Home clock box is 672 px wide, wider than the main area."),
    ("QuadGrid", "Content", "activity", (90, 80, 664, 380),
     "Four equal boxes, each a title and a large value.",
     "Built by `quadContainer()` and `quadContainerContent()` in `main/UIScreens.cpp:150` and `:191`. Each box is 295x165 (`quad-width`, `quad-height`) with a 1 px `borderColor` outline (`border-content`). Title: `fontMedium24` at top +16. Value: `fontExtraBold32` at bottom -16. Both `textColor`, centred, clipped.\n\nThe consumer supplies a title and a value string per box. `fontExtraBold32` has no degree sign: write `58C`."),
    ("GraphCard", "Content", "mining", (90, 80, 664, 380),
     "A titled line chart of the last 50 samples.",
     "Built by `graphContainer()` and `graphContainerContent()` in `main/UIScreens.cpp:2610` and `:2631`. Box 632x352 with a 1 px outline. Chart 600x248, 50 points, 4 px `primaryColor` line, 4 px bottom border (`border-chart`). Title and current value `fontMedium24`; two footer labels `fontMedium16`. Charts update every 2 s, so the chart covers about 100 s.\n\nKnown issue: the axis labels use LVGL's default font (Montserrat 16), not an Inter style."),
    ("SlotReels", "Content", "slots", (90, 80, 664, 380),
     "The Lucky Block slot machine: three reels, a SPIN button and a result line.",
     "Built by `slotScreen()` in `main/slotScreen.cpp`. Three 152x180 reels (radius 16, 1 px `borderColor`, fill `backgroundColor` at `backgroundOpacity`) and a 112x180 SPIN button in `primaryColor`. Symbols are text: `7`, `#` and `B` in `fontExtraBold144`, `BAR` in `fontExtraBold56`; two 12x16 bars turn the `B` into a Bitcoin sign. A spin steps the labels every 70 ms and stops the reels left to right; a win flashes the winning reels' border at 4 px. Players win points only, never sats.\n\nSee DESIGN.md section 12. The reel motion is the one approved exception to the no-animation rule: test it on a device."),
    ("OverheatOverlay", "Overlays", "overheat", (0, 0, 800, 480),
     "The warning shown over every screen when the ASIC overheats.",
     "Built by `showOverheatOverlay()` in `main/UIScreens.cpp:1938`. A full-screen panel with a `borderColor` outline: a centred `textColor` message and a SAVE AND REBOOT button at the bottom right. Shown by the fixture `sim/fixtures/overheat.json`."),
    ("BlockFoundOverlay", "Overlays", "block-found", (0, 0, 800, 480),
     "The celebration shown when the miner finds a block.",
     "Built by `showBlockFoundOverlay()` in `main/UIScreens.cpp:2488`. A full-screen panel with a `borderColor` outline: the block height and difficulty, a 128 px QR code linking to mempool, and a Dismiss button in `primaryColor`. Shown by the fixture `sim/fixtures/block-found.json`."),
]


def preview(group, screen, crop, blobs, available, summary):
    x, y, w, h = crop
    shots = {tid: "/_blob/" + blobs["Screens/%s/%s.png" % (tid, screen)] for tid in available}
    height = h + 40
    return f"""<!-- @dsCard group="{group}" height={height} width={max(w, 400)} subtitle="Real LVGL render, {w}x{h} crop" -->
<div id="root" style="font:13px Inter,system-ui,sans-serif;color:#888">
  <div style="width:{w}px;height:{h}px;overflow:hidden;position:relative">
    <img id="shot" alt="{summary}" style="position:absolute;left:{-x}px;top:{-y}px;width:800px;height:480px;image-rendering:pixelated">
  </div>
  <div id="note" style="margin-top:8px"></div>
</div>
<script>
const SHOTS = {json.dumps(shots)};
function render() {{
  const theme = document.documentElement.dataset.theme;
  const shown = SHOTS[theme] ? theme : "acs";
  document.getElementById("shot").src = SHOTS[shown];
  document.getElementById("note").textContent = shown === theme
    ? "Rendered by the firmware in the simulator, theme " + theme + "."
    : "Theme " + theme + " has no assets on the device, which falls back to ACS Default (shown).";
}}
new MutationObserver(render).observe(document.documentElement, {{attributes: true, attributeFilter: ["data-theme"]}});
render();
</script>
"""


COVER = """<!-- @dsCard height=288 -->
<div style="position:relative;width:960px;height:288px;background:var(--backgroundColor);overflow:hidden;font-family:var(--font-inter)">
<svg width="960" height="288" viewBox="0 0 960 288" style="position:absolute;left:0;top:0">
<!--
blocks: primaryColor slab 224x224, secondaryColor 160x96, borderColor 96x96, textColor 96x64; corners radius-md (16)
arrangement: one tall slab with satellites, the slab bleeding off the top edge, right of x 480
pattern: dot grid at space-16 pitch, because the system is a precise 800x480 pixel grid and the firmware background is a dot field
scales: space-16 pitch, space-24 margins, radius-md corners, dots 2px
-->
<style>
.p{fill:var(--primaryColor)}.s{fill:var(--secondaryColor)}.b{fill:var(--borderColor)}.t{fill:var(--textColor)}
.dot{fill:var(--primaryColor);opacity:.5}
.r{rx:var(--radius-md)}
</style>
<g id="dots"></g>
<rect class="p r" x="600" y="-24" width="224" height="224"/>
<rect class="s r" x="840" y="40" width="160" height="96"/>
<rect class="b r" x="504" y="168" width="96" height="96"/>
<rect class="t r" x="840" y="152" width="96" height="64"/>
</svg>
<div style="position:absolute;left:40px;bottom:36px;width:440px">
<div style="font-size:72px;line-height:.95;font-weight:800;color:var(--textColor)">ACS Bitaxe<br>LCD</div>
<div style="margin-top:12px;font-size:14px;color:var(--textColor);opacity:.7">800x480 pixels, drawn by LVGL on an ESP32-S3.</div>
</div>
</div>
<script>
const g = document.getElementById("dots"), ns = "http://www.w3.org/2000/svg";
for (let y = 24; y <= 264; y += 16) for (let x = 504; x <= 936; x += 16) {
  if ((x * 7 + y * 3) % 5) continue;
  const c = document.createElementNS(ns, "rect");
  c.setAttribute("class", "dot"); c.setAttribute("x", x); c.setAttribute("y", y);
  c.setAttribute("width", 2); c.setAttribute("height", 2); g.appendChild(c);
}
</script>
"""

GROUP_READMES = {
    "Screens": "# Screens\n\nEvery screen rendered by the firmware in the desktop simulator, per theme: `Screens/<theme>/<screen>.png`. Pages: `tokens` and `type` (the gallery), `home`, `mining`, `activity`, `bitcoin`, `settings`, `slots`, and the `overheat` and `block-found` overlays. 800x480, exact panel pixels. Use them as the base for wireframes.\n",
    "Icons": "# Icons\n\nThe firmware's icon PNGs from `data/`. Single-ink silhouettes with alpha: the firmware tints them with `primaryColor` at full strength, so the ink in the file is ignored. 56x56 for the nav, 40x40 for the status bar. `temp40x40.png` is really 16x36.\n",
    "Logos": "# Logos\n\nFull-colour brand marks from `data/`, shown as they are (not tinted). Used on the splash and setup screens.\n",
    "Backgrounds": "# Backgrounds\n\nFull-screen 800x480 background images from `data/`. Only one per screen: each decodes to 1.5 MB of PSRAM.\n",
}


def normalized(rel, path):
    """File content for change detection, without fields that change on every run."""
    text = open(path).read()
    if rel == "tokens.json":
        d = json.loads(text)
        d.get("meta", {}).pop("ref", None)
        d.get("meta", {}).pop("synced", None)
        text = json.dumps(d, sort_keys=True)
    elif rel == "README.md":
        text = re.sub(r"^Built from .*$", "", text, flags=re.M)
    return hashlib.sha256(text.encode()).hexdigest()


def build_index(assets, blobs, current, repo, sha, now):
    """A new index, or the artifact's current one with only assets and lastChange changed."""
    groups = ["Screens", "Icons", "Logos", "Backgrounds"]
    tiles = {"Screens": "l", "Icons": "xs", "Logos": "m", "Backgrounds": "l"}
    index = current or {
        "v": 3, "layout": "files", "createdOnFiles": {"v": 1, "at": now},
        "title": ARTIFACT["title"], "namespace": "AcsLcd", "libraries": [],
        "sections": {}, "groups": groups, "assetGroups": {}, "blobs": {},
        "docs": {"readme": "project/README.md", "sections": []},
    }
    for g in groups:
        old = index.setdefault("assetGroups", {}).get(g, {})
        entry = {"name": g, "tile": old.get("tile", tiles[g]), "order": [], "files": {}}
        for key, path in assets.items():
            kg, name = key.split("/", 1)
            if kg != g:
                continue
            safe = re.sub(r"[^A-Za-z0-9_./-]", lambda m: "~%02x" % ord(m.group(0)), name)
            entry["order"].append(name)
            entry["files"][safe] = {"name": name, "blob": blobs[key],
                                    "size": os.path.getsize(path), "type": "image/png"}
        index["assetGroups"][g] = entry
        if g not in index.setdefault("groups", []):
            index["groups"].append(g)
    # Generated from the repository: the page is read-only and says so.
    index["editing"] = "code"
    index["lastChange"] = {"by": git("config", "user.name") or "Claude", "at": now,
                           "via": "Claude Code · %s@%s" % (repo, sha),
                           "note": "Synced from the firmware and simulator renders"}
    return index


def phase2(blobs_path, index_path=None, check=False):
    plan = json.load(open(os.path.join(OUT, "assets.json")))
    available, assets = plan["available"], plan["assets"]
    lock = load_lock()
    blobs = {k: v["blob"] for k, v in lock["assets"].items() if k not in plan.get("upload", {})}
    if blobs_path:
        blobs.update(json.load(open(blobs_path)))
    missing = [k for k in assets if k not in blobs]
    if missing:
        sys.exit("design_system.py: no upload id for %d assets, e.g. %s" % (len(missing), missing[0]))

    themes = parse_themes()
    sha, branch = git("rev-parse", "--short", "HEAD"), git("rev-parse", "--abbrev-ref", "HEAD")
    remote = git("remote", "get-url", "origin")
    repo = re.sub(r"^.*github\.com[:/](.*?)(\.git)?$", r"\1", remote) or "local"
    now = dt.datetime.now(dt.timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")
    meta = {"source": "github", "repo": repo, "ref": "%s@%s" % (branch, sha),
            "paths": {"tokens": ["main/UIThemes.cpp", "main/UISharedAssets.cpp", "main/UIScreens.cpp", "sdkconfig"],
                      "assets": ["data/", "sim/out/gallery/"], "docs": ["DESIGN.md"]},
            "generator": "sim/scripts/design_system.py", "synced": now[:10]}

    if os.path.isdir(PROJ):
        shutil.rmtree(PROJ)
    write("tokens.json", json.dumps(tokens_json(themes, available, meta), indent=1, ensure_ascii=False) + "\n")
    write("README.md", readme(themes, available, meta, len(assets)))
    write("DESIGN.md", open(os.path.join(REPO, "DESIGN.md")).read())
    for name, group, screen, crop, summary, body in COMPONENTS:
        write("components/%s/README.md" % name, "%s\n\n%s\n" % (summary, body))
        write("components/%s/preview.html" % name, preview(group, screen, crop, blobs, available, summary))
    write("components/Cover/preview.html", COVER)
    for g, text in GROUP_READMES.items():
        write("assets/%s/README.md" % g, text)

    current = json.load(open(index_path)) if index_path else None
    index = build_index(assets, blobs, current, repo, sha, now)
    write("design-system.json", json.dumps(index, indent=1, ensure_ascii=False) + "\n")

    files = {}
    for root, _, names in os.walk(PROJ):
        for n in names:
            path = os.path.join(root, n)
            rel = os.path.relpath(path, PROJ)
            if rel != "design-system.json":
                files[rel] = normalized(rel, path)
    changed = sorted(r for r in files if lock["files"].get(r) != files[r])
    gone = sorted(r for r in lock["files"] if r not in files)
    nxt = {"artifact": ARTIFACT,
           "assets": {k: {"sha256": sha_file(p), "blob": blobs[k]} for k, p in assets.items()},
           "files": files}
    json.dump(nxt, open(LOCK_NEXT, "w"), indent=1, sort_keys=True)
    if not check:
        print("[design-system] wrote %s" % PROJ)
        print("[design-system] publish %d changed files, then project/design-system.json last:" % len(changed))
        for r in changed:
            print("  publish project/%s" % r)
        for r in gone:
            print("  remove  project/%s" % r)
        print("[design-system] after publishing: make design-system-accept")
    return changed, gone


def accept():
    if not os.path.isfile(LOCK_NEXT):
        sys.exit("design_system.py: no %s; run phase 2 first" % LOCK_NEXT)
    shutil.copyfile(LOCK_NEXT, LOCK)
    print("[design-system] lock updated: %s (commit it)" % LOCK)


def check():
    upload, removed = phase1()
    if upload or removed:
        print("[design-system] OUT OF DATE: images changed. Re-sync the design system.")
        return 1
    changed, gone = phase2(None, check=True)
    if changed or gone:
        print("[design-system] OUT OF DATE: %d generated files differ:" % (len(changed) + len(gone)))
        for r in changed + gone:
            print("  %s" % r)
        print("Re-sync the design system.")
        return 1
    print("[design-system] in sync with %s" % ARTIFACT["url"])
    return 0


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--blobs", help="JSON map of uploaded asset keys to upload ids (phase 2); {} if none")
    ap.add_argument("--index", help="the artifact's current project/design-system.json (phase 2)")
    ap.add_argument("--accept", action="store_true", help="promote lock.next.json after publishing")
    ap.add_argument("--check", action="store_true", help="exit 1 if the artifact is out of date")
    a = ap.parse_args()
    if a.check:
        sys.exit(check())
    elif a.accept:
        accept()
    elif a.blobs:
        phase2(a.blobs, a.index)
    else:
        phase1()
