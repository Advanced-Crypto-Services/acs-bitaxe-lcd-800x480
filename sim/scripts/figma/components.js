// trees: home mining activity overheat block-found
// Shared components, built from the LVGL dumps. Skips any that exist.
const page = await figma.getNodeByIdAsync(LOCK.pages.components);
if (page?.type !== "PAGE") return { pageNotFound: true };
await figma.setCurrentPageAsync(page);
page.backgrounds = [{ type: "SOLID", color: rgb("#0E1411") }];
const have = new Map(page.findAllWithCriteria({ types: ["COMPONENT", "COMPONENT_SET"] }).map(c => [c.name, c]));
const made = {};
const Y = 900;
const main = t => t.main;

// Button: 128x48, radius 13 (UIScreens.cpp; not a token yet). Tinted fill opacity varies per use.
if (!have.has("Button")) {
  const styles = [["Style=Filled", 255, "backgroundColor"], ["Style=Tinted", 51, "primaryColor"]];
  const comps = [];
  for (const [vn, opa, fg] of styles) {
    const c = figma.createComponent();
    page.appendChild(c);
    c.name = vn;
    c.layoutMode = "HORIZONTAL"; c.primaryAxisAlignItems = "CENTER"; c.counterAxisAlignItems = "CENTER";
    c.resize(128, 48); c.primaryAxisSizingMode = "FIXED"; c.counterAxisSizingMode = "FIXED";
    c.fills = [paint("primaryColor", opa)];
    c.cornerRadius = 13;
    const t = figma.createText();
    c.appendChild(t);
    await t.setTextStyleIdAsync(LOCK.styles.fontMedium16);
    t.characters = "Button"; t.name = "Label"; t.textAlignHorizontal = "CENTER";
    t.fills = [paint(fg)];
    textProp(c, t, "Label");
    comps.push(c);
  }
  const set = figma.combineAsVariants(comps, page);
  set.name = "Button";
  comps[0].x = 0; comps[0].y = 0; comps[1].x = 160; comps[1].y = 0;
  set.resize(288, 48); set.x = 0; set.y = Y + 520;
  set.description = "lv_btn as the firmware styles it: radius 13, label fontMedium16. Filled: primaryColor, label backgroundColor (Rescan, Confirm, Dismiss). Tinted: primaryColor at 20-60% with a primaryColor label (overheat Save, settings SAVE). Override the fill opacity per use. The LVGL default theme also draws a small shadow; DESIGN.md does not allow shadows in new work.";
  made.Button = set.id;
  C["Button/Filled"] = comps[0]; C["Button/Tinted"] = comps[1];
} else {
  const set = have.get("Button");
  C["Button/Filled"] = set.children.find(c => c.name === "Style=Filled");
  C["Button/Tinted"] = set.children.find(c => c.name === "Style=Tinted");
}

// StatusBar: UISharedAssets.cpp statusBar().
if (!have.has("StatusBar")) {
  const sb = TREE.home.statusBar;
  const c = component("StatusBar", 800, 49, page, 0, Y, "statusBar() in UISharedAssets.cpp. 800x49 at y 8. 40 px icons tinted primaryColor; labels fontMedium16, 112 px wide (temperature and brightness 80). The BTC price label is at 88% opacity. In overheat the temperature icon and label turn #FF0000 (not a token yet).");
  const props = ["BTC price", "Power", "Hashrate", "Temperature", "Brightness"];
  let li = 0;
  for (const ch of sb.children) {
    const node = await build(ch, c, 0, 8);
    if (ch.type === "label" && node && li < props.length) { node.name = props[li]; textProp(c, node, props[li]); li++; }
  }
  made.StatusBar = c.id;
}

// LeftNav: lvglTabIcons() in UISharedAssets.cpp. Home shows Bitcoin first; other screens show Home.
if (!have.has("LeftNav")) {
  const comps = [];
  for (const [vn, t] of [["First icon=Bitcoin", TREE.home], ["First icon=Home", TREE.mining]]) {
    const c = component(vn, 88, 360, page, 0, 0);
    for (const ch of t.nav.children) await build(ch, c, 0, 90);
    comps.push(c);
  }
  const set = figma.combineAsVariants(comps, page);
  set.name = "LeftNav";
  comps[0].x = 0; comps[0].y = 0; comps[1].x = 128; comps[1].y = 0;
  set.resize(216, 360); set.x = 0; set.y = Y + 100;
  set.description = "lvglTabIcons() in UISharedAssets.cpp. 88x360 at x 0, y 90; five 56 px icons at x 16 with a 20 px gap; each touch area is 10 px larger per side (76x76). The first slot is Bitcoin on Home and Home on every other screen.";
  made.LeftNav = set.id;
}

