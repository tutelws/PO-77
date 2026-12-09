/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's site: the theme switch (the whole site dressed as CYBER, CONSTELLATION or LAMPLIGHT, the screens' pictures
 * with it, kept in this browser), and the FM-1 drawn beside each screen with the controls it uses marked
 * (fm1panel.js: fm-base's drawing of the panel, MPL-2.0).
 *
 *   <img data-shot="home">                       img/<theme>/home.png
 *   <div class="fm1" data-shot="home" data-marks="1 hold EDIT|2 hold w3|3 turn K4">
 *       the panel, its screen showing the shot; each mark: an order (or "-"), a word (HOLD, TAP, TURN, PLAY...), the
 *       controls: a button's label (EDIT, OCT-, SEL ...), a knob (MASTER, SELECT, PRESETS, ALGORITHM, K1..K4), a key
 *       (w0..w15 white, b0..b10 black, W* every white one, B* every black one); several joined by ","
 */
import { fm1Panel, PANEL_WHITE_K, PANEL_BLACK_K } from "./fm1panel.js";

const THEMES = ["cyber", "constellation", "lamplight"];
const base = document.documentElement.dataset.base || "";
let theme = "cyber";
try { theme = localStorage.getItem("po77-theme") || theme; } catch (e) { /* (no storage: the default) */ }
if (!THEMES.includes(theme)) theme = "cyber";

const shot = (name) => `${base}img/${theme}/${name}.png`;
const panels = [];

function setTheme(t) {
  theme = t;
  document.documentElement.dataset.theme = t;
  try { localStorage.setItem("po77-theme", t); } catch (e) { /* (kept for this visit only) */ }
  document.querySelectorAll("img[data-shot]").forEach((im) => { im.src = shot(im.dataset.shot); });
  panels.forEach((p) => p.screen && p.screen.setAttribute("href", shot(p.shot)));
  document.querySelectorAll(".themepick button").forEach((b) => b.setAttribute("aria-pressed", b.dataset.th === t));
}

function themePicker() {
  document.querySelectorAll(".themepick").forEach((box) => {
    box.innerHTML = THEMES.map((t) => `<button type="button" class="plain" data-th="${t}" aria-pressed="false">` +
      `<i aria-hidden="true"></i>${t.toUpperCase()}</button>`).join("");
    box.addEventListener("click", (e) => {
      const b = e.target.closest("button[data-th]");
      if (b) setTheme(b.dataset.th);
    });
  });
}

/* the panel and its marks */
function target(P, id) {
  const knob = { K1: "KNOB1", K2: "KNOB2", K3: "KNOB3", K4: "KNOB4" }[id] || id;
  if (P.knobs[knob]) return [{ kind: "knob", k: P.knobs[knob] }];
  if (P.buttonsByLabel[id]) return [{ kind: "btn", b: P.buttonsByLabel[id] }];
  if (id === "W*") return PANEL_WHITE_K.map((k) => ({ kind: "key", k: P.keys[k], white: true, all: true }));
  if (id === "B*") return PANEL_BLACK_K.map((k) => ({ kind: "key", k: P.keys[k], white: false, all: true }));
  const m = /^([wb])(\d+)$/.exec(id);
  if (m) {
    const w = m[1] === "w", list = w ? PANEL_WHITE_K : PANEL_BLACK_K;
    return [{ kind: "key", k: P.keys[list[+m[2]]], white: w }];
  }
  return [];
}

function badge(P, svg, x, y, text, placed, dy) {
  const w = Math.max(44, text.length * 12 + 18);
  for (let n = 0; n < 6 && placed.some((r) => Math.abs(r.x - x) < (r.w + w) / 2 + 4 && Math.abs(r.y - y) < 30); n++)
    y += dy;                           /* (not over another: moved away from its control) */
  placed.push({ x, y, w });
  const g = P.el("g", { class: "mark" }, svg);
  const t = P.el("text", { x, y: y + 6, "text-anchor": "middle", class: "marktext" }, g);
  t.textContent = text;
  const r = P.el("rect", { x: x - w / 2, y: y - 14, width: w, height: 28, rx: 6, class: "markbox" }, g);
  g.insertBefore(r, t);
}

function drawPanel(div) {
  const NS = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(NS, "svg");
  svg.setAttribute("viewBox", "0 0 1000 640");
  svg.setAttribute("role", "img");
  div.appendChild(svg);
  const P = fm1Panel(svg);
  const rec = { shot: div.dataset.shot, screen: null };
  if (rec.shot) {
    rec.screen = P.el("image", { x: 302, y: 46, width: 232, height: 232, href: shot(rec.shot), class: "lcd",
                                 preserveAspectRatio: "none" });
  }
  let lb = 0, lk = 0, db = 0, dk = 0;
  const marks = (div.dataset.marks || "").split("|").map((s) => s.trim()).filter(Boolean);
  const said = [], placed = [];
  marks.forEach((m) => {
    const [n, how, ids] = m.split(/\s+/);
    const tg = ids.split(",").flatMap((id) => target(P, id));
    if (!tg.length) return;
    const label = (n === "-" ? "" : n + " ") + how.replace(/_/g, " ").toUpperCase();
    tg.forEach((t) => {
      if (t.kind === "btn") lb |= 1 << t.b.bit;
      if (t.kind === "key") {
        const i = P.keys.indexOf(t.k);
        if (t.all) dk |= 1 << i; else lk |= 1 << i;
      }
      if (t.kind === "knob") t.k.ring.setAttribute("opacity", 1);
    });
    const f = tg[0];
    if (f.kind === "knob") {           /* (the top row: over its name; the lower one: under it) */
      const top = f.k.y < 150;
      badge(P, svg, f.k.x, top ? f.k.y - f.k.r - 42 : f.k.y + f.k.r + 18, label, placed, top ? 30 : 30);
    }
    else if (f.kind === "btn") {
      const bb = f.b.g.getBBox(), up = bb.y < 200;
      badge(P, svg, bb.x + bb.width / 2, up ? bb.y - 18 : bb.y + bb.height + 18, label, placed, up ? -30 : 30);
    } else {
      const boxes = tg.map((t) => t.k.g.getBBox());
      const x0 = Math.min(...boxes.map((b) => b.x)), x1 = Math.max(...boxes.map((b) => b.x + b.width));
      const yb = f.white ? Math.max(...boxes.map((b) => b.y + b.height)) + 20 : Math.min(...boxes.map((b) => b.y)) - 4;
      badge(P, svg, (x0 + x1) / 2, Math.min(yb, 622), label + (f.all ? (f.white ? " WHITE KEYS" : " BLACK KEYS") : ""),
            placed, f.white ? -30 : 30);
    }
    said.push(label + " " + ids);
  });
  P.lights(lb, lk, db, dk);
  svg.setAttribute("aria-label", "The FM-1" + (said.length ? ": " + said.join(", ") : ""));
  panels.push(rec);
}

themePicker();
setTheme(theme);
document.querySelectorAll(".fm1").forEach(drawPanel);
