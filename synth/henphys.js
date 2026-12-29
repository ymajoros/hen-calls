// henphys.js - physically inspired model of the hen's voice (experimental). Plain JavaScript, no dependency, no recorded sound.
// Two unequal membranes set in vibration by air-sac pressure, Bernoulli flow with turbulence, and a tracheal tube with a partly closed
// upper end, solved in the time domain at 4 x 32 kHz. Phrases, rhythm and room come from hencall2.js.
//
//   henVoice(anatomy, { type, seed, room }) -> Float32Array, mono, 32 kHz; anatomy: see BASE below, or anatomyOf(number) for another hen
//
// SI units. L: from the literature. A: assumed. The "fitted" values were found by an automatic search that compares rendered notes with
// recordings; they make the sound match and are not measurements of hens. Clucks and the long note use TWO settings (CLUCK and LONG):
// no single setting was found that makes both well, although a hen makes both with one organ.
import { HZ, hencall2, makeHen, gauss } from "./hencall2.js";
const OS = 4, FS = HZ * OS, DT = 1 / FS, clip = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), smooth = (x) => { x = clip(x); return x * x * (3 - 2 * x); };
const RHO = 1.12, C = 353;                       // L: air at about 41 degrees C, humid: density kg/m3, speed of sound m/s
export const PHYS = {
  tracheaLength: 0.171,                          // L: 171 mm for a 2.2 kg fowl (Sverdlova et al. 2012, as cited in the study); x hen size
  tracheaRadius: 0.0032,                         // A: lumen radius 3.2 mm (range 2.5-4)
  threshold: 180,                                // A: phonation threshold pressure, Pa (range 100-500)
  restGap: 0.0003,                               // A: opening between the membranes at rest, 0.3 mm
  slitLength: 0.005,                             // A: length of the opening, 5 mm
  // --- fitted (A): see CLUCK and LONG below; the values here are the starting point of the search
  reflClosed: 0.93, reflOpen: 0.72,              // pressure reflection at the upper end of the trachea, beak closed .. open
  wallLoss: 0.3,                                 // loss of high frequencies at each reflection, 0..1
  damping: 0.1,                                  // damping ratio of the membranes; growth rate = damping x (pressure / threshold - 1)
  saturation: 7,                                 // nonlinear loss limiting the swing; smaller = wider swing, harder closure, brighter
  hit: 40,                                       // extra loss while the membranes touch
  asymmetry: 0.86,                               // natural frequency of the second membrane relative to the first
  coupling: 0.015,                               // spring between the membranes, relative to their own stiffness
  hardening: 0.04,                               // stiffening at large swing (pitch rises with pressure)
  backPressure: 0.35,                            // how much the pressure at the bottom of the trachea reduces the drive
  turbulence: 0.25,                              // noise carried by the flow, relative
  beak: 0.1, beakOpen: 0.22,                     // mouth and beak low-pass (coefficient at 32 kHz), closed and added when open
  cluckPressure: 1100, gawkPressure: 2200,       // Pa
  cluckTension: 0.9, gawkTension: 0.85,          // membrane frequency asked, relative to the pitch wanted
  cluckWobble: 0.03, gawkWobble: 0.01,           // slow random change of membrane tension (relative, time constant 8 ms)
  flutter: 0.1,                                  // slow random change of pressure (relative, time constant 12 ms)
  pitchWithPressure: 0.1,                        // tension follows pressure within a note (relative change for full pressure change)
  attack: 0,                                     // s: duration of the soft start of a cluck
  muffled: 1200, clear: 6000,                    // Hz: cut-off of the closed and of the open beak during that start
  throat: 0, throatQ: 2, throatGain: 1,         // throat and mouth cavity: share of the sound that passes through one broad resonance (at hen.throatHz), its Q and gain
  cluckRise: 0.012, cluckFall: 0.02, cluckLength: 0.085,   // s: the pressure gesture of a cluck
};
const ou = (r, tau, step) => { let v = gauss(r); const k = Math.exp(-step / tau), s = Math.sqrt(1 - k * k); return () => (v = v * k + s * gauss(r)); };