// QuadBox: quadContainerContent() in UIScreens.cpp.
if (!have.has("QuadBox")) {
  const b = main(TREE.activity).children[0];
  const c = component("QuadBox", b.w, b.h, page, 280, Y + 100, "quadContainerContent() in UIScreens.cpp. 295x165, 1 px primaryColor border, radius 10. Title fontMedium24 centred 37 px from the top; value fontExtraBold32 centred 90 px from the top.");
  box(c, b);
  const [t, v] = b.children;
  textProp(c, await text(t, c, b.x, b.y, "Title", { x: b.x, w: b.w, align: "CENTER" }), "Title");
  textProp(c, await text(v, c, b.x, b.y, "Value", { x: b.x, w: b.w, align: "CENTER" }), "Value");
  made.QuadBox = c.id;
}

// GraphCard: graphContainer() / graphContainerContent() in UIScreens.cpp.
if (!have.has("GraphCard")) {
  const g = main(TREE.mining).children[0];
  const c = component("GraphCard", g.w, g.h, page, 620, Y + 100, "graphContainerContent() in UIScreens.cpp. 632x352, 1 px primaryColor border, radius 10. Line chart 600x248, 50 points, 4 px line, bottom axis 4 px. The chart is wider than the box and the box clips it, as on the device. Axis labels use Montserrat 16 in a non-token grey (DESIGN.md known issue).");
  box(c, g);
  const props = ["Title", "Value", "Footer left", "Footer right"];
  let li = 0;
  for (const ch of g.children) {
    const node = await build(ch, c, g.x, g.y);
    if (ch.type === "label" && node && li < props.length) { node.name = props[li]; textProp(c, node, props[li]); li++; }
  }
  made.GraphCard = c.id;
}

// Overlays: full-screen panels over a 50% backgroundColor scrim (UIScreens.cpp).
for (const [name, key, x, d] of [
  ["Overlay/Overheat", "overheat", 0, "showOverheatOverlay() in UIScreens.cpp. Full-screen panel over a 50% backgroundColor scrim; 2 px primaryColor border, radius 16."],
  ["Overlay/Block found", "block-found", 900, "showBlockFoundOverlay() in UIScreens.cpp. Full-screen panel over a 50% backgroundColor scrim. The QR code is made at runtime."],
]) {
  if (have.has(name)) continue;
  const scrim = TREE[key].overlays[0];
  const c = component(name, 800, 480, page, x, Y + 700, d);
  box(c, scrim);
  for (const ch of scrim.children) await build(ch, c, 0, 0, "panel");
  made[name] = c.id;
}

// TextField: settings Wi-Fi fields (lv_textarea). The placeholder grey is the LVGL default.
if (!have.has("TextField")) {
  const c = component("TextField", 276, 48, page, 320, Y + 520, "lv_textarea in the settings Wi-Fi tab (UIScreens.cpp). backgroundColor at 80%, 2 px primaryColor border, radius 16, fontMedium16 with 13 px padding. The placeholder grey #BDBEBD is the LVGL default, not a token.");
  box(c, { w: 276, h: 48, bg: "backgroundColor", bgOpa: 204, border: "primaryColor", borderW: 2, borderOpa: 255, borderSide: 15, radius: 16 });
  const t = await text({ type: "label", text: "SSID", font: "fontMedium16", color: "#BDBEBD", align: 1, x: 13, w: 250, y: 12, h: 24 }, c, 0, 0, "Placeholder");
  textProp(c, t, "Placeholder");
  made.TextField = c.id;
}

// SettingsTabBar: the tab view's button matrix. The indicator size is measured
// from the simulator render, because LVGL draws it inside the button matrix.
if (!have.has("SettingsTabBar")) {
  const TABS = ["WIFI", "SCREEN", "PRESET", "THEME", "TIME", "SAVE"], cell = 640 / 6, comps = [];
  for (let a = 0; a < TABS.length; a++) {
    const c = component("Active=" + TABS[a], 640, 72, page, 0, 0);
    for (let i = 0; i < TABS.length; i++)
      await text({ type: "label", text: TABS[i], font: "fontMedium16", color: "primaryColor", align: 2, x: Math.round(i * cell), w: Math.round(cell), y: 24, h: 24 }, c, 0, 0, "Tab " + TABS[i]);
    const ind = figma.createRectangle();
    c.appendChild(ind);
    ind.name = "indicator"; ind.resize(92, 4); ind.cornerRadius = 2;
    ind.x = Math.round(a * cell + (cell - 92) / 2); ind.y = 68;
    ind.fills = [paint("primaryColor")];
    comps.push(c);
  }
  const set = figma.combineAsVariants(comps, page);
  set.name = "SettingsTabBar";
  comps.forEach((c, i) => { c.x = 0; c.y = i * 88; });
  set.resize(640, 88 * TABS.length - 16); set.x = 640; set.y = Y + 520;
  set.description = "Settings tab bar: the lv_tabview button matrix (UIScreens.cpp), 640x72 at the bottom of the 644x392 main area. Six equal tabs, labels fontMedium16 in primaryColor; the active tab has a primaryColor bar under its label.";
  made.SettingsTabBar = set.id;
}

return { made, raw: [...raw] };
