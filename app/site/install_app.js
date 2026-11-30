/* PO-77's own part of the web installer (fm1.toml install_app; fm1-base web/installer.html APP): boxes for the
   themes to build in. Every set has its package beside the full one (tools/release.py): po-77-X.Y.fwsc has all
   three, po-77-X.Y-constellation-lamplight.fwsc two of them... A box changed loads that package in the page's place; Install
   waits for it. At least one stays ticked. */
(() => {
  const THEMES = [["constellation", "CONSTELLATION", "Black and colour; the instruments as stars"],
                  ["lamplight", "LAMPLIGHT", "A dark room lit by what you play"],
                  ["cyber", "CYBER", "Red and cyan, cut corners; all eleven on one stage"]];
  const go = $("go");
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
  const pkgOf = (ids) => ids.length === THEMES.length ? meta.pkg : meta.pkg.replace(/\.fwsc$/, "-" + ids.join("-") + ".fwsc");
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  async function load() {
    const my = ++seq, ids = chosen(), url = pkgOf(ids);
    go.disabled = true;
    $("th_status").textContent = "Loading the firmware with " + ids.join(", ") + "…";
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
      $("th_status").textContent = `Ready: ${ids.join(", ")}.`;
      go.disabled = false;
    } catch (e) {
      if (my === seq) $("th_status").textContent = "Could not load it: " + e.message + ". Reload the page.";
    }
  }
  THEMES.forEach(([id]) => $("th_" + id).addEventListener("change", (ev) => {
    if (!chosen().length) { ev.target.checked = true; return; }   /* at least one */
    loading = load();
  }));
  return { before: async () => { if (loading) await loading; return {}; } };
})()
