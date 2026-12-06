// trees: settings
// Settings: one frame per tab. The tab view lays its panes side by side, 640 px
// apart; each frame moves one pane into the visible main area.
const page = await figma.getNodeByIdAsync(LOCK.pages.screens);
if (page?.type !== "PAGE") return { pageNotFound: true };
await figma.setCurrentPageAsync(page);
const t = TREE.settings;
const tv = t.main.children.find(c => c.type === "tabview");
const bar = tv.children.find(c => c.type === "btnmatrix");
const panes = tv.children.find(c => c.type === "obj").children;
const existing = new Set(page.children.map(n => n.name));
const made = {};
for (let k = 0; k < panes.length; k++) {
  const tab = bar.buttons[k] || "Tab " + k, name = "Settings / " + tab;
  if (existing.has(name)) continue;
  const f = screenFrame(page, name, k * 900, 1400);
  chrome(f, t, "Background/ACS Default");
  const m = frame(t.main, f, 0, 0, "MainArea");
  const pane = panes[k], shift = pane.x - panes[0].x;
  const pf = frame({ ...pane, x: pane.x - shift }, m, t.main.x, t.main.y, "Tab " + tab);
  for (const c of pane.children || []) await build(c, pf, pane.x, pane.y);
  const tb = C.SettingsTabBar.children.find(v => v.name === "Active=" + tab);
  if (tb) { const i = tb.createInstance(); m.appendChild(i); i.x = bar.x - t.main.x; i.y = bar.y - t.main.y; i.name = "SettingsTabBar"; }
  made[name] = f.id;
}
return { made, raw: [...raw] };
