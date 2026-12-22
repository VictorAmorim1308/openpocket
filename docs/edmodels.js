// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket web editor: the Models section. The pedal's 16 NAM user slots and 8 cabinet IR slots, the library of
// files this browser keeps for them (docs/pxlib.js), and TONE3000 (docs/pxt3k.js). The two kinds of slot share
// everything here but how a file is read and sent.

import { knob, isBipolar } from "./edknob.js";
import { app, $, h, fill, icon, on, emit, slotName, say, task, sleep, confirmDialog, promptDialog, pickDialog, slotDialog, menu, plural, dropTarget, act, blk, typeOf } from "./edcore.js";
import { writeSlots, entry, selectPreset } from "./edpresets.js";
import { parseNam, levelTrim, packModel, readDi } from "./pxnam.js";
import { parseWav, prepareIr, packIr, irName } from "./pxir.js";
import { Library, KINDS, slotRef, usage, retarget, renamePacked, cleanSlotName, pedalKey, planMove, indexKnob, presetSlot, newId } from "./pxlib.js";
import { sendParam } from "./edsound.js";
import { t3kReady, t3kSelect, t3kSignIn, t3kSignedIn, t3kSignOut, t3kTone, t3kModels, t3kDownload, t3kUser, t3kList, t3kA2Count, t3kLink, t3kPicture, T3K_LISTS } from "./pxt3k.js";

let lib = null, namDi = null;
// the files being auditioned (v49.1): nothing here is on the pedal yet. { id, file (its own name), state: "wait" | "work" |
// "ready" | "err" | "saved", text, frac, made: { name, bytes, detail, source }, want (a slot, -1: any), lib (its library id) }
const tray = { nam: [], ir: [] };
const picked = { nam: new Set(), ir: new Set() };   // the library's files ticked, by id
let trayN = 0;
const libList = { nam: [], ir: [] };              // the library's entries, read again after each change
const pedal = () => pedalKey(app.info && app.info.identity);

const BANKS = {
  nam: {
    title: "Amp captures", sub: "NAM A2", input: "namfile", accept: (f) => /\.nam$/i.test(f.name), files: ".nam files",
    lead: "Captures for the AMP block. The pedal plays NAM A2 files only: on TONE3000, pick the A2 version.",
    slots: () => app.nam.models.filter((m) => m.user),
    // a .nam file's text -> what the pedal stores, at the same loudness as every other model
    async prepare(text, name) {
      const m = parseNam(text, name);
      if (!namDi) namDi = readDi(await (await fetch("nam_di.wav")).arrayBuffer());
      await sleep(20);                            // (the level takes a moment of the processor: let the progress show first)
      const lv = levelTrim(m.weights, namDi);
      return { name: m.name, bytes: packModel(m.name, m.weights, lv), detail: [`level ${lv >= 0 ? "+" : ""}${lv.toFixed(1)} dB`, m.note].filter(Boolean).join("; ") };
    },
    read: (f) => f.text(),
    upload: (slot, bytes, progress) => app.ed.namUpload(slot, bytes, progress),
    stage: (bytes, progress, only) => app.ed.namStage(bytes, progress, only),
    preview: (slot) => app.ed.namPreview(slot),
    commit: (slot) => app.ed.namCommit(slot),
    rename: (slot, name) => app.ed.namRename(slot, name),
    erase: (slot) => app.ed.namErase(slot),
    async reload() { app.nam = await app.ed.namList(); await app.ed.namTexts(); },
  },
  ir: {
    title: "Cabinet IRs", sub: "WAV", input: "irfile", accept: (f) => /\.wav$/i.test(f.name), files: ".wav files",
    lead: "Impulse responses for the CAB block. The pedal keeps the first 85 ms of the WAV file and evens out its level. A long one takes two slots; with no two free together, 42 ms are kept.",
    slots: () => app.irs,
    async prepare(buf, name) {
      const nm = irName(name), ir = prepareIr(parseWav(buf));
      return { name: nm, bytes: packIr(nm, ir.h, ir.ver), detail: ir.note };
    },
    read: (f) => f.arrayBuffer(),
    upload: (slot, bytes, progress) => app.ed.irUpload(slot, bytes, progress),
    stage: (bytes, progress, only) => app.ed.irStage(bytes, progress, only),
    preview: (slot) => app.ed.irPreview(slot),
    commit: (slot, bytes) => app.ed.irCommitFit(slot, bytes),
    rename: (slot, name) => app.ed.irRename(slot, name),
    erase: (slot) => app.ed.irErase(slot),
    async reload() { app.irs = await app.ed.irList(); await app.ed.irTexts(); },
  },
};
const has = (kind) => !!(app.ed && (kind === "nam" ? app.nam : app.irs));      // (null: a firmware without them)
const tag = (kind, slot) => KINDS[kind].tag(slot);

// the pedal's slots and the library, read again; then every section that shows them
export async function refreshAssets(kind, reload = true) {
  if (!has(kind)) return;
  if (reload) await BANKS[kind].reload();
  app.held[kind] = await lib.onPedal(pedal(), kind, BANKS[kind].slots());
  libList[kind] = await lib.all(kind);
  emit("assets", kind);
}
export async function loadAssets() {
  app.nam = null; app.irs = null; app.refs = { nam: null, ir: null };
  if (app.ed.hasNam) { app.nam = await app.ed.namList(); app.refs.nam = slotRef(app.cat, "nam", app.nam.nfact, app.nam.nuser); }
  if (app.ed.hasIr) { app.irs = await app.ed.irList(); app.refs.ir = slotRef(app.cat, "ir", 0, app.irs.length); }
  for (const k of ["nam", "ir"]) await refreshAssets(k, false);
}

