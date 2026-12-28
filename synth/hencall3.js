// hencall3.js - hen-call synthesiser, third version. Plain JavaScript, no dependency, no recorded sound.
// The clucks come from the physical model (henphys.js), the long note and the phrases from the signal-based synthesiser (hencall2.js).
// This combination was chosen by ear, by one listener; it is not a model of one organ making both sounds.
//
//   hencall3({ type, hen, seed, d, hoarse, room, n }) -> Float32Array, mono, 32 kHz; the options are those of hencall2.js
import { HZ, hencall2, gawk } from "./hencall2.js";
import { makeVoice, CLUCK } from "./henphys.js";
export { HZ };
const clucks = makeVoice(CLUCK), voice = (kind, hen, o, r) => (kind === "gawk" ? gawk(hen, { ...o, style: "half" }, r) : clucks(kind, hen, o, r));
export function hencall3(o = {}) { return hencall2({ pause: [0, 0], ...(o.type === "clucks" ? { n: 8 } : {}), ...o, voice }); }
export default hencall3;
