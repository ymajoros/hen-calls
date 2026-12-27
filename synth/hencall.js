// Source-filter synthesiser of chicken calls. No recorded sound, no dependency.
//
// hencall({ type, f, d, throat, variant, random }) returns one call (Float32Array, mono, 32 kHz).
//   type       family of variants, see FAMILIES
//   f          target frequency (Hz)
//   d          duration of long calls (s); short calls have their own
//   throat     0..3, see THROATS (g multiplies the resonances)
//   variant    index of the variant within the family
//   random     generator in [0, 1); pass a seeded one for reproducible output
//
// Variant fields: d duration (s); f pitch, o beak opening, v strength, each as [normalised time, value] points;
// r roughness; onset: when roughness sets in; attack; repeat: delay of a second note (s); trill (Hz); vibrato.
export const HZ = 32000;
const clip = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), smooth = (x) => { x = clip(x); return x * x * (3 - 2 * x); };
export const THROATS = [{ g: 1, rough: 0.35, breath: 0.3, detune: 0.006 }, { g: 1.12, rough: 0.18, breath: 0.2, detune: 0.004 }, { g: 0.88, rough: 0.3, breath: 0.45, detune: 0.008 }, { g: 1.06, rough: 0.6, breath: 0.35, detune: 0.012 }];
const PULSE = [[0, 0], [0.15, 1], [0.6, 0.8], [1, 0]];
const CLUCK = [
  { d: 0.065, f: [[0, 0.8], [0.2, 1.02], [0.7, 1], [1, 0.75]], o: [[0, 0.1], [0.3, 0.6], [1, 0.2]], v: PULSE, attack: 1 },
  { d: 0.05, f: [[0, 0.92], [0.18, 1.02], [0.7, 1], [1, 0.85]], o: [[0, 0.2], [0.25, 0.8], [1, 0.3]], v: PULSE, attack: 1.3 },
  { d: 0.085, f: [[0, 0.72], [0.25, 0.99], [0.7, 1.01], [1, 0.7]], o: [[0, 0.05], [0.4, 0.4], [1, 0.05]], v: PULSE, r: 0.2, attack: 0.7 },
  { d: 0.05, f: [[0, 0.9], [0.2, 1.01], [0.7, 1], [1, 0.8]], o: [[0, 0.2], [0.3, 0.7], [1, 0.2]], v: PULSE, attack: 1, repeat: 0.075 },
  { d: 0.075, f: [[0, 1.1], [0.15, 1.02], [0.75, 0.99], [1, 0.8]], o: [[0, 0.3], [0.3, 0.7], [1, 0.1]], v: PULSE, r: 0.15, attack: 0.9 },
  { d: 0.08, f: [[0, 0.82], [0.2, 1], [0.7, 1.01], [1, 1.22]], o: [[0, 0.1], [0.6, 0.5], [1, 0.7]], v: PULSE, attack: 0.8 },
];
const SOFT = [
  { d: 0.09, f: [[0, 0.78], [0.22, 1.01], [0.7, 0.99], [1, 0.7]], o: [[0, 0.03], [0.35, 0.3], [1, 0.03]], v: PULSE, attack: 0.6 },
  { d: 0.075, f: [[0, 0.88], [0.2, 1.02], [0.7, 1], [1, 0.75]], o: [[0, 0.05], [0.3, 0.45], [1, 0.05]], v: PULSE, r: 0.3, attack: 0.8 },
  { d: 0.12, f: [[0, 0.82], [0.2, 1], [0.75, 1], [1, 0.8]], o: [[0, 0.03], [0.5, 0.2], [1, 0.03]], v: [[0, 0], [0.3, 1], [0.7, 0.8], [1, 0]], r: 0.1, attack: 0.4 },
  { d: 0.06, f: [[0, 0.85], [0.2, 1.01], [0.7, 1], [1, 0.8]], o: [[0, 0.05], [0.3, 0.35], [1, 0.05]], v: PULSE, attack: 0.6, repeat: 0.09 },
];
const HARD = [
  { d: 0.1, f: [[0, 0.8], [0.15, 1.03], [0.7, 1], [1, 0.78]], o: [[0, 0.3], [0.25, 1], [1, 0.5]], v: [[0, 0], [0.12, 0.9], [0.7, 1], [1, 0]], r: 0.2, attack: 1.2 },
  { d: 0.075, f: [[0, 1.12], [0.2, 1.01], [0.75, 1], [1, 0.85]], o: [[0, 0.4], [0.3, 0.9], [1, 0.3]], v: PULSE, r: 0.4, attack: 1.2 },
  { d: 0.14, f: [[0, 0.7], [0.22, 1], [0.75, 1.01], [1, 0.8]], o: [[0, 0.1], [0.35, 1], [1, 0.8]], v: [[0, 0], [0.3, 0.7], [0.85, 1], [1, 0]], r: 0.3, attack: 0.8 },
];
const RISING = [{ d: 0.15, f: [[0, 0.85], [0.25, 0.99], [0.65, 1.01], [1, 1.35]], o: [[0, 0.1], [0.5, 0.4], [1, 0.8]], v: [[0, 0], [0.3, 0.8], [0.8, 1], [1, 0]], attack: 0.5 }, { d: 0.13, f: [[0, 1.2], [0.2, 1], [0.75, 1], [1, 1.15]], o: [[0, 0.4], [0.5, 0.3], [1, 0.6]], v: PULSE, attack: 0.5 }];
const TRILL = [{ d: 0.24, f: [[0, 0.95], [0.3, 1], [0.8, 1], [1, 0.9]], o: [[0, 0.1], [0.4, 0.3], [1, 0.05]], v: [[0, 0], [0.2, 0.8], [0.7, 1], [1, 0]], trill: 21, attack: 0.3 }, { d: 0.28, f: [[0, 0.9], [0.4, 1.01], [0.8, 1], [1, 1.12]], o: [[0, 0.05], [0.6, 0.35], [1, 0.1]], v: [[0, 0], [0.3, 0.6], [0.8, 1], [1, 0]], trill: 25, r: 0.2, attack: 0.3 }];
const LONG = [
  { f: [[0, 0.8], [0.12, 1], [0.3, 1.02], [0.8, 1], [1, 0.9]], o: [[0, 0.1], [0.25, 0.25], [0.36, 1], [1, 0.9]], v: [[0, 0], [0.08, 0.35], [0.28, 0.45], [0.36, 1], [0.96, 0.95], [1, 0]], r: 0.7, onset: 0.36, vibrato: 1, attack: 0.2 },
  { f: [[0, 0.7], [0.1, 0.78], [0.14, 1.02], [0.8, 1], [1, 0.94]], o: [[0, 0.1], [0.12, 0.3], [0.17, 1], [1, 0.8]], v: [[0, 0], [0.05, 0.5], [0.12, 0.5], [0.17, 1], [0.95, 0.9], [1, 0]], r: 0.4, onset: 0.5, vibrato: 1.3, attack: 0.6 },
  { f: [[0, 0.88], [0.1, 1.03], [0.5, 1], [0.85, 0.99], [1, 0.8]], o: [[0, 0.3], [0.1, 0.8], [0.5, 1], [1, 0.4]], v: [[0, 0], [0.08, 0.65], [0.4, 0.9], [0.95, 1], [1, 0]], r: 0.9, onset: 0.15, vibrato: 0.7, attack: 1.2 },
  { f: [[0, 1.12], [0.2, 1.01], [0.6, 1], [0.8, 1.01], [1, 0.96]], o: [[0, 0.2], [0.5, 0.45], [0.62, 1], [1, 1]], v: [[0, 0], [0.1, 0.45], [0.5, 0.6], [0.62, 1], [0.97, 1], [1, 0]], r: 0.6, onset: 0.62, vibrato: 0.9, attack: 0.2 },
];
const MOAN = [{ f: [[0, 0.8], [0.2, 0.99], [0.75, 1.01], [1, 1.25]], o: [[0, 0.05], [0.5, 0.35], [1, 0.5]], v: [[0, 0], [0.15, 0.8], [0.8, 1], [1, 0]], vibrato: 0.8, attack: 0.3 }, { f: [[0, 1.15], [0.15, 1.01], [0.8, 0.99], [1, 0.8]], o: [[0, 0.3], [0.3, 0.45], [1, 0.05]], v: [[0, 0], [0.1, 1], [0.7, 0.8], [1, 0]], r: 0.15, vibrato: 1.1, attack: 0.3 }];
const RUMBLE = [{ f: [[0, 0.75], [0.15, 1], [0.85, 1], [1, 0.8]], o: [[0, 0.03], [0.4, 0.25], [1, 0.03]], v: [[0, 0], [0.12, 1], [0.8, 0.8], [1, 0]], r: 0.25, vibrato: 0.6, attack: 0.3 }, { f: [[0, 0.85], [0.15, 1], [0.85, 1], [1, 0.85]], o: [[0, 0.05], [0.5, 0.35], [1, 0.05]], v: [[0, 0], [0.12, 0.9], [0.85, 1], [1, 0]], r: 0.15, trill: 17, vibrato: 0.4, attack: 0.3 }];
export const FAMILIES = { cluck: CLUCK, soft: SOFT, hard: HARD, rising: RISING, trill: TRILL, moan: MOAN, rumble: RUMBLE, long: LONG };
const curve = (l, x) => { for (let i = 1; i < l.length; i++) if (x <= l[i][0]) return l[i - 1][1] + (l[i][1] - l[i - 1][1]) * smooth((x - l[i - 1][0]) / (l[i][0] - l[i - 1][0])); return l.at(-1)[1]; };
const resonance = (Q) => { let a = 0, b = 0; return (x, f) => { const g = Math.tan(Math.PI * Math.min(0.45, f / HZ)), k = 1 / Q, d = 1 / (1 + g * (g + k)), v3 = x - b, v1 = d * (a + g * v3), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; return k * v1; }; };
export function hencall({ type, f: hertz, d = 0.5, throat = 0, variant = 0, random = Math.random }) {
  const F = FAMILIES[type] ?? CLUCK, C = F[(variant + (throat % 4)) % F.length], G = THROATS[throat % THROATS.length], al = (k) => 1 + (random() * 2 - 1) * k, dur = C.d ? Math.min(C.d * al(0.18), Math.max(0.05, d)) : Math.max(0.22, d), repeat = C.repeat && d > 0.16 ? C.repeat * al(0.12) : 0, n = Math.round((dur + repeat + 0.02) * HZ), s = new Float32Array(n);
  const target = hertz, f = C.f.map(([x, y]) => [x, y > 0.985 && y < 1.045 ? y : y * al(0.06)]), gape = al(0.2), vibRate = 7 * al(0.3), vibDepth = (C.vibrato ?? 0) * 0.02 * al(0.4), detune = 1 + G.detune * al(0.6), trill = (C.trill ?? 0) * al(0.1), P0 = random() * 6.28, onset = (C.onset ?? 0) * al(0.15), rough = clip(G.rough * 0.5 + (C.r ?? 0) * al(0.3));
  const R1 = resonance(1.5), R2 = resonance(2), R3 = resonance(4), Rc = resonance(1.5); let p1 = 0, p2 = random() * 0.3, cycle = 0, jitter = 0, alt = 1, noise = 0, l1 = 0, l2 = 0;
  for (let k = 0; k < n; k++) {
    let t = k / HZ, gain = 1; if (repeat && t >= repeat) { t -= repeat; gain = 1.1; } else if (repeat) gain = 0.75;
    const x = Math.min(1, t / dur), o = clip(curve(C.o, x) * gape), env = gain * curve(C.v, x) * (trill ? 0.15 + 0.85 * Math.max(0, Math.sin(6.283 * trill * t)) ** 0.7 : 1), r = rough * (C.onset ? smooth((x - onset) / 0.06) : 1);
    const vib = vibDepth ? vibDepth * smooth((t - 0.12) / 0.15) * (Math.sin(6.283 * vibRate * t + P0) + 0.5 * Math.sin(6.283 * vibRate * 1.7 * t)) : 0, f0 = target * curve(f, x) * (1 + vib + jitter);
    p1 += f0 / HZ; p2 += (f0 * detune) / HZ; if (p1 >= 1) { p1 -= 1; cycle++; jitter = (random() * 2 - 1) * (0.002 + 0.014 * r); alt = cycle % 2 ? 1 : 1 - 0.6 * r; } if (p2 >= 1) p2 -= 1;
    const q = 0.6 - 0.28 * o * (0.4 + 0.6 * env), pulse = (p) => (p < q ? Math.sin((Math.PI * p) / q) ** 2 : 0) - q / 2, white = random() * 2 - 1; noise += (white - noise) * 0.35;
    const a = 0.65 * pulse(p1) * alt + 0.35 * pulse(p2) * (0.5 + 0.5 * alt), source = env * (a + noise * (0.05 * G.breath + 0.1 * r) * (0.4 + Math.max(0, a))), g = G.g;
    const y = R1(source, (720 + 330 * o) * g) + 0.75 * R2(source, (1150 + 350 * o) * g) + (0.5 + 0.9 * o) * R3(source, 3400 * g) + 0.1 * source + (C.attack ?? 0) * 0.09 * Rc(white * Math.exp(-t / 0.005), 1300 * g);
    const kf = 0.62 + 0.25 * o; l1 += (y - l1) * kf; l2 += (l1 - l2) * 0.85; s[k] = l2;
  }
  let e = 0, m = 0; for (const v of s) { e += v * v; m = Math.max(m, Math.abs(v)); } const k = Math.min(0.2 / (Math.sqrt(e / n) + 1e-9), 0.95 / (m + 1e-9)); for (let j = 0; j < n; j++) s[j] = Math.tanh(s[j] * k * 1.15) * 0.95 * Math.min(1, (n - j) / 120); return s;
}