// ---- writing a slot ----
async function put(kind, slot, e, progress = () => { }) {
  const rc = await BANKS[kind].upload(slot, e.bytes, progress);
  if (rc) throw new Error(rc === 2 ? "the pedal could not write its memory" : `the pedal refused the ${KINDS[kind].thing}`);
  lib.setLink(pedal(), kind, slot, e.id);
}
async function clear(kind, slot) {
  if (await BANKS[kind].erase(slot)) throw new Error("the pedal could not empty the slot");
  lib.setLink(pedal(), kind, slot, null);
}
// a file taken off the pedal remembers its slot: sent back, it returns there, and the presets that named the slot play it again
async function leave(kind, slot) {
  const e = app.held[kind].get(slot);
  await clear(kind, slot);
  if (e) await lib.put({ ...e, home: slot });
}
const freeSlot = (kind, taken = new Set()) => {
  const l = BANKS[kind].slots(), free = (x) => x && !x.used && !taken.has(x.slot);
  const s = (kind === "ir" && l.find((x) => free(x) && free(l[x.slot + 1]))) || l.find(free);   // (an IR: two free together, for a long one)
  return s ? s.slot : -1;
};
const usedBy = (kind) => (app.refs[kind] ? usage(app.bank, app.refs[kind]) : new Map());
// the presets using each slot, once every preset has been read: null (with the reason shown) when one cannot be read
async function knownUse(kind) {
  const n = app.slots.length;
  if (app.bank.filter(Boolean).length < n) {
    const read = await task("Reading the presets", async (progress) => { for (let i = 0; i < n; i++) { progress(i / n); await entry(i); } return ""; });
    if (read === undefined) return null;
  }
  return usedBy(kind);
}
const presetNames = (list) => list.map((s) => `${slotName(s)} ${app.slots[s].name}`).join(", ");

