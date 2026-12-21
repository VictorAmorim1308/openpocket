// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket: the ports of a Web MIDI access, read so that every browser works. Chrome and Edge hand out iterable Maps of
// ports that have open(); the iPhone Web MIDI apps (MIDIWeb Browser, Web MIDI Browser) put a shim in the page whose port
// maps may not be iterable (no [...map.values()]), may be a function, and whose ports may have no open(). No DOM here.

// the ports of one kind ("inputs" | "outputs") as a plain array
export function ports(access, kind) {
  let m = access ? access[kind] : null;
  if (typeof m === "function") m = m.call(access);
  if (!m) return [];
  if (Array.isArray(m)) return m.slice();
  const out = [];
  if (typeof m.forEach === "function") { m.forEach((v, k) => out.push(v && typeof v === "object" ? v : k)); return out.filter(isPort); }
  if (typeof m.values === "function") { const it = m.values(); for (let r = it.next(); !r.done; r = it.next()) out.push(r.value); return out.filter(isPort); }
  return Object.keys(m).map((k) => m[k]).filter(isPort);
}
const isPort = (p) => !!p && typeof p === "object";
export const live = (p) => p.state !== "disconnected";
export const liveInputs = (access) => ports(access, "inputs").filter(live);
export const liveOutputs = (access) => ports(access, "outputs").filter(live);

// open a port where the browser has open(). Never a reason to skip the port: a shim without it delivers anyway, and a
// port another program holds simply does not answer the handshake that follows.
export async function openPort(p) {
  if (typeof p.open !== "function") return;
  try { await p.open(); } catch (_) { }
}

// a port name without the words that tell input from output ("SINCO MIDI In" and "SINCO MIDI Out" -> "sinco midi")
const stem = (n) => String(n || "").toLowerCase().replace(/\b(in|input|out|output)\b/g, " ").replace(/[\s:_\-()]+/g, " ").trim();

// the output that belongs to an input: the same name, else the same name without in/out, else the one output whose name
// fits `re` (iOS also lists "Network Session 1" and the like), else the only output there is
export function outputFor(input, outs, re) {
  const o = outs.filter(live);
  const same = o.find((p) => p.name === input.name);
  if (same) return same;
  const s = stem(input.name);
  const near = s ? o.filter((p) => stem(p.name) === s) : [];
  if (near.length === 1) return near[0];
  const fit = re ? o.filter((p) => re.test(p.name || "")) : [];
  if (fit.length === 1) return fit[0];
  return o.length === 1 ? o[0] : null;
}

// the inputs worth a handshake: those whose name fits `re`; when none does and there is only one MIDI input (a phone
// with just the pedal on its USB-C port, under a name nobody listed yet), that one
export function candidateInputs(access, re) {
  const ins = liveInputs(access);
  const fit = ins.filter((p) => re.test(p.name || ""));
  return fit.length || ins.length !== 1 ? fit : ins;
}
