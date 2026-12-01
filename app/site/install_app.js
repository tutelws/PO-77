/* PO-77's own part of the web installer (fm1.toml install_app; fm1-base web/installer.html APP): the sound pack
   (one of them: radio buttons) and boxes for the themes to build in. Every pairing has its package beside the full
   one (tools/release.py): po-77-X.Y.fwsc is CLASSIC with all three themes, po-77-X.Y-constellation-lamplight.fwsc two
   of them, po-77-X.Y-perk.fwsc PERK with all three... A choice changed loads that package in the page's place;
   Install waits for it. At least one theme stays ticked. */
(() => {
  const THEMES = [["constellation", "CONSTELLATION", "Black and colour; the instruments as stars"],
                  ["lamplight", "LAMPLIGHT", "A dark room lit by what you play"],
                  ["cyber", "CYBER", "Red and cyan, cut corners; all eleven on one stage"]];
  const SOUNDS = [["classic", "CLASSIC", "PO-77's own eleven: membrane kick, 808, tom, clap, snare, hats, cymbal, lo-fi, riser, bass"],
                  ["perk", "PERK", "Starts with the heavier drum voices: folded, wavetable, resonant and complex kick, tom, snare and hats; the rest CLASSIC's"]];
  const go = $("go");
  const snd = document.createElement("fieldset");
  snd.className = "thpick sndpick";
  snd.innerHTML = "<legend>Sound</legend>" +
    "<p class=\"small\">The pack is the kit the firmware starts with: every firmware has all sixteen instruments, and ALGORITHM puts any of them in any slot. Projects and kits keep their own, whichever pack you install.</p>" +
    "<div class=\"opts two\">" + SOUNDS.map(([id, name, what], i) =>
      `<label class="th snd ${id}" for="snd_${id}"><input type="radio" name="sound" id="snd_${id}"${i ? "" : " checked"}>` +
      `<strong>${name}</strong><span>${what}</span></label>`).join("") +
    "</div>";
  go.parentElement.parentElement.insertBefore(snd, go.parentElement);
  const box = document.createElement("fieldset");
  box.className = "thpick";
  box.innerHTML = "<legend>Themes in the firmware</legend>" +
    "<p class=\"small\">Only the ones ticked are built in. On the FM-1, HOME held + SELECT goes through them.</p>" +
    "<div class=\"opts\">" + THEMES.map(([id, name, what]) =>
      `<label class="th ${id}" for="th_${id}"><input type="checkbox" id="th_${id}" checked>` +
      (id === "cyber" ? `<div class="swatch" aria-hidden="true"></div>` :    /* (an extra one: no picture) */
       `<img src="../img/theme-${id}.png" width="240" height="240" alt="">`) +
      `<strong>${name}</strong><span>${what}</span></label>`).join("") +
    "</div><p class=\"small\" id=\"th_status\" role=\"status\"></p>";
  go.parentElement.parentElement.insertBefore(box, go.parentElement);
  let loading = null, seq = 0;
  const chosen = () => THEMES.map(([id]) => id).filter((id) => $("th_" + id).checked);
  const sound = () => SOUNDS.map(([id]) => id).find((id) => $("snd_" + id).checked) || SOUNDS[0][0];
  const pkgOf = (ids, snd) => {                       /* (the first pack and every theme: no word for them) */
    const parts = (snd === SOUNDS[0][0] ? [] : [snd]).concat(ids.length === THEMES.length ? [] : ids);
    return parts.length ? meta.pkg.replace(/\.fwsc$/, "-" + parts.join("-") + ".fwsc") : meta.pkg;
  };
  const soundName = (id) => SOUNDS.find(([s]) => s === id)[1];
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  async function load() {
    const my = ++seq, ids = chosen(), snd = sound(), url = pkgOf(ids, snd);
    go.disabled = true;
    $("th_status").textContent = "Loading the firmware: " + soundName(snd) + " with " + ids.join(", ") + "…";
    for (let i = 0; !image && i < 200; i++) await sleep(50);   /* (the page's own load of the full one first) */
    try {
      const r = await fetch(url);
      if (!r.ok) throw new Error(`${url}: HTTP ${r.status}`);
      const pkg = new Uint8Array(await r.arrayBuffer());
      if (productOf(pkg) !== meta.product) throw new Error(`${url}: another build`);
      const img = logicalImage(pkg);
      checkUfw(img);
      if (my !== seq) return;                         /* (another box changed meanwhile: that one's) */
      image = img;
      $("th_status").textContent = `Ready: ${soundName(snd)}, ${ids.join(", ")}.`;
      go.disabled = false;
    } catch (e) {
      if (my === seq) $("th_status").textContent = "Could not load it: " + e.message + ". Reload the page.";
    }
  }
  SOUNDS.forEach(([id]) => $("snd_" + id).addEventListener("change", () => { loading = load(); }));
  THEMES.forEach(([id]) => $("th_" + id).addEventListener("change", (ev) => {
    if (!chosen().length) { ev.target.checked = true; return; }   /* at least one */
    loading = load();
  }));
  return { before: async () => { if (loading) await loading; return {}; } };
})()
