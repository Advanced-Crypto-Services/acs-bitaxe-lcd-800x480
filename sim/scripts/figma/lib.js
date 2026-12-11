// Builds Figma layers from the simulator's LVGL tree dump (sim --dump).
// figma_payload.py prepends `const LOCK = {...}` and `const TREE = {...}` and
// appends a task script. Runs inside Figma's use_figma (Plugin API).
//
// Rules it applies, so Figma matches the code:
// - colours named by a theme token bind to the Theme variable; others stay raw
//   and are listed in `raw` so the report can flag them (status colours).
// - fonts named by a font token use its text style.
// - radius and border widths bind to Layout variables when a token matches.

const V = {};
for (const [k, id] of Object.entries(LOCK.vars)) V[k] = await figma.variables.getVariableByIdAsync(id);
const C = {};
for (const [k, id] of Object.entries(LOCK.components || {})) C[k] = await figma.getNodeByIdAsync(id);
await figma.loadFontAsync({ family: "Inter", style: "Medium" });
await figma.loadFontAsync({ family: "Inter", style: "Extra Bold" });
let MONT = { family: "Montserrat", style: "Regular" };
try { await figma.loadFontAsync(MONT); } catch (e) { MONT = { family: "Inter", style: "Medium" }; }
const raw = new Set();

const rgb = h => ({ r: parseInt(h.slice(1, 3), 16) / 255, g: parseInt(h.slice(3, 5), 16) / 255, b: parseInt(h.slice(5, 7), 16) / 255 });
function paint(tok, opa) {
  const opacity = opa == null ? 1 : Math.round(opa / 255 * 100) / 100;
  if (tok[0] === "#") { raw.add(tok); return { type: "SOLID", color: rgb(tok), opacity }; }
  // setBoundVariableForPaint drops the opacity and keeps the placeholder colour,
  // so start from the variable's value and set the opacity afterwards.
  const v = V[tok], base = Object.values(v.valuesByMode)[0];
  const p = figma.variables.setBoundVariableForPaint({ type: "SOLID", color: { r: base.r, g: base.g, b: base.b } }, "color", v);
  return { ...p, opacity };
}
const RADIUS = { 10: "radius/container", 16: "radius/control", 24: "radius/key", 8: "radius/bar" };
const STROKE = { 1: "border/box", 2: "border/main", 4: "border/chart" };
const ICON = {
  "S:/house.png": "Icon/house", "S:/pickaxe.png": "Icon/pickaxe", "S:/activity.png": "Icon/activity",
  "S:/bitcoin.png": "Icon/bitcoin", "S:/settings56by56.png": "Icon/settings", "S:/bitcoin40x40.png": "Icon/bitcoin-40",
  "S:/plugZap40x40.png": "Icon/plug-zap-40", "S:/cpu40x40.png": "Icon/cpu-40", "S:/temp40x40.png": "Icon/temp-40",
  "S:/brightness40x40.png": "Icon/brightness-40", "S:/wifi40x40.png": "Icon/wifi-40", "S:/slots56x56.png": "Icon/slots",
  "S:/UIBackgroundACSDEFAULT.png": "Background/ACS Default", "S:/UIBackgroundBITAXERED.png": "Background/Bitaxe Red",
  "S:/UIBackgroundTBC.png": "Background/TBC", "S:/acsGreenUIPreview.png": "Image/Theme preview ACS",
};

