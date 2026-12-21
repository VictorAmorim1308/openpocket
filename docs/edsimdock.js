// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket Bass: the editor on the simulated pedal (editor.html?sim=1). A small dock shows the simulated pedal's own
// screen (tests/edsim.c running as WebAssembly in this page, ./sim/web-host.js) and its two footswitches, so a change
// made in the editor can be seen on the pedal, and one made on the pedal seen in the editor. Nothing reaches a real pedal.
import { screenPixels, press } from "./sim/web-host.js";

const CSS = `
#simdock { position: fixed; z-index: 40; inset-inline-end: 12px; inset-block-end: calc(12px + env(safe-area-inset-bottom, 0px));
  display: grid; gap: 8px; padding: 10px; border: 1px solid var(--line); border-radius: var(--r-card);
  background: var(--surface); box-shadow: 0 10px 30px oklch(0 0 none / 0.5); font-size: 0.8125rem; max-inline-size: calc(100vw - 24px); }
#simdock .sim-top { display: flex; align-items: center; gap: 8px; justify-content: space-between; }
#simdock .sim-top b { color: var(--acc); }
#simdock .sim-note { color: var(--dim); font-size: 0.75rem; }
#simdock canvas { display: block; inline-size: 180px; block-size: 180px; image-rendering: pixelated; border-radius: 6px;
  background: #000; cursor: zoom-in; justify-self: center; }
#simdock.big canvas { inline-size: min(240px, calc(100vw - 48px)); block-size: auto; aspect-ratio: 1; cursor: zoom-out; }
#simdock .sim-fs { display: flex; gap: 8px; }
#simdock .sim-fs button { flex: 1; }
#simdock .sim-links { display: flex; gap: 12px; flex-wrap: wrap; font-size: 0.75rem; }
#simdock .sim-links a { color: var(--dim); }
#simdock.min > :not(.sim-top) { display: none; }
@media (max-width: 899px) {
  #simdock { inset-block-end: calc(var(--tabs-h) + 12px + env(safe-area-inset-bottom, 0px)); }
  #simdock canvas { inline-size: 120px; block-size: 120px; }
}`;

let started = false;
export function startDock() {
  if (started) return;
  started = true;
  document.head.append(Object.assign(document.createElement("style"), { textContent: CSS }));
  const d = document.createElement("aside");
  d.id = "simdock";
  d.setAttribute("aria-label", "Simulated pedal");
  d.innerHTML = `
    <div class="sim-top"><b>Simulated pedal</b><button type="button" class="btn small" data-act="min" aria-expanded="true">Hide</button></div>
    <span class="sim-note">Nothing here reaches a real pedal.</span>
    <canvas width="240" height="240" title="The pedal's screen (tap to enlarge)"></canvas>
    <div class="sim-fs">
      <button type="button" class="btn small" data-press="fs_dn" aria-label="Left footswitch: previous preset">◀ Footswitch</button>
      <button type="button" class="btn small" data-press="fs_up" aria-label="Right footswitch: next preset">Footswitch ▶</button>
    </div>
    <div class="sim-links"><a href="sim/index.html">Pedal panel (sound, knobs)</a><a href="editor.html">Leave the simulator</a></div>`;
  document.body.append(d);
  const cv = d.querySelector("canvas"), g = cv.getContext("2d"), img = g.createImageData(240, 240);
  const minBtn = d.querySelector("[data-act=min]");
  cv.onclick = () => d.classList.toggle("big");
  minBtn.onclick = () => {
    const min = d.classList.toggle("min");
    minBtn.textContent = min ? "Show the pedal" : "Hide";
    minBtn.setAttribute("aria-expanded", String(!min));
  };
  d.querySelectorAll("[data-press]").forEach((b) => { b.onclick = () => press(b.dataset.press); });
  if (matchMedia("(max-width: 899px)").matches) minBtn.onclick();   // a phone: start small, the editor first
  const draw = () => {
    if (!d.classList.contains("min") && !document.hidden) {
      const px = screenPixels(), o = img.data;
      for (let i = 0; i < px.length; i++) {
        const v = px[i], j = i * 4;
        o[j] = (v >> 11 & 31) * 255 / 31; o[j + 1] = (v >> 5 & 63) * 255 / 63; o[j + 2] = (v & 31) * 255 / 31; o[j + 3] = 255;
      }
      g.putImageData(img, 0, 0);
    }
    setTimeout(draw, 100);
  };
  draw();
}
