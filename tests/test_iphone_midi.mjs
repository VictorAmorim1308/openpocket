// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the pages against a Web MIDI shaped like the iPhone apps' (MIDIWeb Browser, Web MIDI Browser): port maps
// that are not iterable (or a function), ports without open(), the pedal named "SINCO", and iOS's own extra port
// ("Network Session 1"). The installer's identify (backup page) and the editor's connect must still find the pedal.
//   node tests/test_iphone_midi.mjs   (needs build/devsim and build/edsim, as tests/run_tests.sh builds them)
import { execFileSync, spawn } from "node:child_process";
import { mkdtempSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { simAccess } from "./simpedal.mjs";
import { Updater, IS_OPENPOCKET } from "../docs/pxota.js";
import { Editor } from "../docs/pxedit.js";
import { ports, outputFor, candidateInputs } from "../docs/pxports.js";
import { PORT_RE } from "../docs/pxota.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
const TMP = mkdtempSync(join(tmpdir(), "opiphone-"));
globalThis.localStorage = { getItem: () => null, setItem: () => {} };
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(72)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };

// the iPhone view of a Map-based access: each real port renamed, no open(), maps as plain objects (or functions)
function iphone(access, { inName = "SINCO", outName = "SINCO", asFunction = false } = {}) {
  const wrap = (real, name) => {
    const p = { id: name, get name() { return name; }, get state() { return real.state; } };
    if (real.send) p.send = (b) => real.send(Array.from(b));
    else Object.defineProperty(p, "onmidimessage", { get: () => real.onmidimessage, set: (f) => { real.onmidimessage = f; } });
    return p;
  };
  const extra = { id: "net", name: "Network Session 1", state: "connected", onmidimessage: null, send: () => {} };
  const pick = (m, name) => { const o = { net: extra }; m.forEach((v, k) => { o[k] = wrap(v, name); }); return o; };
  const ins = () => pick(access.inputs, inName), outs = () => pick(access.outputs, outName);
  return asFunction ? { inputs: ins, outputs: outs } : { get inputs() { return ins(); }, get outputs() { return outs(); } };
}

// 1. reading the ports
{
  const m = new Map([["a", { name: "SINCO" }]]);
  ok(ports({ inputs: m }, "inputs").length === 1, "a Chrome Map");
  ok(ports({ inputs: { a: { name: "SINCO" }, b: { name: "x" } } }, "inputs").length === 2, "a plain object (not iterable)");
  ok(ports({ inputs: () => [{ name: "SINCO" }] }, "inputs").length === 1, "a function that returns the ports");
  const outs = [{ name: "Network Session 1" }, { name: "SINCO MIDI Out" }];
  ok(outputFor({ name: "SINCO MIDI In" }, outs, PORT_RE) === outs[1], "in/out pair with different words (SINCO MIDI In / Out)");
  ok(outputFor({ name: "SINCO" }, [{ name: "Network Session 1" }, { name: "SINCO" }], PORT_RE).name === "SINCO", "the same name next to iOS's network port");
  ok(candidateInputs({ inputs: [{ name: "Pedal X" }] }, PORT_RE).length === 1, "the only MIDI input is tried even under an unknown name");
  ok(candidateInputs({ inputs: [{ name: "Pedal X" }, { name: "Keys" }] }, PORT_RE).length === 0, "but not when there are several unknown ones");
}

// 2. the backup page's identify (docs/pxota.js) over the iPhone shape
execFileSync("python3", [join(ROOT, "tests", "fixtures.py"), TMP], { stdio: "ignore" });
for (const opts of [{}, { asFunction: true }, { inName: "SINCO MIDI In", outName: "SINCO MIDI Out" }]) {
  const sim = simAccess([join(TMP, "flash_old.bin")]);
  await sim.ready;
  const u = new Updater(iphone(sim.access, opts), null, { poll: 50 });
  const who = await u.identify();
  ok(who && IS_OPENPOCKET(who.id), `backup/installer finds the pedal ${JSON.stringify(opts)}`);
  ok(/SINCO/.test(u.seen()), "and lists the ports it sees");
  await sim.end();
}

// 3. the editor's connect (docs/pxedit.js) over the iPhone shape
{
  const child = spawn(process.env.EDSIM || join(ROOT, "build", "edsim"), [], { stdio: ["pipe", "pipe", "inherit"] });
  const access = { inputs: new Map(), outputs: new Map() };
  let port = null, buf = "", readyFn;
  const ready = new Promise((r) => { readyFn = r; });
  child.stdout.on("data", (d) => {
    buf += d.toString();
    let i;
    while ((i = buf.indexOf("\n")) >= 0) {
      const ln = buf.slice(0, i); buf = buf.slice(i + 1);
      if (ln.startsWith("#port ")) {
        const name = ln.slice(6);
        const input = { name, state: "connected", onmidimessage: null };
        const output = { name, state: "connected", send: (b) => child.stdin.write(Buffer.from(b).toString("hex") + "\n") };
        port = { input, output }; access.inputs.set(name, input); access.outputs.set(name, output); readyFn();
      } else if (!ln.startsWith("#") && port && port.input.onmidimessage && ln) port.input.onmidimessage({ data: Array.from(Buffer.from(ln, "hex")) });
    }
  });
  await ready;
  const ed = new Editor(iphone(access));
  const info = await ed.connect();
  ok(info && info.proto >= 1 && info.port === "SINCO", `editor connects on "SINCO" (${info && info.identity})`);
  ed.close();
  child.stdin.end();
}

console.log(failed ? `\n${failed} iPhone MIDI test(s) FAILED` : "\nall iPhone MIDI tests passed");
process.exit(failed ? 1 : 0);