/// One note. gesture(t) -> { p: air-sac pressure (Pa), hz: natural frequency asked of the first membrane (Hz), gape: 0..1 }.
export function physNote(dur, hen, gesture, r, P = PHYS) {
  const n = Math.round((dur + 0.03) * HZ), out = new Float32Array(n), L = P.tracheaLength * hen.size * 1.03, N = Math.max(2, Math.round(L / C * FS)), area = Math.PI * P.tracheaRadius ** 2, Z = RHO * C / area;
  const fwd = new Float32Array(N), back = new Float32Array(N); let iw = 0, x1 = 1e-6, v1 = 0, x2 = 1e-6, v2 = 0, lp = 0, nz = 0, acc = 0, prev = 0, o1 = 0, o2 = 0, h1 = 0, h2 = 0;
  const asym = clip(P.asymmetry - 0.08 * (hen.hoarse - 0.2), 0.6, 1), noiseAmount = P.turbulence * (0.7 + 1.5 * hen.hoarse), a0 = P.restGap;
  const kq = P.throat ? 1 / P.throatQ : 0, kg = Math.tan(Math.PI * (P.throatHz ?? hen.throatHz ?? 880) / HZ), kd = 1 / (1 + kg * (kg + kq)); let c1 = 0, c2 = 0;
  for (let k = 0; k < n; k++) {
    const g = gesture(k / HZ), w1 = 2 * Math.PI * g.hz, w2 = w1 * asym, Ps = g.p, rg = P.reflClosed + (P.reflOpen - P.reflClosed) * g.gape;
    for (let j = 0; j < OS; j++) {
      const gap = a0 + x1 + x2, pin = 2 * back[iw]; let U = 0;
      if (gap > 0 && Ps > 0) { const A = P.slitLength * gap, dP = Ps - pin, q = A * A / RHO; U = (dP < 0 ? -1 : 1) * (-Z + Math.sqrt(Z * Z + 2 * Math.abs(dP) / q)) * q;
        nz += ((r() * 2 - 1) - nz) * 0.5; U *= 1 + noiseAmount * nz * smooth(Math.abs(U) / 1.5e-4); }                // turbulence grows with the flow (A: fully developed near 150 ml/s)
      const pt = pin + Z * U, drive = (Ps - P.backPressure * pt) / P.threshold - 1, u1 = x1 / a0, u2 = x2 / a0, kick = 1 + 2.5 * noiseAmount * nz, hit = gap < 0 ? P.hit * -gap / a0 : 0;
      v1 += DT * (-w1 * w1 * x1 * (1 + P.hardening * u1 * u1) + w1 * v1 * 2 * P.damping * (drive * kick - P.saturation * u1 * u1 - hit) + P.coupling * w1 * w1 * (x2 - x1) + w1 * w1 * a0 * hit * 0.05);
      v2 += DT * (-w2 * w2 * x2 * (1 + P.hardening * u2 * u2) + w2 * v2 * 2 * P.damping * (drive * 0.8 / kick - P.saturation * u2 * u2 - hit) + P.coupling * w2 * w2 * (x1 - x2) + w2 * w2 * a0 * hit * 0.05); x1 += DT * v1; x2 += DT * v2;
      if (!(Math.abs(x1) < 1) || !(Math.abs(x2) < 1)) { x1 = x2 = 1e-6; v1 = v2 = 0; }
      const pf = back[iw] + Z * U, top = fwd[iw]; fwd[iw] = pf; lp += (top - lp) * (1 - P.wallLoss * 0.6); back[iw] = rg * lp; if (++iw === N) iw = 0;
      acc += (1 - rg) * top;
    }
    const y = acc / OS; acc = 0; const d = y - prev; prev = y;                                                        // radiation: time derivative of what leaves the glottis
    let e = d; if (kq) { const v3 = d - c2, v1 = kd * (c1 + kg * v3), v2 = c2 + kg * v1; c1 = 2 * v1 - c1; c2 = 2 * v2 - c2; e = d * (1 - P.throat) + P.throat * P.throatGain * kq * v1; }   // throat and mouth cavity: one resonance
    const kf = clip(P.beak + P.beakOpen * g.gape, 0.01, 0.9); o1 += (e - o1) * kf; o2 += (o1 - o2) * kf; h1 += (o2 - h1) * 0.08; h2 += (o2 - h1 - h2) * 0.08; out[k] = o2 - h1 - h2;
  }
  return out;
}