function radius(node, n) {
  if (!n.radius) return;
  node.cornerRadius = Math.min(n.radius, Math.floor(Math.min(n.w, n.h) / 2));
  const v = n.radius === node.cornerRadius && V[RADIUS[n.radius]];
  if (v) for (const k of ["topLeftRadius", "topRightRadius", "bottomLeftRadius", "bottomRightRadius"]) node.setBoundVariable(k, v);
}
function box(node, n) {
  node.fills = n.bg ? [paint(n.bg, n.bgOpa)] : [];
  if (n.border) {
    node.strokes = [paint(n.border, n.borderOpa)];
    node.strokeAlign = "INSIDE";
    const s = n.borderSide, w = n.borderW, v = V[STROKE[w]];
    if (s === 15) { node.strokeWeight = w; if (v) node.setBoundVariable("strokeWeight", v); }
    else {
      // LV_BORDER_SIDE: bottom 1, top 2, left 4, right 8.
      const sides = [["strokeBottomWeight", 1], ["strokeTopWeight", 2], ["strokeLeftWeight", 4], ["strokeRightWeight", 8]];
      for (const [k, bit] of sides) { node[k] = s & bit ? w : 0; if (s & bit && v) node.setBoundVariable(k, v); }
    }
  }
  radius(node, n);
  if (n.opa != null) node.opacity = n.opa / 255;
}
function frame(n, parent, ox, oy, name) {
  const f = figma.createFrame();
  parent.appendChild(f);
  f.name = name || n.type;
  f.x = n.x - ox; f.y = n.y - oy; f.resize(Math.max(1, n.w), Math.max(1, n.h));
  box(f, n);
  f.clipsContent = true;
  return f;
}

const ALIGN = { 0: "LEFT", 1: "LEFT", 2: "CENTER", 3: "RIGHT" };
async function text(n, parent, ox, oy, name, opts = {}) {
  const t = figma.createText();
  parent.appendChild(t);
  const style = LOCK.styles[n.font];
  if (style) await t.setTextStyleIdAsync(style);
  else { t.fontName = MONT; t.fontSize = 16; t.lineHeight = { unit: "PIXELS", value: 19 }; }
  t.characters = n.text;
  t.name = name || n.text.split("\n")[0].trim().slice(0, 32) || "label";
  t.fills = [paint(n.color, n.textOpa)];
  t.textAlignHorizontal = opts.align || ALIGN[n.align] || "LEFT";
  t.textAutoResize = "WIDTH_AND_HEIGHT";
  const w = opts.w || n.w, x = (opts.x != null ? opts.x : n.x) - ox, nw = t.width;
  if (nw <= w) { t.textAutoResize = "HEIGHT"; t.resize(w, t.height); t.x = x; }
  else t.x = t.textAlignHorizontal === "CENTER" ? x + (w - nw) / 2 : t.textAlignHorizontal === "RIGHT" ? x + w - nw : x;
  t.y = n.y - oy;
  return t;
}

function instance(key, parent, x, y, name) {
  const c = C[key];
  if (!c) return null;
  const i = c.createInstance();
  parent.appendChild(i);
  i.x = x; i.y = y;
  if (name) i.name = name;
  return i;
}

function image(n, parent, ox, oy) {
  const i = instance(ICON[n.src], parent, n.x - ox, n.y - oy);
  if (!i) return null;
  if (n.recolor && n.recolor !== "primaryColor") {
    const tint = i.findOne(c => c.name === "tint");
    if (tint) tint.fills = [paint(n.recolor, n.recolorOpa)];
  }
  if (i.width !== n.w || i.height !== n.h) i.resize(n.w, n.h);
  return i;
}

