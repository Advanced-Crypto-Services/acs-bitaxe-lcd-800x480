// trees: home mining activity bitcoin overheat block-found slots slots-jackpot
// The firmware screens, composed from component instances. Skips screens that exist.
const page = await figma.getNodeByIdAsync(LOCK.pages.screens);
if (page?.type !== "PAGE") return { pageNotFound: true };
await figma.setCurrentPageAsync(page);
page.backgrounds = [{ type: "SOLID", color: rgb("#0E1411") }];
const existing = new Map(page.children.map(n => [n.name, n]));
const made = {};

function mainArea(f, t) {
  return frame(t.main, f, 0, 0, "MainArea");
}
async function quads(f, t) {
  const m = mainArea(f, t);
  for (const b of t.main.children) {
    const q = instance("QuadBox", m, b.x - t.main.x, b.y - t.main.y, "QuadBox " + b.children[0].text);
    setText(q, "Title", b.children[0].text);
    setText(q, "Value", b.children[1].text);
  }
}
async function graph(f, t) {
  const m = mainArea(f, t);
  const g = t.main.children[0];
  const card = instance("GraphCard", m, g.x - t.main.x, g.y - t.main.y, "GraphCard");
  const labels = g.children.filter(c => c.type === "label");
  ["Title", "Value", "Footer left", "Footer right"].forEach((p, i) => labels[i] && setText(card, p, labels[i].text));
}
async function clock(f, t) {
  await build(t.main, f, 0, 0, "MainArea");
}

const SCREENS = [
  ["Home", "home", clock], ["Mining", "mining", graph], ["Activity", "activity", quads],
  ["Bitcoin", "bitcoin", quads], ["Home / Overheat", "overheat", clock], ["Home / Block found", "block-found", clock],
  ["Slots", "slots", clock], ["Slots / Jackpot", "slots-jackpot", clock],
];
const OVERLAY = { overheat: "Overlay/Overheat", "block-found": "Overlay/Block found" };
let x = 0;
for (const [name, key, content] of SCREENS) {
  if (existing.has(name)) { x += 900; continue; }
  const t = TREE[key], f = screenFrame(page, name, x, 0);
  chrome(f, t, "Background/ACS Default");
  await content(f, t);
  if (OVERLAY[key]) instance(OVERLAY[key], f, 0, 0, "Overlay");
  made[name] = f.id;
  x += 900;
}

// One screen in every theme. Themes without assets fall back on the device (DESIGN.md known issue).
const BG = { "ACS Default": "Background/ACS Default", "Bitaxe Red": "Background/Bitaxe Red", "Solo Satoshi": "Background/Bitaxe Red", TBC: "Background/TBC", "TBC Alt": "Background/TBC" };
let tx = 0;
for (const mode of Object.keys(LOCK.modes)) {
  const name = "Theme / " + mode;
  if (existing.has(name)) { tx += 900; continue; }
  const f = screenFrame(page, name, tx, 700, mode);
  chrome(f, TREE.activity, BG[mode]);
  await quads(f, TREE.activity);
  made[name] = f.id;
  tx += 900;
}
return { made, raw: [...raw] };