/// Voice for the phrase builder of hencall2.js: the gestures (pressure, tension, gape) of a long note and of a cluck.
export const makeVoice = (P) => function voice(kind, hen, { hz, d = 0.4, strength = 1, soft = 0 } = {}, r) {
  const wobble = ou(r, 0.008, 1 / HZ), flutter = ou(r, 0.012, 1 / HZ);
  if (kind === "gawk") {
    const f0 = (hz ?? hen.gawkHz) * (1 + 0.02 * gauss(r)), at = 0.008 + 0.01 * r(), rel = 0.03 + 0.03 * r(), p0 = P.gawkPressure * (0.8 + 0.4 * r()), drift = 0.02 * gauss(r), bright = clip(hen.bright + 0.12 * gauss(r)), sag = 0.2 + 0.25 * r();
    return physNote(d, hen, (t) => { const e = smooth(t / at) * smooth((d - t) / rel) * (0.85 + 0.15 * smooth(t / (0.6 * d))) * (1 - sag * smooth((t - 0.5 * d) / (0.5 * d)));
      return { p: p0 * e * Math.exp(P.flutter * flutter()), hz: P.gawkTension * f0 * (1 + drift * (2 * t / d - 1) + P.gawkWobble * wobble() + P.pitchWithPressure * (e - 1)), gape: (0.45 + 0.55 * bright) * clip(e * 1.3) }; }, r, P);
  }
  // Cluck: the pressure rises to a single peak and falls again, without a plateau, and stays below the long note's pressure.
  const dur = clip(P.cluckLength * Math.exp(0.22 * gauss(r)), 0.03, 0.18), f0 = (hz ?? hen.cluckHz) * (1 + 0.025 * gauss(r)), rise = clip(P.cluckRise * Math.exp(0.3 * gauss(r)), 0.004, 0.7 * dur), p0 = P.cluckPressure * (0.55 + 0.6 * strength) * (0.9 + 0.2 * r()), tilt = 0.06 * gauss(r), gape = (P.cluckGape ?? 0.25) + 0.2 * r() - 0.15 * soft;
  const y = physNote(dur, hen, (t) => { const e = t < rise ? smooth(t / rise) : smooth((dur - t) / (dur - rise));
    return { p: p0 * e * Math.exp(P.flutter * flutter()), hz: P.cluckTension * f0 * (1 + tilt * (t / dur - 0.5) + P.cluckWobble * wobble() + P.pitchWithPressure * (e - 1)), gape: clip(gape * (0.4 + 0.6 * e)) }; }, r, P);
  // the membranes start only some way up the pressure rise: drop the silent lead, so that the note sounds at the time the phrase asks for
  let m = 0, k0 = 0; for (const v of y) m = Math.max(m, Math.abs(v)); while (k0 < y.length - 1 && Math.abs(y[k0]) < 0.03 * m) k0++; const o = y.subarray(Math.max(0, k0 - Math.round(0.004 * HZ)));
  if (P.attack) { let l1 = 0, l2 = 0; for (let i = 0; i < o.length; i++) { const e = smooth(i / (P.attack * HZ)), k = 1 - Math.exp(-2 * Math.PI * (P.muffled + (P.clear - P.muffled) * e) / HZ); l1 += (o[i] * e - l1) * k; l2 += (l1 - l2) * k; o[i] = l2; } }   // the beak opens gradually: a soft and muffled start
  return o;
};
export const CLUCK = { ...PHYS, ...{ reflClosed: 0.5181,  reflOpen: 0.4729,  wallLoss: 0,  damping: 0.04,  saturation: 27.14,  hit: 45.91,  asymmetry: 0.8165,  coupling: 0.02409,  hardening: 0.03392,  backPressure: 0.2678,  turbulence: 0.3814,  beak: 0.02,  beakOpen: 0.3627,  cluckPressure: 2474,  gawkPressure: 2716,  cluckTension: 1.086,  gawkTension: 0.9014,  cluckWobble: 0.03015,  gawkWobble: 0.009864,  flutter: 0.1642,  pitchWithPressure: 0.1104,  cluckRise: 0.02009,  cluckFall: 0.02038,  cluckLength: 0.1102}, ...{ cluckPressure: 1400,  cluckTension: 1.135,  cluckWobble: 0.03914,  cluckRise: 0.06706,  cluckLength: 0.1458,  cluckGape: 0.3256,  flutter: 0.07517,  pitchWithPressure: 0.007795} };
// Low clucks: about 250-340 pulses of air per second, each making the throat ring near 0.9 kHz. Fitted to the low clucks of DE1, US1 and WM2 (pulse rate, spectrum, length, depth of the pulses, attack).
export const CLUCK_LOW = { ...PHYS, restGap: 0.0006, reflClosed: 0.8211, reflOpen: 0.7311, wallLoss: 0.4395, damping: 0.1254, saturation: 19.82, hit: 55.81, asymmetry: 0.9227, coupling: 0.1459, hardening: 0.08404, backPressure: 0.8, turbulence: 0.1951, beak: 0.1104, beakOpen: 0.4462, cluckPressure: 3500, cluckTension: 0.9449, cluckWobble: 0.03084, flutter: 0.1028, pitchWithPressure: 0.01212, cluckRise: 0.03, cluckLength: 0.15, cluckGape: 0.1775, attack: 0.08, muffled: 700, clear: 3000, throat: 0.6519, throatQ: 3.898, throatGain: 3.899 };
const LONG = { ...PHYS, ...{ reflClosed: 0.9257,  reflOpen: 0.7394,  wallLoss: 0.4063,  damping: 0.08091,  saturation: 12,  hit: 47.02,  asymmetry: 0.9107,  coupling: 0.004,  hardening: 0.1884,  backPressure: 0.6764,  turbulence: 0.04601,  beak: 0.02,  beakOpen: 0.3168,  cluckPressure: 2017,  gawkPressure: 1878,  cluckTension: 0.9922,  gawkTension: 0.9869,  cluckWobble: 0.01064,  gawkWobble: 0.01559,  flutter: 0.04364,  pitchWithPressure: 0.2105,  cluckRise: 0.007664,  cluckFall: 0.006077,  cluckLength: 0.06496} };

