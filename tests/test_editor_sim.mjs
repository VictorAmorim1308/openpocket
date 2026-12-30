// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket Bass: the editor on the site's simulated pedal (editor.html?sim=1, docs/edsimdock.js, docs/sim/webmidi.js),
// at an iPhone's size: it connects with no Web MIDI and no pedal, a change in the editor reaches the simulated pedal, the
// pedal's footswitch reaches the editor, and the dock shows the pedal's screen.
import { createRequire } from "node:module";
import { spawn } from "node:child_process";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
const pw = createRequire(import.meta.url)("playwright");
const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const srv = spawn("python3", ["-m", "http.server", "8813", "--bind", "127.0.0.1"], { cwd: join(ROOT, "docs"), stdio: "ignore" });
await new Promise((r) => setTimeout(r, 700));
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(72)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const b = await pw.chromium.launch();
const ctx = await b.newContext({ ...pw.devices["iPhone 15"] });
await ctx.addInitScript(() => { delete Navigator.prototype.requestMIDIAccess; });   // Safari: no Web MIDI at all
const p = await ctx.newPage();
const errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("console", (m) => { if (m.type() === "error") errs.push(m.text()); });
const state = () => p.evaluate(async () => (await (await fetch("/api/state")).json()));
try {
  await p.goto("http://127.0.0.1:8813/editor.html");
  ok(await p.locator("button", { hasText: "Testar na pedaleira simulada" }).count() === 1, "no Web MIDI: the page offers the simulated pedal");
  await p.locator("button", { hasText: "Testar na pedaleira simulada" }).click();
  await p.waitForFunction(() => document.body.dataset.conn === "ready", null, { timeout: 60000 });
  ok(/BlackBox/.test(await p.textContent("#status")), "connected to the simulated BlackBox");
  const s0 = await state();
  await p.click("#simdock [data-act=min]");
  await p.click("#simdock [data-press=fs_up]");
  await p.waitForTimeout(1500);
  const s1 = await state();
  ok(s1.slot === (s0.slot + 1) % 52 || s1.slot === s0.slot + 1, `the dock's footswitch moves the pedal (${s0.slot} -> ${s1.slot})`);
  ok((await p.textContent("body")).includes(s1.preset.name), "and the editor follows it");
  const tile = p.locator("#tiles .tile .pw").first();
  const bi = Number(await p.locator("#tiles .tile").first().getAttribute("data-b"));
  const was = s1.preset.on[bi];
  await tile.click();
  await p.waitForTimeout(400);
  ok((await state()).preset.on[bi] === (was ? 0 : 1), `a block switched in the editor switches on the pedal (block ${bi})`);
  // the board: only what is in use; + puts a pedal there, x takes it off; the AMP's capture is chosen on the AMP itself
  const n0 = await p.locator("#tiles .tile").count(), on0 = (await state()).preset.on.filter(Boolean).length;
  await p.locator("#tiles .addb").last().click();
  const offered = await p.locator("#menu button").allTextContents();
  ok(offered.length > 0 && offered.length + n0 === 6, `+ offers the pedals not on the board (${offered.join(", ")})`);
  await p.locator("#menu button").first().click();
  await p.waitForTimeout(500);
  ok(await p.locator("#tiles .tile").count() === n0 + 1 && (await state()).preset.on.filter(Boolean).length === on0 + 1, "the chosen pedal is on the board, and on");
  const added = Number(await p.locator("#tiles .tile.sel").getAttribute("data-b"));
  await p.click(`#tiles .tile[data-b="${added}"] .rmb`);
  await p.waitForTimeout(500);
  const gone = await p.locator(`#tiles .tile[data-b="${added}"]`).count(), onAfter = (await state()).preset.on[added];
  ok(gone === 0 && !onAfter, `x takes it off the board (and off) [${gone} ${onAfter}]`);
  if (await p.locator("#tiles .g-amp").count() === 0) { await p.locator("#tiles .addb").last().click(); await p.locator("#menu button", { hasText: "BASS AMP" }).click(); await p.waitForTimeout(500); }
  ok(await p.locator("#tiles .g-amp select.tsw").count() === 1 && await p.isHidden("#block .type"), "the AMP's capture is chosen on the AMP on the board");
  // the EQ's GEB-7: seven bands and LEVEL in the editor, the same on the pedal
  if (await p.locator("#tiles .g-eq").count() === 0) { await p.locator("#tiles .addb").last().click(); await p.locator("#menu button", { hasText: "EQUALIZER" }).click(); await p.waitForTimeout(500); }
  await p.locator("#tiles .g-eq select.tsw").selectOption({ label: "GEB-7" });
  await p.waitForTimeout(600);
  ok(await p.locator("#params .kn").count() === 8, "GEB-7: seven bands and LEVEL as knobs");
  await p.evaluate(() => { const c = document.getElementById("pg7_5"); c.value = 80; c.dispatchEvent(new Event("input", { bubbles: true })); });
  await p.waitForTimeout(700);
  const q7 = (await state()).preset.p;
  ok(q7[9][0] === 80 && q7[8].every((v) => v === 50) && q7[9][1] === 50 && q7[9][2] === 50 && q7[10][1] === 77, `GEB-7: 4.5 kHz set in the editor is set on the pedal, the others flat [${q7[8]} ${q7[9]} ${q7[10]}]`);
  await p.locator("#tiles .g-eq select.tsw").selectOption({ label: "GEB-7 MOD" });
  await p.waitForTimeout(600);
  const nm = await p.locator("#params").innerText(), qm = (await state()).preset.p;
  ok(/250 HZ/i.test(nm) && /1\.5 KHZ/i.test(nm) && !/400 HZ|800 HZ/i.test(nm) && qm[9][0] === 80, "GEB-7 MOD: 250 Hz and 1.5 kHz, the settings kept");
  if (process.env.SHOT) await p.locator("#block").screenshot({ path: process.env.SHOT });
  const lit = await p.evaluate(() => { const d = document.querySelector("#simdock canvas").getContext("2d").getImageData(0, 0, 240, 240).data; let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 60) n++; return n; });
  ok(lit > 5000, "the dock shows the pedal's screen");
  ok(!errs.length, `no page errors ${errs.slice(0, 3).join(" | ")}`);
} catch (e) { console.log(e); failed++; }
await b.close(); srv.kill();
console.log(failed ? `\n${failed} editor-on-simulator test(s) FAILED` : "\neditor on the simulated pedal: all ok");
process.exit(failed ? 1 : 0);