// every file, however it came (a button, a slot, a drop, TONE3000), waits here first: heard, named, then sent to a slot
const stem = (f) => String(f || "").replace(/\.(nam|wav)$/i, "");
function trayAdd(kind, file, more = {}) {
  const it = { id: `f${++trayN}`, file, state: "wait", text: "Waiting", frac: 0, made: null, want: -1, lib: null, ...more };
  tray[kind].push(it);
  return it;
}
const showTray = (kind) => setTimeout(() => $(`${kind}tray`)?.scrollIntoView({ block: "nearest", behavior: "smooth" }), 50);
export async function openFiles(kind, files, into = -1) {
  const B = BANKS[kind], items = files.map((f) => trayAdd(kind, f.name, { want: into }));
  render(kind); showTray(kind);
  const done = await task(files.length === 1 ? `Opening ${files[0].name}` : `Opening ${files.length} ${KINDS[kind].things}`, async (progress) => {
    for (const [i, f] of files.entries()) {
      const it = items[i];
      try {
        Object.assign(it, { state: "work", text: kind === "nam" ? "Measuring its level" : "Reading" }); render(kind);
        it.made = { ...(await B.prepare(await B.read(f), f.name)), source: { from: "file", file: f.name } };
        Object.assign(it, { state: "ready", text: "" });
      } catch (err) { Object.assign(it, { state: "err", text: err.message.replace(/^./, (c) => c.toUpperCase()) }); }
      progress((i + 1) / files.length); render(kind);
    }
    const bad = items.filter((x) => x.state === "err").length, good = items.length - bad;
    if (items.length === 1) return bad ? { text: `${files[0].name}: ${items[0].text}`, kind: "err" } : "";
    return { text: `${good} ready to hear${bad ? `, ${bad} could not be opened: the list says why` : ""}.`, kind: !good ? "err" : bad ? "info" : "ok" };
  });
  if (done === undefined) { for (const it of items) if (it.state === "wait" || it.state === "work") trayDrop(kind, it); return; }
  if (items.length === 1 && items[0].state === "ready") await startTrial(kind, items[0]);      // (one file: heard at once)
}
async function trayDrop(kind, it) {
  if (trial.item === it) await endTrial();
  tray[kind] = tray[kind].filter((x) => x !== it);
  render(kind);
}
async function trayClear(kind) {
  const left = tray[kind].filter((x) => x.state === "ready" && !x.lib).length;
  if (left > 1 && !(await confirmDialog({ title: "Close this list?", body: `${plural(left, "file")} not saved yet. Nothing on the pedal changes.`, confirm: "Close the list", danger: true }))) return;
  if (trial.kind === kind) await endTrial();
  tray[kind] = [];
  render(kind);
}
async function keepAll(kind) {                                     // the ones left, into the library on this computer
  const l = tray[kind].filter((x) => x.state === "ready" && !x.lib);
  for (const it of l) { const e = await lib.add({ kind, name: it.made.name, bytes: it.made.bytes, detail: it.made.detail, source: it.made.source }); it.lib = e.id; }
  if (trial.kind === kind) await endTrial();
  tray[kind] = tray[kind].filter((x) => !l.includes(x));
  await refreshAssets(kind, false);
  say(`${plural(l.length, KINDS[kind].thing)} kept on this computer.`, "ok");
}
function trayFromLib(kind, e) {
  return tray[kind].find((x) => x.lib === e.id && x.state === "ready") ||
    trayAdd(kind, fileOf(e) || e.name, { state: "ready", text: "", want: Number.isInteger(e.home) ? e.home : -1, lib: e.id, made: { name: e.name, bytes: e.bytes, detail: e.detail, source: e.source } });
}
async function removeFromPedal(kind, s) {
  const K = KINDS[kind], use = await knownUse(kind);
  if (!use) return;
  const u = use.get(s.slot) || [], kept = app.held[kind].has(s.slot);
  const body = h("div", {},
    u.length ? h("p", { class: "warn", text: `${plural(u.length, "preset")} ${u.length === 1 ? "uses" : "use"} it: ${presetNames(u)}. ${u.length === 1 ? "It plays" : "They play"} without ${K.without} until another ${K.thing} is in ${tag(kind, s.slot)}.` }) : h("p", { text: "No saved preset uses it." }),
    h("p", { class: "dim", text: kept ? "It stays in the library on this computer: you can send it back later." : `It is not in this browser's library: to get it back you need its file again.` }));
  if (!(await confirmDialog({ title: `Remove ${s.name} from ${tag(kind, s.slot)}?`, body, confirm: "Remove from the pedal", danger: true }))) return;
  await task(`Emptying ${tag(kind, s.slot)}`, async () => { await leave(kind, s.slot); await refreshAssets(kind); return `${tag(kind, s.slot)} is empty.`; });
}
async function renameSlot(kind, s) {
  const e = app.held[kind].get(s.slot);
  const name = await promptDialog({ title: `Rename ${s.name}`, label: "Name on the pedal (11 characters at most)", value: s.name, max: 11, file: fileOf(e), hint: "The pedal shows this name in the block's settings. Presets keep using the slot." });
  const nm = name === null ? "" : cleanSlotName(name);
  if (!nm || nm === s.name) return;
  await task(`Renaming ${s.name}`, async (progress) => {
    const rc = await BANKS[kind].rename(s.slot, nm);   // OpenPocket Bass: the pedal renames it in place (no file needed)
    if (rc === null) {                                // (an older firmware: sent again from the library)
      if (!e) throw new Error("this pedal's firmware renames only what is in this browser's library: load its file again");
      const next = await lib.put({ ...e, name: nm, bytes: renamePacked(e.bytes, nm) });
      await put(kind, s.slot, next, progress);
    } else if (rc) throw new Error(rc === 2 ? "the pedal could not write its memory" : "the pedal could not rename it");
    else if (e) await lib.put({ ...e, name: nm, bytes: renamePacked(e.bytes, nm) });
    await refreshAssets(kind);
    return `${tag(kind, s.slot)} is ${nm} now.`;
  });
}
// a slot's file to another slot (or the two change places); the presets that play them follow
async function moveSlot(kind, s) {
  const held = app.held[kind], slots = BANKS[kind].slots(), use = await knownUse(kind), ref = app.refs[kind];
  if (!use) return;
  const to = await pickDialog({
    title: `Move ${s.name} to…`, intro: "Presets that use it follow it to its new slot.", searchable: false,
    items: slots.map((x) => ({ value: x.slot, n: tag(kind, x.slot), name: x.used ? x.name : "Empty", tag: x.used ? "changes places" : "",
      disabled: x.slot === s.slot || !!x.cont || (x.used && !held.has(x.slot)), why: x.slot === s.slot ? "It is here now." : x.cont ? "The long IR before it takes this slot too." : "Not in this browser's library: it cannot change places." })),
    consequence: (it) => {
      const n = (use.get(s.slot) || []).length + (slots[it.value].used ? (use.get(it.value) || []).length : 0);
      return { text: `${slots[it.value].used ? `${s.name} and ${slots[it.value].name} change places.` : `${s.name} goes to ${it.n}.`} ${n ? `${plural(n, "preset")} ${n === 1 ? "is" : "are"} updated to follow.` : "No saved preset is affected."}`, confirm: `Move to ${it.n}` };
    },
  });
  if (to === null) return;
  const plan = planMove(s.slot, to, held, (x) => slots[x].used);
  if (plan.error) { say(plan.error, "err"); return; }
  await task(`Moving ${s.name}`, async (progress) => {
    for (const [i, [slot, e]] of plan.writes.entries()) {
      const part = (x) => progress((i + x) / (plan.writes.length + 1));
      if (e) await put(kind, slot, e, part); else await clear(kind, slot);
    }
    const changes = [];
    for (let i = 0; i < app.slots.length; i++) {
      const b = await entry(i), q = b.saved ? retarget(b.preset, ref, plan.map) : null;
      if (q) changes.push({ slot: i, preset: q });
    }
    const live = presetSlot(app.st.preset, ref), dirty = app.st.dirty;
    if (changes.length) await writeSlots(changes);
    if (dirty && plan.map.has(live)) await app.ed.setParam(ref.b, 0, indexKnob(ref.base + plan.map.get(live), ref.n));
    await refreshAssets(kind);
    return `${s.name} is in ${tag(kind, to)} now.${changes.length ? ` ${plural(changes.length, "preset")} updated to follow.` : ""}`;
  });
}
async function forget(kind, list) {
  const one = list.length === 1;
  if (!(await confirmDialog({ title: one ? `Delete ${list[0].name} from the library?` : `Delete ${list.length} files from the library?`,
    body: h("div", {}, h("p", { text: "It is removed from this computer's library. What is on the pedal is not touched." }),
      one ? null : h("ul", { class: "del-list" }, list.map((e) => h("li", {}, h("b", { text: e.name }), " ", h("span", { class: "dim", text: fileOf(e) }))))),
    confirm: "Delete", danger: true }))) return;
  for (const e of list) { await lib.remove(e.id); picked[kind].delete(e.id); for (const x of tray[kind]) if (x.lib === e.id) x.lib = null; }
  await refreshAssets(kind, false);
  if (!one) say(`${list.length} files deleted from this computer.`, "ok");
}
function pickFile(kind, into = -1) {
  const inp = $(BANKS[kind].input);
  inp.multiple = into < 0;
  inp.value = "";
  inp.onchange = () => { const f = [...inp.files]; if (f.length) openFiles(kind, f, into); };
  inp.click();
}