function chart(n, parent, ox, oy) {
  const f = frame(n, parent, ox, oy, "chart");
  f.clipsContent = false;
  const [pl, pt, pr, pb] = n.pad || [0, 0, 0, 0];
  const bottom = n.borderSide & 1 ? n.borderW : 0;
  const x0 = pl, y0 = pt, w = n.w - pl - pr, h = n.h - pt - pb - bottom;
  const [min, max] = n.range || [0, 100];
  for (const s of n.series || []) {
    const pts = s.y.map((v, i) => v < 0 ? null : [x0 + i * w / (s.y.length - 1), y0 + h - (v - min) / (max - min) * h]).filter(Boolean);
    if (pts.length < 2) continue;
    const vec = figma.createVector();
    f.appendChild(vec);
    vec.name = "series";
    vec.vectorPaths = [{ windingRule: "NONE", data: pts.map((p, i) => (i ? "L " : "M ") + p[0].toFixed(2) + " " + p[1].toFixed(2)).join(" ") }];
    vec.strokes = [paint(s.color)];
    vec.strokeWeight = n.lineW;
    if (V[STROKE[n.lineW]]) vec.setBoundVariable("strokeWeight", V[STROKE[n.lineW]]);
    vec.strokeCap = "ROUND"; vec.strokeJoin = "ROUND";
    vec.fills = [];
  }
  return f;
}
// Y axis labels: LVGL draws them in a draw event, so they are not objects.
async function axis(n, parent, ox, oy) {
  const t = n.ticks;
  if (!t || !n.range || t.major < 2) return [];
  const [pl, pt, pr, pb] = n.pad, h = n.h - pt - pb - (n.borderSide & 1 ? n.borderW : 0);
  const out = [];
  for (let i = 0; i < t.major; i++) {
    const v = Math.round(n.range[1] - i * (n.range[1] - n.range[0]) / (t.major - 1));
    const lab = { type: "label", text: String(v), font: t.font, color: t.color, align: 3, x: n.x - 52, w: 44, y: 0, h: 19 };
    const tx = await text(lab, parent, ox, oy, "axis " + v);
    tx.y = n.y + pt + i * h / (t.major - 1) - tx.height / 2 - oy;
    out.push(tx);
  }
  return out;
}

function slider(n, parent, ox, oy) {
  const f = frame(n, parent, ox, oy, "slider");
  f.clipsContent = false;
  const ind = figma.createRectangle();
  f.appendChild(ind);
  ind.name = "indicator";
  ind.resize(Math.max(1, Math.round(n.w * (n.value - n.min) / (n.max - n.min))), n.h);
  ind.cornerRadius = n.h / 2;
  ind.fills = [paint(n.indicator)];
  const knob = figma.createEllipse();
  f.appendChild(knob);
  knob.name = "knob";
  knob.resize(n.h + 8, n.h + 8);
  knob.x = ind.width - knob.width / 2; knob.y = -4;
  knob.fills = [paint(n.indicator)];
  return f;
}

async function checkbox(n, parent, ox, oy) {
  const f = frame(n, parent, ox, oy, "checkbox");
  f.fills = []; f.clipsContent = false;
  const ind = figma.createRectangle();
  f.appendChild(ind);
  ind.name = "indicator";
  ind.resize(n.h, n.h);
  ind.cornerRadius = 6;
  ind.fills = n.checked ? [paint(n.indicator)] : [];
  ind.strokes = [paint(n.indicator)]; ind.strokeWeight = 2; ind.strokeAlign = "INSIDE";
  await text({ ...n, x: n.x + n.h + 12, w: n.w - n.h - 12, y: n.y + 2, align: 1 }, f, n.x, n.y, n.text);
  return f;
}

