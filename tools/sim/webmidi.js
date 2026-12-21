// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket Bass: a Web MIDI access whose one port pair is the simulated pedal running in this page (./web-host.js,
// tests/edsim.c as WebAssembly). The editor (editor.html?sim=1) talks to it exactly as to a pedal on the USB cable, in
// any browser, Safari on iPhone included, with no app, no driver and no pedal. Nothing reaches a real pedal from here.
import { onMidi, sendMidi } from "./web-host.js";

const NAME = "OpenPocket (simulador)";

export function simAccess() {
  const port = (type) => ({
    id: `op-websim-${type}`, name: NAME, manufacturer: "OpenPocket", version: "1", type, state: "connected", connection: "closed",
    onstatechange: null, onmidimessage: null,
    open() { this.connection = "open"; return Promise.resolve(this); },
    close() { this.connection = "closed"; return Promise.resolve(this); },
    addEventListener() { }, removeEventListener() { },
  });
  const input = port("input"), output = port("output");
  output.send = (data) => sendMidi(data);
  onMidi((data) => { if (input.onmidimessage) input.onmidimessage({ data, target: input }); });
  return {
    inputs: new Map([[input.id, input]]), outputs: new Map([[output.id, output]]),
    sysexEnabled: true, onstatechange: null, simulated: true,
  };
}