/// Anatomy: pressure, tension, unequal (difference between the membranes), beak: relative to the fitted values. gap, trachea: mm. d (long push of air), tempo: s.
export const BASE = { pressure: 1, tension: 1, unequal: 1, gap: 0.3, trachea: 176, beak: 1, d: 0.4, tempo: 0.2 };
export function anatomyOf(id) { const h = makeHen(id); return { ...BASE, trachea: 176 * h.size, tension: h.cluckHz / 760, beak: 0.6 + 0.8 * h.bright, unequal: 1 + 1.2 * (h.hoarse - 0.2), tempo: h.tempo, long: h.gawkHz / h.cluckHz }; }
export function henVoice(s, o = {}) {
  const set = (P) => makeVoice({ ...P, tracheaLength: s.trachea / 1000 / 1.03, restGap: s.gap / 1000, cluckPressure: P.cluckPressure * s.pressure, gawkPressure: P.gawkPressure * s.pressure,
    asymmetry: 1 - (1 - P.asymmetry) * s.unequal, beakOpen: P.beakOpen * s.beak, reflOpen: P.reflClosed + (P.reflOpen - P.reflClosed) * s.beak });   // the last two are the same as multiplying the gape
  const short = set(CLUCK), long = set(LONG), hz = 760 * s.tension;
  const hen = { ...makeHen(1), size: 1, hoarse: 0.2, bright: 0.5, cluckHz: hz, gawkHz: hz * (s.long ?? 1.35), tempo: s.tempo };
  return hencall2({ d: s.d, ...o, hen, voice: (kind, ...a) => (kind === "gawk" ? long : short)(kind, ...a) });
}
