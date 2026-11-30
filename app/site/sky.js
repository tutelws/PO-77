/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The site's sky: PO-77's eleven instruments as stars in their colours, joined into their groups' figures, playing a
 * beat (no sound) — rings at the hits as on CONSTELLATION's HOME, a lamp's glow as on LAMPLIGHT's, the running step below.
 * <canvas data-sky="hero"> (the front page) or data-sky="strip" (the installer's top). Still when motion is reduced. */
(() => {
  const COL = ["#ff6020", "#ff6020", "#ff6020", "#ffba00", "#ffba00", "#4096ff", "#4096ff", "#4096ff", "#28d778", "#28d778", "#ff5478"];
  const CODE = ["BD", "8B", "7T", "CP", "SD", "CH", "OH", "CY", "LF", "RS", "BS"];
  /* the beat: a string of 16 a voice ("x" a hit, "o" a softer one) */
  const BEAT = ["x...x...x..ox...", "..............x.", "...........o..o.", "....x.......x...", "....x.......x..o",
                "x.x.x.x.x.x.x.x.", ".o.......o......", "x...............", "......x.......x.", "........o.......",
                "x..x..x...x..x.."];
  const BPM = 118;
  /* where the stars stand: [x, y] of the hero's right side / of the strip, the figures the groups make */
  const HERO = [[.60, .30], [.67, .20], [.75, .27], [.82, .42], [.90, .34], [.62, .62], [.70, .72], [.79, .66], [.88, .78], [.94, .58], [.74, .48]];
  const LINKS = [[0, 1], [1, 2], [3, 4], [5, 6], [6, 7], [8, 9], [2, 10], [10, 3], [10, 6], [7, 8]];
  const still = matchMedia("(prefers-reduced-motion: reduce)").matches;

  function start(cv) {
    const strip = cv.dataset.sky === "strip", ctx = cv.getContext("2d");
    let w = 0, h = 0, dpr = 1, pos = [], bg = [], glow = new Array(11).fill(0), rings = [], last = -1, t0 = performance.now();
    function layout() {
      dpr = Math.min(window.devicePixelRatio || 1, 2);
      w = cv.clientWidth; h = cv.clientHeight;
      cv.width = Math.round(w * dpr); cv.height = Math.round(h * dpr);
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      const narrow = w < 700;
      pos = HERO.map(([x, y], i) => strip ? [w * (.06 + .88 * (x - .58) / .38), h * (.18 + .62 * y)] :
        narrow ? [w * (.08 + .86 * (x - .58) / .38), h * (.04 + .3 * y)] : [w * x, h * (y * .86 + .02)]);
      let s = 7; const rnd = () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296;
      bg = Array.from({length: Math.round(w * h / (strip ? 900 : 2600))}, () => [rnd() * w, rnd() * h, rnd() * 6.28, .3 + rnd() * .9]);
    }
    function frame(now) {
      const beat = 60000 / BPM / 4, t = still ? 0 : now - t0, step = Math.floor(t / beat) % 16;
      if (!still && step !== last) {             /* a new step: its hits */
        last = step;
        BEAT.forEach((p, i) => {
          if (p[step] === ".") return;
          const v = p[step] === "x" ? 1 : .55;
          glow[i] = Math.max(glow[i], v);
          if (i !== 5 || step % 4 === 0) rings.push({i, v, at: now});
        });
      }
      ctx.clearRect(0, 0, w, h);
      const k = still ? .4 : glow[0];
      if (k > .02) {                              /* the kick lights the room (LAMPLIGHT) */
        const g = ctx.createRadialGradient(pos[0][0], pos[0][1], 0, pos[0][0], pos[0][1], Math.max(w, h) * .6);
        g.addColorStop(0, `rgba(255,170,110,${.10 * k})`); g.addColorStop(1, "rgba(255,170,110,0)");
        ctx.fillStyle = g; ctx.fillRect(0, 0, w, h);
      }
      for (const [x, y, ph, b] of bg) {           /* the sky behind, twinkling */
        const a = b * (.35 + .3 * Math.sin(ph + t * .0012)) * (1 - .45 * k);
        ctx.fillStyle = `rgba(190,190,210,${a})`; ctx.fillRect(x, y, 1.2, 1.2);
      }
      for (const [a, b] of LINKS) {               /* the figures */
        const g = Math.max(glow[a], glow[b]);
        ctx.strokeStyle = COL[a] + hex(.16 + .5 * g); ctx.lineWidth = 1;
        ctx.beginPath(); ctx.moveTo(...pos[a]); ctx.lineTo(...pos[b]); ctx.stroke();
      }
      rings = rings.filter((r) => now - r.at < 1400);
      for (const r of rings) {                    /* the rings at the hits (CONSTELLATION) */
        const p = (now - r.at) / 1400, [x, y] = pos[r.i], R = (strip ? 10 : 14) + p * (strip ? 70 : 150) * (r.i < 3 ? 1.3 : .8);
        ctx.strokeStyle = COL[r.i] + hex((1 - p) * .7 * r.v); ctx.lineWidth = r.i === 0 ? 2 : 1;
        ctx.beginPath(); ctx.ellipse(x, y, R, R * (r.i === 0 ? .62 : 1), 0, 0, 6.2832); ctx.stroke();
      }
      pos.forEach(([x, y], i) => {               /* the stars */
        const g = still ? .25 : glow[i], r = (strip ? 2.2 : 3) + g * (strip ? 3 : 5);
        if (g > .05) {
          const halo = ctx.createRadialGradient(x, y, 0, x, y, r * 6);
          halo.addColorStop(0, COL[i] + hex(.55 * g)); halo.addColorStop(1, COL[i] + "00");
          ctx.fillStyle = halo; ctx.fillRect(x - r * 6, y - r * 6, r * 12, r * 12);
        }
        ctx.fillStyle = g > .3 ? "#fff" : COL[i];
        ctx.beginPath(); ctx.arc(x, y, r, 0, 6.2832); ctx.fill();
        ctx.strokeStyle = COL[i] + hex(.35 + .4 * g); ctx.beginPath();   /* the glint */
        ctx.moveTo(x - r - 5, y); ctx.lineTo(x + r + 5, y); ctx.moveTo(x, y - r - 5); ctx.lineTo(x, y + r + 5); ctx.stroke();
        if (!strip) {
          ctx.font = "600 11px Rajdhani, sans-serif"; ctx.fillStyle = `rgba(170,168,180,${.45 + .55 * g})`;
          ctx.fillText(CODE[i], x + 9, y - 8);
        }
      });
      if (!strip) {                               /* the running step: 16 dots, the kick's lit */
        const n = 16, gap = Math.min(22, (w - 48) / n), x0 = w < 700 ? 24 : w - 24 - gap * n, y = h - 34;
        for (let s = 0; s < n; s++) {
          const on = BEAT[0][s] !== ".", x = x0 + s * gap + Math.floor(s / 4) * 3;
          ctx.fillStyle = s === last && !still ? "#ffc98a" : on ? "#ff602099" : "#2a2a34";
          ctx.fillRect(x, y, gap - 6, 6);
        }
        ctx.font = "600 11px Rajdhani, sans-serif"; ctx.fillStyle = "#6c6a76";
        ctx.fillText(`PAT 1  ${BPM} BPM`, x0, y - 10);
      }
      for (let i = 0; i < 11; i++) glow[i] *= .9;
      if (!still) requestAnimationFrame(frame);
    }
    const hex = (a) => Math.round(Math.max(0, Math.min(1, a)) * 255).toString(16).padStart(2, "0");
    layout();
    addEventListener("resize", layout);
    requestAnimationFrame(frame);
  }
  const go = () => document.querySelectorAll("canvas[data-sky]").forEach(start);
  document.readyState === "loading" ? addEventListener("DOMContentLoaded", go) : go();
})();