// Generic: one LVGL object and its children.
async function build(n, parent, ox, oy, name) {
  if (n.w <= 0 || n.h <= 0) return null;
  switch (n.type) {
    case "label": return n.text ? text(n, parent, ox, oy, name) : null;
    case "img": return image(n, parent, ox, oy);
    case "chart": { const c = chart(n, parent, ox, oy); await axis(n, parent, ox, oy); return c; }
    case "slider": return slider(n, parent, ox, oy);
    case "checkbox": return checkbox(n, parent, ox, oy);
    case "btn": {
      // Buttons become Button instances once that component exists.
      const lab = (n.children || []).find(c => c.type === "label");
      const filled = n.bgOpa === 255 && n.bg === "primaryColor";
      const i = instance(filled ? "Button/Filled" : "Button/Tinted", parent, n.x - ox, n.y - oy, "Button " + (lab ? lab.text.split("\n")[0] : ""));
      if (!i) break;
      i.resize(n.w, n.h);
      if (!filled && n.bg) i.fills = [paint(n.bg, n.bgOpa)];
      if (lab) {
        const key = Object.keys(i.componentProperties).find(k => k.startsWith("Label"));
        if (key) i.setProperties({ [key]: lab.text });
        const t = i.findOne(c => c.type === "TEXT");
        if (t && lab.color !== (filled ? "backgroundColor" : "primaryColor")) t.fills = [paint(lab.color, lab.textOpa)];
      }
      return i;
    }
    case "textarea": {
      const i = instance("TextField", parent, n.x - ox, n.y - oy, "TextField " + (n.placeholder || ""));
      if (!i) break;
      i.resize(n.w, n.h);
      const key = Object.keys(i.componentProperties).find(k => k.startsWith("Placeholder"));
      if (key && n.placeholder) i.setProperties({ [key]: n.placeholder });
      return i;
    }
    case "qrcode": {
      const q = frame({ ...n, bg: "#FFFFFF", bgOpa: 255 }, parent, ox, oy, "QR code (generated at runtime)");
      return q;
    }
  }
  const f = frame(n, parent, ox, oy, name || n.type);
  if (n.type === "dropdown" && n.text) await text({ ...n, x: n.x + 16, w: n.w - 32, y: n.y + (n.h - 24) / 2, align: 1 }, f, n.x, n.y, "selected");
  if (n.type === "textarea" && n.placeholder) await text({ type: "label", text: n.placeholder, font: "fontMedium16", color: "textColor", textOpa: 178, align: 1, x: n.x + 13, w: n.w - 26, y: n.y + 13, h: 24 }, f, n.x, n.y, "placeholder");
  for (const c of n.children || []) await build(c, f, n.x, n.y);
  return f;
}

function textProp(comp, node, prop) {
  const key = comp.addComponentProperty(prop, "TEXT", node.characters);
  node.componentPropertyReferences = { characters: key };
  return key;
}
function component(name, w, h, parent, x, y, description) {
  const c = figma.createComponent();
  parent.appendChild(c);
  c.name = name; c.resize(w, h); c.x = x; c.y = y; c.fills = []; c.clipsContent = true;
  if (description) c.description = description;
  return c;
}

// ---- screen helpers (screens.js, settings.js) ----
const theme = await figma.variables.getVariableCollectionByIdAsync(LOCK.collections.Theme);
const navVariant = name => C.LeftNav && C.LeftNav.children.find(v => v.name === "First icon=" + name);
function setText(inst, prop, value) {
  const key = Object.keys(inst.componentProperties).find(k => k.split("#")[0] === prop);
  if (key && value != null) inst.setProperties({ [key]: value });
}
function screenFrame(page, name, x, y, modeName) {
  const f = figma.createFrame();
  page.appendChild(f);
  f.name = name; f.x = x; f.y = y; f.resize(800, 480); f.clipsContent = true;
  f.fills = [paint("backgroundColor")];
  f.setExplicitVariableModeForCollection(theme, LOCK.modes[modeName || "ACS Default"]);
  return f;
}
// Background, status bar and nav: the same on every screen (initalizeOneScreen).
function chrome(f, t, background) {
  if (background) instance(background, f, 0, 0, "Background");
  const sb = instance("StatusBar", f, 0, 8, "StatusBar");
  const props = ["BTC price", "Power", "Hashrate", "Temperature", "Brightness"];
  const labels = t.statusBar.children.filter(c => c.type === "label");
  labels.forEach((l, i) => {
    setText(sb, props[i], l.text);
    if (l.color !== "primaryColor") {
      const node = sb.findOne(n => n.type === "TEXT" && n.name === props[i]);
      if (node) node.fills = [paint(l.color, l.textOpa)];
    }
  });
  for (const img of t.statusBar.children.filter(c => c.type === "img" && c.recolor && c.recolor !== "primaryColor")) {
    const icon = sb.findOne(n => n.type === "INSTANCE" && n.x === img.x && n.y === img.y - 8);
    const tint = icon && icon.findOne(n => n.name === "tint");
    if (tint) tint.fills = [paint(img.recolor, img.recolorOpa)];
  }
  const first = t.nav.children.some(c => c.src === "S:/bitcoin.png") ? "Bitcoin" : "Home";
  const nav = navVariant(first).createInstance();
  f.appendChild(nav); nav.x = 0; nav.y = 90; nav.name = "LeftNav";
}
