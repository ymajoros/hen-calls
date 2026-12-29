// hencall3.js - hen-call synthesiser, third version. Plain JavaScript, no dependency, no recorded sound.
// The clucks come from the physical model (henphys.js), the long note and the phrases from the signal-based synthesiser (hencall2.js).
// This combination was chosen by ear, by one listener; it is not a model of one organ making both sounds.
//
//   hencall3({ type, hen, seed, d, hoarse, room, n, low }) -> Float32Array, mono, 32 kHz; the options are those of hencall2.js
//   low: true = clucks made of about 250-340 pulses per second, as measured in four recordings; false = clear clucks near 800 Hz.
//        Without it, the bird decides: see lowBird().
import { HZ, hencall2, gawk, makeHen, seeded } from "./hencall2.js";
import { makeVoice, CLUCK, CLUCK_LOW } from "./henphys.js";
export { HZ };
const high = makeVoice(CLUCK), deep = makeVoice(CLUCK_LOW);
const voice = (kind, hen, o, r) => (kind === "gawk" ? gawk(hen, { ...o, style: "half" }, r) : (hen.low ? deep : high)(kind, hen, o, r));
/// The properties of a bird with low clucks: pulse rate and resonance of the throat. low: whether this bird clucks low when nothing is asked (a little under half of the birds, as in the recordings: 4 of 9).
export function lowBird(id) { const r = seeded(341 ^ (id * 1597334677)), hz = 255 * (335 / 255) ** r(), throatHz = 830 * (1040 / 830) ** r(); return { low: r() < 0.45, hz, throatHz }; }
export function hencall3(o = {}) {
  const id = o.hen ?? o.seed ?? 1; let hen = id;
  if (typeof id !== "object") { const b = lowBird(id), low = o.low === undefined ? b.low : !!o.low, h = makeHen(id); hen = low ? { ...h, low, cluckHz: b.hz, throatHz: b.throatHz } : h; }
  return hencall2({ pause: [0, 0], ...(o.type === "clucks" ? { n: 8 } : {}), ...o, hen, voice });
}
export default hencall3;