// ---- OpenPocket Bass: a file heard on the pedal before it takes a slot (NAM_PREVIEW / IR_PREVIEW) ----
// The file goes into the pedal's staging buffer and plays as if slot `slot` held it: the sound's AMP (or CAB) points
// there and is switched on, its tone settings work as usual. Saved: written into the slot chosen, under the name typed.
// Dropped: the slot plays what it really holds again, and the block is put back as it was.
const trial = { kind: null, item: null, slot: -1, prev: null, live: false };
const TRY_SET = { nam: [1, 2, 3, 4, "level"], ir: [1, 2, 3, 4] };   // the settings shown while trying (k, or the AMP's LEVEL)
const SFX = 3;                                                    // (the AMP's LEVEL lives in the SFX block's 1st setting)
async function pointAt(kind, slot) {                              // the sound plays slot `slot` in its block, switched on
  const ref = app.refs[kind];
  if (!ref) return;
  const B = blk(ref.b);
  if (B.fixed === undefined || B.fixed < 0) { if (app.st.preset.type[ref.b] !== ref.t) await app.ed.setType(ref.b, ref.t); }
  await app.ed.setParam(ref.b, 0, indexKnob(ref.base + slot, ref.n));
  await app.ed.setOn(ref.b, true);
  app.st = await app.ed.state();
  emit("state", {});
}
async function startTrial(kind, it) {
  if (trial.kind) await endTrial();
  const B = BANKS[kind], K = KINDS[kind], ref = app.refs[kind];
  return task(`Loading ${stem(it.file)} to hear`, async (progress) => {
    await B.stage(it.made.bytes, (x) => progress(0.9 * x));
    const free = freeSlot(kind), to = it.want >= 0 ? it.want : free >= 0 ? free : 0;
    const p = app.st.preset;
    Object.assign(trial, { kind, item: it, slot: to, live: false,
      prev: { knob: p.p[ref.b][0], on: !!p.on[ref.b], type: p.type[ref.b], level: p.p[SFX][0] } });
    const rc = await B.preview(to);
    if (rc === 0) { trial.live = true; await pointAt(kind, to); }
    else { trial.kind = trial.item = null; if (rc !== null) throw new Error(`the pedal refused the ${K.thing}`); it.old = true; }
    render(kind);
    showTray(kind);
    return it.old ? { text: "This pedal's firmware cannot play a file before it is saved. Update it from the installer to try files first.", kind: "info" } : `${stem(it.file)} plays on the pedal now.`;
  });
}
async function endTrial(restore = true) {                         // dropped: the slot and the block as they were
  const kind = trial.kind, ref = kind && app.refs[kind], prev = trial.prev;
  if (!kind) return;
  trial.kind = trial.item = null;
  try {
    if (trial.live) await BANKS[kind].preview(null);
    if (restore && ref && prev && app.ed) {
      if (app.st.preset.type[ref.b] !== prev.type) await app.ed.setType(ref.b, prev.type);
      await app.ed.setParam(ref.b, 0, prev.knob);
      await app.ed.setOn(ref.b, prev.on);
      app.st = await app.ed.state(); emit("state", {});
    }
  } catch (_) { }
  trial.live = false;
  render(kind);
}
// the slot and the name, asked with the file's own name in sight; then written
async function saveItem(kind, it) {
  const B = BANKS[kind], K = KINDS[kind], live = trial.item === it && trial.live;
  const slots = B.slots(), use = await knownUse(kind);
  if (!use) return;
  const free = freeSlot(kind), first = it.want >= 0 && !(slots[it.want] || {}).cont && (it.lib === null || !slots[it.want].used) ? it.want : free >= 0 ? free : 0;
  const ans = await slotDialog({
    title: `Save this ${K.thing} to the pedal`, file: it.file, name: it.made.name, max: 11, slot: first,
    slots: slots.filter((s) => !s.cont).map((s) => ({ value: s.slot, text: `${tag(kind, s.slot)}  ${s.used ? `${s.name} (replace)` : "empty"}` })),
    note: (slot, nm) => {
      const s = slots[slot], u = use.get(slot) || [];
      return { danger: !!s.used, confirm: s.used ? `Replace ${tag(kind, slot)}` : `Save in ${tag(kind, slot)}`,
        text: u.length ? `${plural(u.length, "preset")} (${presetNames(u)}) will play ${nm} instead.` : s.used ? `${s.name} leaves the pedal. No saved preset uses it.` : "" };
    },
  });
  if (!ans) return;
  const slot = ans.slot, nm = cleanSlotName(ans.name) || it.made.name;
  if (trial.kind && !live) await endTrial();                       // (the pedal has one staging buffer)
  await task(`Saving ${nm} in ${tag(kind, slot)}`, async (progress) => {
    const bytes = nm === it.made.name ? it.made.bytes : renamePacked(it.made.bytes, nm);
    if (live) {
      if (bytes !== it.made.bytes) await B.stage(bytes, () => { }, [0]);   // (already there: the header only)
      progress(0.3);
    }
    const rc = live ? await B.commit(slot, bytes) : await B.upload(slot, bytes, (x) => progress(0.9 * x));
    if (rc) throw new Error(rc === 2 ? "the pedal could not write its memory" : `the pedal refused the ${K.thing}`);
    let e = it.lib && await lib.get(it.lib);
    if (!e) e = await lib.add({ kind, name: nm, bytes, detail: it.made.detail, source: it.made.source });
    if (e.name !== nm || (e.source || {}).file !== (it.made.source || {}).file) {   // (the same data under another name: a copy of its own if another slot plays it)
      const other = [...app.held[kind]].some(([s, x]) => s !== slot && x.id === e.id);
      e = await lib.put({ ...e, name: nm, bytes, source: it.made.source, ...(other ? { id: newId(), added: Date.now() } : {}) });
    }
    lib.setLink(pedal(), kind, slot, e.id);
    if (live) { trial.kind = trial.item = null; trial.live = false; await B.preview(null); }
    Object.assign(it, { state: "saved", text: `In ${tag(kind, slot)} as ${nm}` });
    await B.reload();
    if (live) await pointAt(kind, slot);
    if (!tray[kind].some((x) => x.state !== "saved")) tray[kind] = [];        // (nothing left to hear)
    await refreshAssets(kind);
    progress(1);
    return live ? `${nm} is in ${tag(kind, slot)}. The sound playing now uses it: save the preset to keep it that way.` : `${nm} is in ${tag(kind, slot)}. Choose it in the ${K.block} block.`;
  });
  render(kind);
}
function trialControls(kind) {
  const ref = app.refs[kind];
  if (!ref || !trial.live) return null;
  const p = app.st.preset, T = typeOf(p, ref.b);
  return h("div", { class: "trial-ctl" }, TRY_SET[kind].map((k) => {
    const lv = k === "level", b = lv ? SFX : ref.b, kk = lv ? 0 : k, param = lv ? { name: "LEVEL" } : T.params[k];
    if (!param) return null;
    const id = `try${kind}${kk}${lv ? "l" : ""}`, v = p.p[b][kk];
    const show = (x) => lv ? `${(x - 50) * 0.24 > 0 ? "+" : ""}${((x - 50) * 0.24).toFixed(1)} dB` : (param.texts && param.texts[x]) || String(x);
    const out = h("output", { class: "val", for: id, text: show(v) });
    const ctl = h("input", { type: "range", id, min: 0, max: 100, step: 1, value: v, "aria-label": param.name,
      oninput: () => { out.textContent = show(+ctl.value); sendParam(b, kk, +ctl.value); } });
    return h("div", { class: "prm kn" }, h("label", { for: id, text: param.name }), knob(ctl, { bipolar: lv || isBipolar(param) }), h("div", { class: "kv" }, out));
  }));
}
function trayRow(kind, it) {
  const live = trial.item === it && trial.live, ready = it.state === "ready";
  return h("div", { class: `tr ${it.state}${live ? " live" : ""}`, "data-f": it.id },
    ready ? h("button", { type: "button", class: `btn icon hear${live ? " on" : ""}`, "aria-pressed": String(live), "aria-label": live ? `Stop ${stem(it.file)}` : `Hear ${stem(it.file)}`, title: live ? "Stop" : "Hear it on the pedal",
      onclick: () => (live ? endTrial() : startTrial(kind, it)) }, icon(live ? "stop" : "play"))
      : h("span", { class: "tr-i", "aria-hidden": "true" }, it.state === "saved" ? icon("check") : it.state === "err" ? icon("alert") : null),
    h("div", { class: "tr-t" },
      h("b", { class: "tr-n", text: stem(it.file) }),
      h("span", { class: "tr-s", text: live ? "Playing on the pedal" : it.text || (it.made && it.made.detail) || "" }),
      it.state === "work" ? h("span", { class: "q-p" }, h("i", { style: "width:40%" })) : null),
    ready ? h("button", { type: "button", class: `btn small${live ? " primary" : ""} tr-save`, onclick: () => saveItem(kind, it) }, "Save to the pedal…") : null,
    it.state !== "wait" && it.state !== "work" ? h("button", { type: "button", class: "btn icon small tr-x", "aria-label": `Take ${stem(it.file)} off the list`, title: "Take it off the list", onclick: () => trayDrop(kind, it) }, icon("x")) : null,
    live ? trialControls(kind) : null);
}
function trayPanel(kind) {
  const l = tray[kind], left = l.filter((x) => x.state === "ready" && !x.lib).length, idle = l.every((x) => x.state !== "wait" && x.state !== "work");
  return h("div", { class: "tray", id: `${kind}tray` },
    h("div", { class: "tray-h" },
      h("div", {}, h("h3", { text: "Hear before saving" }), h("p", { class: "dim", text: "Play your bass and compare. A file only goes to a slot when you save it." })),
      idle ? h("button", { type: "button", class: "btn icon small", id: `${kind}trayclose`, "aria-label": "Close the list", title: "Close the list", onclick: () => trayClear(kind) }, icon("x")) : null),
    h("div", { class: "tray-l" }, l.map((it) => trayRow(kind, it))),
    left > 1 && idle ? h("div", { class: "tray-f" }, h("button", { type: "button", class: "btn small", id: `${kind}keep`, onclick: () => keepAll(kind) }, "Keep them on this computer for later")) : null);
}

// ---- a kind's card ----
function sourceLine(e) {
  if (!e) return null;                            // (what the pedal holds is enough: its file is not needed)
  const s = e.source || {};
  if (s.from === "tone3000") return h("span", { class: "meta" }, h("span", { class: "t3k-mark", text: "T3K" }), ` ${s.title}${s.creator ? ` by ${s.creator}` : ""}`);
  return h("span", { class: "meta dim", text: stem(s.file) || e.detail || "" });
}
// the name the file had when it was loaded
function fileOf(e) {
  const s = (e && e.source) || {};
  return s.from === "tone3000" ? [s.model, s.title].filter((x, i, a) => x && a.indexOf(x) === i).join(" · ") : s.file || "";
}
function usageChip(kind, slot, use) {
  if (app.bank.filter(Boolean).length < app.slots.length) return h("span", { class: "chip dim", text: "…" , title: "Reading the presets" });
  const u = use.get(slot) || [];
  if (!u.length) return h("span", { class: "chip dim", text: "Not used" });
  return h("button", { type: "button", class: "chip link", text: plural(u.length, "preset"), "aria-haspopup": "menu", title: "The presets that use it",
    onclick: (ev) => menu(ev.currentTarget, u.map((p) => ({ label: `${slotName(p)} ${app.slots[p].name}`, run: () => { emit("view-go", "sound"); selectPreset(p); } }))) });
}
const help = { nam: false, ir: false };
function slotCell(kind, s, use, e) {
  const u = use.get(s.slot) || [];
  if (s.cont) return h("div", { class: "cell full cont", "data-slot": s.slot, title: "The long IR before it takes this slot too" }, h("span", { class: "n", text: tag(kind, s.slot) }), h("span", { class: "nm dim", text: s.name }));
  if (!s.used) return h("button", { type: "button", class: `cell empty${u.length ? " need" : ""}`, "data-slot": s.slot,
    title: u.length ? `${plural(u.length, "preset")} (${presetNames(u)}) wait for this slot. Load a file into ${tag(kind, s.slot)}.` : `Load a file into ${tag(kind, s.slot)}`,
    "aria-label": `Load a file into ${tag(kind, s.slot)}`, onclick: () => pickFile(kind, s.slot) },
    h("span", { class: "n", text: tag(kind, s.slot) }), icon("plus"));
  const src = e && e.source ? (e.source.from === "tone3000" ? `TONE3000: ${e.source.title}${e.source.creator ? ` by ${e.source.creator}` : ""}` : [e.source.file, e.detail].filter(Boolean).join(", ")) : "";
  return h("div", { class: "cell full", "data-slot": s.slot, title: src || null },
    h("span", { class: "n", text: tag(kind, s.slot) }),
    h("b", { class: "nm", text: s.name }),
    e && fileOf(e) ? h("span", { class: "fn", text: stem(fileOf(e)) }) : null,
    usageChip(kind, s.slot, use),
    h("button", { type: "button", class: "btn icon small", "aria-label": `Actions for ${tag(kind, s.slot)} ${s.name}`, "aria-haspopup": "menu", onclick: (ev) => menu(ev.currentTarget, [
      { label: "Rename…", run: () => renameSlot(kind, s) },
      { label: "Move to another slot…", run: () => moveSlot(kind, s), disabled: !e, why: "Not in this browser's library: load its file again to move it." },
      { label: "Replace with a file…", run: () => pickFile(kind, s.slot) },
      "-",
      { label: "Remove from the pedal", run: () => removeFromPedal(kind, s), danger: true },
    ]) }, icon("more")));
}
function render(kind) {
  const el = $(kind);
  if (!has(kind)) {
    el.textContent = "";
    if (app.conn === "ready") el.append(h("div", { class: "card-head" }, h("h2", { text: BANKS[kind].title })),
      h("p", { class: "dim" }, `This pedal's firmware (${app.info.version}) has no ${KINDS[kind].things} yet. `, h("a", { href: "./", text: "Update it from the installer" }), "."));
    return;
  }
  const B = BANKS[kind], K = KINDS[kind], slots = B.slots(), held = app.held[kind], use = usedBy(kind);
  const used = slots.filter((s) => s.used).length;
  const onPedal = new Set([...held.values()].map((e) => e.id));
  const rest = libList[kind].filter((e) => !onPedal.has(e.id));
  const ref = app.refs[kind], color = ref && app.cat && app.cat.blocks[ref.b] ? app.cat.blocks[ref.b].color : "";
  if (color) el.style.setProperty("--c", color);
  const waiting = slots.filter((s) => !s.used && (use.get(s.slot) || []).length);
  fill(el,
    h("div", { class: "card-head" },
      h("h2", {}, B.title),
      h("span", { class: "count", id: `${kind}cap`, "aria-label": `${used} of ${slots.length} slots used`, title: `${used} of ${slots.length} slots used` }, h("b", { text: used }), `/${slots.length}`),
      h("button", { type: "button", class: `btn icon small help${help[kind] ? " on" : ""}`, "aria-expanded": String(help[kind]), "aria-label": "About these files", title: "About these files",
        onclick: () => { help[kind] = !help[kind]; render(kind); } }, "?"),
      h("span", { class: "grow" }),
      h("button", { type: "button", class: "btn small primary", id: `${kind}add`, title: `One or several ${B.files}`, onclick: () => pickFile(kind) }, icon("plus"), " Load files")),
    help[kind] ? h("p", { class: "lead dim", text: B.lead }) : null,
    tray[kind].length ? trayPanel(kind) : null,
    h("div", { class: "cells", id: `${kind}list` },
      slots.map((s) => slotCell(kind, s, use, held.get(s.slot))),
      waiting.length ? h("p", { class: "warn small" }, icon("alert"),
        ` ${waiting.map((s) => `${tag(kind, s.slot)} (${presetNames(use.get(s.slot))})`).join(", ")}: presets point to an empty slot and play without ${K.without}.`) : null));
  if (kind === "nam" && app.nam.models.some((m) => !m.user && m.used)) {   // (OpenPocket Bass: none)
    const fact = app.nam.models.filter((m) => !m.user);
    el.append(h("details", { class: "factory" }, h("summary", { text: `${fact.length} factory models` }),
      h("div", { class: "fact" }, fact.map((m) => h("span", { text: m.name }))), h("p", { class: "dim", text: "Built into the firmware: they need no slot and cannot be changed." })));
  }
  const pk = picked[kind];
  for (const id of [...pk]) if (!rest.some((e) => e.id === id)) pk.delete(id);
  if (rest.length) {
    const all = h("input", { type: "checkbox", id: `${kind}all`, onchange: () => { pk.clear(); if (all.checked) for (const e of rest) pk.add(e.id); render(kind); } });
    all.checked = pk.size === rest.length; all.indeterminate = pk.size > 0 && pk.size < rest.length;
    el.append(h("div", { class: "libbox" },
      h("div", { class: "lib-h" },
        h("h3", { text: "Saved on this computer, not on the pedal" }),
        h("label", { class: "ck" }, all, h("span", { text: "Select all" })),
        h("button", { type: "button", class: "btn small danger", id: `${kind}del`, disabled: !pk.size, onclick: () => forget(kind, rest.filter((e) => pk.has(e.id))) }, pk.size ? `Delete selected (${pk.size})` : "Delete selected")),
      h("div", { class: "slots lib", id: `${kind}lib` }, rest.map((e) => {
        const ck = h("input", { type: "checkbox", "aria-label": `Select ${e.name}`, onchange: () => { if (ck.checked) pk.add(e.id); else pk.delete(e.id); render(kind); } });
        ck.checked = pk.has(e.id);
        return h("div", { class: `srow${ck.checked ? " on" : ""}` },
          h("label", { class: "ck solo" }, ck),
          h("span", { class: "nm" }, h("b", { text: e.name }), sourceLine(e)),
          h("button", { type: "button", class: "btn small", text: "Hear", title: "Hear it on the pedal before it takes a slot", onclick: () => startTrial(kind, trayFromLib(kind, e)) }),
          h("button", { type: "button", class: "btn small", text: "Save to the pedal…", onclick: async () => { const it = trayFromLib(kind, e); await saveItem(kind, it); if (it.state === "ready" && trial.item !== it) trayDrop(kind, it); } }),
          h("button", { type: "button", class: "btn icon small", "aria-label": `Delete ${e.name} from the library`, onclick: () => forget(kind, [e]) }, icon("x")));
      }))));
  }
  else el.append(h("div", { class: "slots lib", id: `${kind}lib`, hidden: true }));
}

// ---- TONE3000 ----
const t3k = { busy: false, user: null, tab: "favorited", lists: {}, error: "", tone: null, models: null };
const gearText = (t) => [t.gear, t.format].filter(Boolean).join(" · ").toUpperCase();
const creator = (u) => (u ? u.display_name || u.username || "" : "");
const logo = () => h("span", { class: "t3k-logo", role: "img", "aria-label": "TONE3000", text: "TONE3000" });
const picture = (t, cls) => { const src = t3kPicture((t.images || [])[0]); return src ? h("img", { class: cls, src, alt: "", loading: "lazy" }) : h("span", { class: cls }); };
const avatar = (u) => { const src = t3kPicture(u.avatar_url); return src && h("img", { src, alt: "" }); };

async function browse() {
  if (!t3kReady()) { say("TONE3000 browsing is not set up in this copy of the editor. Download the A2 capture from tone3000.com and add the .nam file here.", "err"); return; }
  if (t3k.busy) return;
  t3k.busy = true; t3k.error = ""; renderT3k();
  try {
    const sel = await t3kSelect();
    await t3kSignIn(sel);
    t3k.lists = {};
    t3kUser().then((u) => { t3k.user = u; renderT3k(); }, () => { });
    if (sel.tone_id) await openTone({ id: sel.tone_id });
    else loadList(t3k.tab);
  } catch (e) {
    if (e.message !== "cancelled") t3k.error = e.message.replace(/^TONE3000: /, "");
  } finally { t3k.busy = false; renderT3k(); }
}
async function loadList(id) {
  t3k.tab = id; t3k.tone = null; t3k.error = "";
  renderT3k();
  if (t3k.lists[id]) return;
  try { t3k.lists[id] = await t3kList(id); }
  catch (e) { t3k.lists[id] = null; t3k.error = e.message; }
  renderT3k();
}
async function openTone(tone) {
  t3k.tone = tone; t3k.models = null; t3k.error = "";
  renderT3k();
  try {
    const [full, models] = await Promise.all([tone.title ? tone : t3kTone(tone.id), t3kModels(tone.id)]);
    t3k.tone = full; t3k.models = models;
  } catch (e) { t3k.error = e.message; t3k.models = []; }
  renderT3k();
}
// a model of the open tone: downloaded, measured, then it waits with the other files to be heard (nothing on the pedal yet)
async function getModels(models) {
  const tone = t3k.tone, items = [];
  const done = await task(models.length === 1 ? `Getting ${models[0].name || "the capture"} from TONE3000` : `Getting ${models.length} captures from TONE3000`, async (progress) => {
    for (const [i, m] of models.entries()) {
      const nm = m.name || tone.title || "MODEL";
      progress(i / models.length, `Downloading ${nm}…`);
      const text = await t3kDownload(m), u = tone.user || {};
      progress((i + 0.6) / models.length, `Measuring the level of ${nm}…`);
      const made = await BANKS.nam.prepare(text, `${nm}.nam`);
      made.source = { from: "tone3000", toneId: tone.id, title: tone.title || "Tone", creator: creator(u), creatorUrl: u.url || "", url: tone.url || "", gear: tone.gear || "", format: tone.format || "", image: (tone.images || [])[0] || "", model: m.name || "" };
      items.push(trayAdd("nam", nm, { state: "ready", text: "", made }));
      render("nam");
    }
    return models.length === 1 ? "" : `${models.length} ready to hear.`;
  });
  if (!items.length) return;
  showTray("nam");
  if (done !== undefined && items.length === 1) await startTrial("nam", items[0]);
}
function toneRow(t) {
  const n = t3kA2Count(t), u = t.user || {};
  return h("button", { type: "button", class: `tone${n === 0 ? " none" : ""}`, onclick: () => openTone(t) },
    picture(t, "tone-img"),
    h("span", { class: "tone-b" },
      h("span", { class: "tone-t", text: t.title || "Tone" }),
      h("span", { class: "tone-s", text: gearText(t) }),
      h("span", { class: "tone-u" }, avatar(u), creator(u))),
    h("span", { class: `chip${n === 0 ? " dim" : ""}`, text: n === null ? "A2?" : n === 0 ? "No A2" : `${n} A2` }));
}
function toneDetail() {
  const t = t3k.tone, u = t.user || {}, models = t3k.models;
  return h("div", { class: "tone-d", id: "t3kcard" },
    h("button", { type: "button", class: "btn small back", onclick: () => loadList(t3k.tab) }, icon("left"), ` ${T3K_LISTS.find((l) => l.id === t3k.tab).label}`),
    h("div", { class: "tone-h" },
      picture(t, "tone-img big"),
      h("div", { class: "tone-b" },
        h("h3", { text: t.title || "Tone" }),
        h("span", { class: "tone-s", text: gearText(t) }),
        h("a", { class: "tone-u", href: t3kLink(u.url), target: "_blank", rel: "noopener" }, avatar(u), creator(u)))),
    t.description && h("p", { class: "tone-desc dim", text: t.description }),
    models === null ? h("p", { class: "dim", text: "Reading its captures…" })
      : !models.length ? h("p", { class: "warn" }, icon("alert"), " This tone has no A2 capture, and the pedal plays A2 only. Choose another tone.")
      : h("div", { class: "tone-m" },
        models.map((m) => h("div", { class: "mrow" }, h("span", { class: "nm", text: m.name || `Capture ${m.id}` }), m.size && h("span", { class: "chip dim", text: m.size }),
          h("button", { type: "button", class: "btn small primary", text: "Get", "aria-label": `Get ${m.name || "this capture"}`, onclick: () => getModels([m]) }))),
        models.length > 1 && h("button", { type: "button", class: "btn small", text: `Get all ${models.length} to hear`, onclick: () => getModels(models) })),
    t3kLink(t.url) && h("a", { class: "ext", href: t3kLink(t.url), target: "_blank", rel: "noopener" }, "Open on TONE3000 ", icon("ext")));
}
function renderT3k() {
  const el = $("t3k");
  el.textContent = "";
  if (!has("nam")) { el.hidden = true; return; }
  el.hidden = false;
  if (!t3kSignedIn()) {
    fill(el,
      h("div", { class: "card-head" }, logo()),
      h("p", { class: "t3k-pitch", text: "Free amp captures shared by players." }),
      h("p", { class: "dim", text: "Opens in its own window: sign in there and choose a tone. Its A2 captures come back here." }),
      h("button", { type: "button", class: "btn primary", id: "t3kbrowse", disabled: t3k.busy, onclick: browse }, t3k.busy ? "Waiting for the TONE3000 window…" : "Browse TONE3000"),
      t3k.error && h("p", { class: "warn", role: "alert" }, icon("alert"), ` TONE3000: ${t3k.error}`));
    return;
  }
  const u = t3k.user;
  fill(el, h("div", { class: "card-head" }, logo(), h("span", { class: "grow" }),
    u && h("a", { class: "tone-u me", href: t3kLink(u.url), target: "_blank", rel: "noopener", title: "Signed in to TONE3000" }, avatar(u), creator(u)),
    h("button", { type: "button", class: "btn small", text: "Sign out", onclick: () => { t3kSignOut(); Object.assign(t3k, { user: null, lists: {}, tone: null, models: null, error: "" }); renderT3k(); } })),
    h("button", { type: "button", class: "btn primary", id: "t3kbrowse", disabled: t3k.busy, onclick: browse }, h("span", { class: "t3k-mark", text: "T3K" }), t3k.busy ? " Waiting for the TONE3000 window…" : " Search all of TONE3000"));
  if (t3k.error) el.append(h("p", { class: "warn", role: "alert" }, icon("alert"), ` TONE3000: ${t3k.error}`));
  if (t3k.tone) { el.append(toneDetail()); return; }
  const list = t3k.lists[t3k.tab], meta = T3K_LISTS.find((l) => l.id === t3k.tab);
  el.append(
    h("div", { class: "tabs2", role: "tablist", "aria-label": "TONE3000 lists" }, T3K_LISTS.map((l) =>
      h("button", { type: "button", role: "tab", "aria-selected": l.id === t3k.tab ? "true" : "false", text: l.label, onclick: () => loadList(l.id) }))),
    h("div", { class: "tones", id: "t3klist", role: "tabpanel", "aria-label": meta.label },
      list === undefined ? [1, 2, 3].map(() => h("div", { class: "tone-skel" }))
        : list === null ? h("p", { class: "dim empty-note", text: "This list could not be read. Search all of TONE3000 instead." })
        : list.length ? list.map(toneRow) : h("p", { class: "dim empty-note", text: meta.empty })));
}

export async function initModels() {
  lib = await Library.open();
  on("assets", (kind) => { render(kind); if (kind === "nam") renderT3k(); });
  on("bank", () => { if (app.conn === "ready") for (const k of ["nam", "ir"]) if (has(k)) render(k); });
  on("conn", () => { if (app.conn !== "ready") { trial.kind = trial.item = null; trial.live = false; } for (const k of ["nam", "ir"]) render(k); renderT3k(); });
  on("state", () => { if (trial.kind && trial.live && app.view === "models") { const el = $(`${trial.kind}tray`)?.querySelector(".trial-ctl"); if (el && !el.contains(document.activeElement)) render(trial.kind); } });
  for (const k of ["nam", "ir"]) dropTarget($(k), BANKS[k].accept, (files) => { if (has(k)) openFiles(k, files); });
}
