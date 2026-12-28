// hencall2.js - hen-call synthesiser, second version. Plain JavaScript, no dependency, no recorded sound.
// Runs in a browser and in Node. Deterministic for a given seed.
//
//   hencall2({ type, seed, hen, n, d, room, ambience, voice }) -> Float32Array, mono, 32 kHz, peak <= 0.9
//     type      "clucks"  separate clucks, about 0.6 s apart
//               "series"  a clucking bout, about five notes per second, irregular
//               "cackle"  bu-bu-bu-GAWK, twice
//               "cluck" | "gawk"  one dry note (no room), for inspection
//     seed      integer; same seed, same samples
//     hen       integer: which bird (pitch, size, brightness, hoarseness, tempo are drawn together from it); default: from seed
//     n         number of clucks; d: duration of the gawk (s)
//     room      0..1 amount of small-room reflections (default 0.5; 0 = dry)
//     ambience  level of the faint background noise re peak, in dB (default -52; -Infinity = none)
//     gawkStyle "half" (default), "edges", "both", "plain", "smooth": roughness of the long note, see gawk()
//     pause     [least, random part] of the extra pause between separate clucks (s); gawkLevel: level of the long note
//     voice     optional replacement note generator: (kind, hen, opts, rnd) -> Float32Array
//
// All constants marked [ESC] were set from measurements of well-identified hen clips (ESC-50 class "hen", used for
// measuring only: no sample, excerpt or frame-by-frame contour of them is in this file).
export const HZ = 32000;
const TAU = 2 * Math.PI, clip = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x)), smooth = (x) => { x = clip(x); return x * x * (3 - 2 * x); };
export const seeded = (a) => () => { a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
export const gauss = (r) => Math.sqrt(-2 * Math.log(1 - r() + 1e-12)) * Math.cos(TAU * r());
const lognorm = (r, median, cv) => median * Math.exp(cv * gauss(r));
const dB = (x) => 10 ** (x / 20);
/// Two-pole resonator (state-variable, band-pass output with unit gain at the centre frequency).
const resonator = () => { let a = 0, b = 0; return (x, f, Q) => { const g = Math.tan(Math.PI * Math.min(0.45, f / HZ)), k = 1 / Q, d = 1 / (1 + g * (g + k)), v3 = x - b, v1 = d * (a + g * v3), v2 = b + g * v1; a = 2 * v1 - a; b = 2 * v2 - b; return k * v1; }; };
/// Slowly varying random value (Ornstein-Uhlenbeck), unit variance; tau in seconds, called once per sample or per cycle with step dt.
const wander = (r, tau) => { let v = gauss(r); return (dt) => { const k = Math.exp(-dt / tau); v = v * k + Math.sqrt(1 - k * k) * gauss(r); return v; }; };

/// One bird: the properties that stay the same from note to note. Drawn together, so that notes of one phrase belong together.
export function makeHen(id = 1) {
  const r = seeded(0x9e3779b1 ^ (id * 2654435761)), size = clip(1 + 0.07 * gauss(r), 0.86, 1.14);        // [ESC] cluck peaks 650-1050 Hz between clips
  const low = r() < 0.25;                                                                               // [ESC] in some birds the cluck's periodicity is half its spectral peak (430-540 Hz under 860-1080 Hz)
  return {
    id, size,
    f1: 880 / size, f2: 2150 / size, f3: 3250 / size, f4: 4400 / size,                                  // [ESC] bands seen in clucks and gawks: about 0.9, 2.2, 3.2, 4.4 kHz
    cluckHz: (low ? 0.5 : 0.86 + 0.1 * r()) * 880 / size,
    gawkHz: [0.5, 0.5, 1, 1, 0.63, 0.78][Math.floor(r() * 6)] * 1060 / size * (1 + 0.03 * gauss(r)),      // [ESC][open] strongest line of most gawks at 1.0-1.16 kHz, periodicity there or at half of it (500-1160 Hz between birds)
    bright: clip(0.5 + 0.22 * gauss(r)),                                                                // [ESC] gawks from nearly pure (2nd harmonic -25 dB) to rich (harmonics to 6 kHz)
    hoarse: r() < 0.15 ? 0.55 + 0.35 * r() : clip(0.16 + 0.09 * gauss(r), 0.02, 0.4),                    // most birds clear-voiced, a few hoarse. [ESC][open] in the notes recorded with the least background (level 35 dB above it) the periodicity is clear (clarity 0.67-0.95); the lower values of noisier clips are partly the recording's own noise
    beat: 90 + 50 * r(),                                                                                // [ESC] side lines 85-150 Hz from the main line in clucks: a beating or modulation at that rate
    tempo: lognorm(r, 0.218, 0.12),                                                                     // [ESC] median onset interval 217-221 ms; clips range 180-260
  };
}

/// Source: a train of flow pulses, cycle by cycle, with drifting and cycle-to-cycle irregularity, optional alternation of
/// strong and weak cycles (period doubling), and turbulence noise that follows the flow. All arguments are functions of time (s).
function voiceSource(n, r, { hz, level, open, alt, noise, jit, shim, wob = () => 0 }) {
  const s = new Float32Array(n), slowF = wander(r, 0.008), slowA = wander(r, 0.012), bp1 = resonator(), bp2 = resonator();
  let p = r(), cyc = 0, T = 0, A = 1, f = hz(0), oq = 0.6, sA = 0, sF = 0;
  const begin = (t) => { cyc++; sF = slowF(1 / f); sA = slowA(1 / f); const j = jit(t), a = alt(t);
    f = hz(t) * (1 + wob(t) * sF + j * gauss(r)); A = level(t) * Math.exp(shim(t) * (0.7 * sA + 0.7 * gauss(r))) * (cyc % 2 ? 1 : 1 - a); if (cyc % 2 === 0) f *= 1 + 0.035 * a; oq = clip(open(t) * (1 + 0.5 * j * gauss(r)), 0.25, 0.9); };
  begin(0);
  for (let k = 0; k < n; k++) {
    const t = k / HZ; p += f / HZ; if (p >= 1) { p -= 1; begin(t); }
    // flow pulse: rises as a raised cosine over two thirds of the open phase, falls faster (skewed, as with closing membranes)
    const x = p / oq, flow = x >= 1 ? 0 : x < 0.68 ? 0.5 - 0.5 * Math.cos(Math.PI * x / 0.68) : Math.cos(Math.PI / 2 * (x - 0.68) / 0.32);
    const w = r() * 2 - 1, turb = bp1(w, 2400, 0.7) + 0.6 * bp2(w, 900, 1);
    s[k] = A * (flow - 0.45 * oq) + level(t) * noise(t) * turb * (0.35 + flow);
  }
  for (let k = n - 1; k > 0; k--) s[k] -= 0.94 * s[k - 1];   // radiation at the beak: roughly a differentiator
  return s;
}

const makeLowpass = () => { let a = 0, b = 0; return (x, g) => { const k = g / (1 + g); a += (x - a) * k; b += (a - b) * k; return b; }; };
/// Filter: four resonances; gape (0..1) raises the first one and lets more of the upper ones through. [ESC] for centre values.
function tract(s, hen, gape, r, tilt = 0, lift = 0.2) {
  const R = [resonator(), resonator(), resonator(), resonator()], lowpass = makeLowpass(), n = s.length, y = new Float32Array(n), d = [1, 1 + 0.03 * gauss(r), 1 + 0.03 * gauss(r), 1 + 0.03 * gauss(r)];
  for (let k = 0; k < n; k++) { const o = gape(k / HZ), u = s[k];
    y[k] = R[0](u, hen.f1 * (0.9 + lift * o), 5) + dB(-7 + 6 * o + tilt) * R[1](u, hen.f2 * d[1] * (0.96 + 0.08 * o), 7) + dB(-9 + 7 * o + tilt) * R[2](u, hen.f3 * d[2], 9) + dB(-17 + 8 * o + 2.5 * tilt) * R[3](u, hen.f4 * d[3], 10) + 0.015 * u; y[k] = lowpass(y[k], Math.tan(Math.PI * (4200 + 5000 * o) / HZ)); }
  return y;
}

/// A cluck: 40-90 ms, a few tens of irregular cycles with a noisy start. [ESC] duration 52 ms at -10 dB, rise about 28 ms from -20 dB,
/// periodicity only moderately clear (clarity 0.6, against 0.97 for the old synthesiser), pitch nearly level with a slight fall.
export function cluck(hen, { hz = hen.cluckHz, strength = 1, soft = 0 } = {}, r = Math.random) {
  const d = clip(lognorm(r, 0.068, 0.22), 0.04, 0.12), n = Math.round((d + 0.03) * HZ), rise = clip(lognorm(r, 0.024, 0.4), 0.007, 0.04) / d, fallT = clip(lognorm(r, 0.02, 0.3), 0.01, 0.035) / d, slope = -0.5 + 0.7 * gauss(r), f0 = hz * (1 + 0.025 * gauss(r));
  const up = 0.9 + 0.08 * r(), down = 0.9 + 0.09 * r(), top = 0.25 + 0.2 * r(), hoarse = clip(hen.hoarse + 0.1 * gauss(r)), doubled = r() < 0.08 + 0.6 * hoarse ? 0.25 + 0.5 * r() : 0, am = wander(r, 0.006), amDepth = 0.1 + 0.1 * r(), beatHz = hen.beat * (1 + 0.12 * gauss(r)), beat = clip(0.3 + 0.4 * hoarse + 0.2 * gauss(r), 0.05, 0.9), ph = TAU * r(); let a = 0, bp = ph;
  const env = (t) => { const x = t / d; return x >= 1 ? 0 : smooth(x / rise) * smooth((1 - x) / fallT) * Math.exp(slope * (x - 0.5)); };
  const src = voiceSource(n, r, {
    hz: (t) => { const x = t / d; return f0 * (x < top ? up + (1 - up) * smooth(x / top) : 1 - (1 - down) * smooth((x - top) / (1 - top))); },
    level: (t) => strength * env(t), open: (t) => 0.74 - 0.12 * env(t) * strength + 0.1 * soft,
    alt: (t) => doubled * smooth((t / d - 0.15) / 0.2), noise: (t) => (0.025 + 0.2 * hoarse) * (0.55 + 1.6 * Math.exp(-t / 0.012)) * (1 + soft),
    jit: (t) => 0.004 + 0.016 * hoarse + 0.03 * Math.exp(-t / 0.008), shim: () => 0.05 + 0.18 * hoarse, wob: () => 0.07 + 0.09 * hoarse,
  });
  for (let k = 0; k < n; k++) { a = am(1 / HZ); bp += TAU * beatHz * (1 + 0.1 * a) / HZ; src[k] *= Math.exp(amDepth * a) * (1 + beat * Math.cos(bp)) / (1 + beat); }
  const g = 0.25 + 0.2 * r() + 0.25 * (strength - 1) - 0.2 * soft;
  return tract(src, hen, (t) => clip(g * (0.4 + 0.6 * env(t))), r, 4);
}

/// A gawk: the loud note that ends a cackle. [ESC][open] 0.2-0.7 s, starts within about 30 ms with a noisy, bright beginning, then a
/// nearly level pitch (within 1-3 %) with small glides at both ends; level wanders by a few dB; in hoarse birds the sound switches
/// in and out of period doubling. Longer notes (d > 0.7 s) follow what the study measured in recording PL1 (3.ogg): a pure start,
/// then an opening with a pitch fall of about 20 % over 0.4 s and doubling that grows only after about 0.4 s.
/// style: how the note departs from a pure tone without breath noise. "half" = lines at half the spacing (period doubling) through most of
/// the note, as in DE1, DE2 and 3-164216-A; "edges" = irregular cycles in the first 40 ms and the last 60-90 ms, clean middle; "both"; "plain" = neither; "smooth" = no period doubling at all, a clear voice and little breath noise.
export function gawk(hen, { hz = hen.gawkHz, d = 0.3, strength = 1, style = "both" } = {}, r = Math.random) {
  const half = style === "half" || style === "both" ? 1 : 0, edges = style === "edges" || style === "both" ? 1 : 0;
  const n = Math.round((d + 0.04) * HZ), long = smooth((d - 0.6) / 0.3), f0 = hz * (1 + 0.02 * gauss(r)), at = 0.006 + 0.008 * r() + 0.03 * long, rel = 0.022 + 0.02 * r() + 0.05 * long, last = 0.05 + 0.04 * r(), startGlide = 0.1 * gauss(r), endFall = 0.03 + 0.05 * r(), sag = 0.2 + 0.25 * r(), drift = 0.012 * gauss(r), arch = 0.02 * gauss(r);
  const openAt = long * d * (0.25 + 0.25 * r()), fall = long * (0.15 + 0.1 * r()), slow = wander(r, 0.035), hoarse = style === "smooth" ? 0 * gauss(r) : clip(hen.hoarse + 0.08 * gauss(r)), bright = clip(hen.bright + 0.12 * gauss(r)), harsh = (1 - long) * smooth((hoarse - 0.68) / 0.2);   // [ESC] some gawks are harsh throughout: periodicity barely measurable (clarity 0.3-0.6)
  // period doubling comes in episodes; [ESC] seen as lines between the harmonics that come and go within one note
  const ep = []; for (let t = 0.03 + long * (openAt + 0.32) + 0.25 * r(); t < d; t += 0.08 + 0.25 * r()) { if (r() < 0.3 + 0.6 * hoarse) ep.push([t, t + 0.04 + 0.12 * r() + long * 0.3, 0.22 + 0.3 * r() + 0.3 * hoarse]); }
  if (r() < (1 - long) * (0.1 + 0.6 * hoarse + 0.7 * half)) ep.push([0.015 + 0.06 * r(), d, 0.28 + 0.3 * r() + 0.2 * hoarse]);   // [open] in DE2 the doubling lasts the whole note
  if (r() < 0.4) ep.push([d - last * (0.5 + 0.5 * r()), d + 0.05, 0.25 + 0.35 * r()]);   // [ESC][open] the last 60 ms are less regular than the body (clarity 0.95 -> 0.87)
  if (edges) { ep.push([-1, 0.025 + 0.03 * r(), 0.35 + 0.35 * r()]); ep.push([d - last * (0.6 + 0.4 * r()), d + 0.05, 0.35 + 0.35 * r()]); }
  if (style === "smooth") ep.length = 0;
  const rough = (t) => edges * (1 - long) * (Math.exp(-t / 0.025) + ending(t));
  const alt = (t) => { let a = 0; for (const [u, v, w] of ep) a = Math.max(a, w * smooth((t - u) / 0.012) * smooth((v - t) / 0.012)); return a; };
  const lv = new Float32Array(n); { let v = 0; for (let k = 0; k < n; k++) { if (k % 32 === 0) v = slow(32 / HZ); lv[k] = v; } }
  // The end. [ESC][open] The note does not fade as a steady tone: it weakens a little over its second half, then all harmonics stop together within
  // 20-40 ms; what is heard after that is the room. The pitch sags slightly over the last 50-90 ms and never rises there (assumption: pressure falling).
  const ending = (t) => smooth((t - (d - last)) / last), env = (t) => smooth(t / at) ** 1.5 * smooth((d - t) / rel) ** 1.3 * (0.8 + 0.2 * smooth(t / (0.6 * d))) * (1 - sag * smooth((t - 0.5 * d) / (0.5 * d))) * Math.exp((0.42 + 0.14 * half) * lv[Math.min(n - 1, Math.round(t * HZ))] * (1 - 0.7 * ending(t)));
  const opening = (t) => 1 - long * (1 - smooth((t - openAt) / 0.05));
  const src = voiceSource(n, r, {
    hz: (t) => f0 * (1 + startGlide * Math.exp(-t / 0.02) + - endFall * ending(t) + drift * (t / d - 0.5) + arch * (1 - (2 * t / d - 1) ** 2) - fall * smooth((t - openAt) / 0.4) + 0.008 * lv[Math.min(n - 1, Math.round(t * HZ))]),
    level: (t) => strength * env(t), open: (t) => 0.78 - (0.22 + 0.3 * bright) * opening(t),
    alt, noise: (t) => ((style === "smooth" ? 0.03 : 0.085) + 0.3 * hoarse * hoarse + 0.12 * harsh) * (1 + 5 * Math.exp(-t / 0.02)) * (0.3 + 0.7 * opening(t)),
    jit: (t) => 0.003 + 0.009 * hoarse + 0.03 * harsh + 0.05 * Math.exp(-t / 0.012) + 0.006 * ending(t) + 0.018 * rough(t), shim: (t) => 0.05 + 0.1 * hoarse + 0.5 * harsh + 0.12 * ending(t) + 0.3 * rough(t), wob: (t) => 0.007 + 0.004 * hoarse + 0.05 * harsh + 0.04 * Math.exp(-t / 0.02) + 0.012 * ending(t) + 0.03 * rough(t),
  });
  return tract(src, hen, (t) => clip((0.45 + 0.55 * bright) * opening(t) + 0.04 * long), r, -12 * long + (1 - long) * (-6.5 + 6 * bright), 0.34);
}

/// Small room or yard: a few early reflections and a short diffuse tail. [ESC] 80 ms after a cluck the level is 25-30 dB below
/// its peak, not silence; the old synthesiser was completely dry.
export function room(x, amount = 0.5, seed = 1) {
  if (!(amount > 0)) return x; const r = seeded(seed ^ 0x51ed), n = x.length + Math.round(0.5 * HZ), y = new Float32Array(n), wet = new Float32Array(n);
  const taps = []; for (let i = 0; i < 7; i++) taps.push([Math.round((0.004 + 0.045 * r() ** 1.3) * HZ), (r() < 0.5 ? -1 : 1) * 0.5 * (0.35 + 0.65 * r())]);
  for (const [dl, g] of taps) { let lp = 0; const g2 = g * Math.exp(-dl / HZ / 0.03); for (let k = 0; k + dl < n && k < x.length; k++) { lp += (x[k] - lp) * 0.55; wet[k + dl] += g2 * lp; } }
  const combs = [0.0297, 0.0371, 0.0411, 0.0437, 0.0353, 0.0231, 0.0193].map((t) => Math.round(t * (0.85 + 0.3 * r()) * HZ)), rt = 0.12 + 0.16 * amount, late = new Float32Array(n);
  for (const dl of combs) { const buf = new Float32Array(dl), fb = 10 ** (-3 * dl / HZ / rt); let i = 0, lp = 0; for (let k = 0; k < n; k++) { const o = buf[i]; lp += (o - lp) * 0.45; buf[i] = (k < x.length ? x[k] : 0) + fb * lp; late[k] += o; if (++i === dl) i = 0; } }
  for (const dl of [Math.round(0.005 * HZ), Math.round(0.0017 * HZ)]) { const buf = new Float32Array(dl); let i = 0; for (let k = 0; k < n; k++) { const b = buf[i], v = late[k] + 0.5 * b; buf[i] = v; late[k] = b - 0.5 * v; if (++i === dl) i = 0; } }
  const e = 0.5 * amount, l = 0.03 * amount; for (let k = 0; k < n; k++) y[k] = (k < x.length ? x[k] : 0) + e * wet[k] + l * late[k]; return y;
}

/// Phrase builder. Timing, loudness and pitch of successive notes wander together instead of being drawn independently.
export function hencall2({ type = "cackle", seed = 1, hen, n, d, room: amount = 0.5, ambience = -60, hoarse, gawkStyle = "half", pause = [0.35, 0.25], gawkLevel = 1, voice } = {}) {
  const r = seeded(seed), H0 = typeof hen === "object" ? hen : makeHen(hen ?? seed), H = hoarse === undefined ? H0 : { ...H0, hoarse: clip(+hoarse) }, note = voice ?? ((kind, h, o, rr) => (kind === "gawk" ? gawk(h, { ...o, style: gawkStyle }, rr) : cluck(h, o, rr)));
  if (type === "cluck" || type === "gawk") return note(type, H, { d: d ?? 0.3 }, r);
  const parts = []; let t = 0.06;
  const bout = (count, { gap = H.tempo, cv = 0.17, crescendo = 0 }) => { const mood = wander(r, 3), pitch = wander(r, 2); let g = gap * (1 + 0.05 * gauss(r));
    for (let k = 0; k < count; k++) { const x = count > 1 ? k / (count - 1) : 1, m = mood(1), p = pitch(1), strength = clip(0.75 + 0.12 * m + 0.17 * gauss(r) + crescendo * (x - 0.6), 0.35, 1.4);   // [ESC] level steps of 2-3 dB between neighbours
      parts.push([t, note("cluck", H, { hz: H.cluckHz * 2 ** ((0.45 * p + 0.5 * gauss(r) + crescendo * 1.2 * x) / 12), strength, soft: clip(0.3 - 0.3 * m) }, r), dB(-11 + 20 * Math.log10(strength))]);   // [ESC] pitch steps about 0.6 semitone
      g = clip(g * Math.exp(0.04 * gauss(r)), 0.85 * gap, 1.2 * gap); t += clip(lognorm(r, 0.95 * g, cv), 0.11, 0.6) * (r() < 0.05 ? 1.8 : 1); } };   // [ESC] interval CV 0.33, with occasional skipped beats
  if (type === "clucks") for (let k = 0; k < (n ?? 6); k++) { bout(1, {}); t += pause[0] + pause[1] * r(); }
  else if (type === "series") bout(n ?? 14, {});
  else for (let rep = 0; rep < 2; rep++) {   // [ESC] 2-5 clucks growing louder, the last one about 0.11 s before the gawk, which is 9-14 dB louder
    bout(n ?? 3 + Math.floor(3 * r()), { crescendo: 0.35, cv: 0.15 }); t -= H.tempo * (0.35 + 0.2 * r());
    const g = note("gawk", H, { d: (d ?? 0.4) * (0.7 + 0.6 * r()), strength: 1 }, r); parts.push([t, g, gawkLevel]); t += g.length / HZ + 0.1 + 0.25 * r();   // [ESC][open] gawk 8.5-19 dB above its clucks
    if (rep === 0) { bout(1 + Math.floor(3 * r()), { cv: 0.25 }); t += 0.15 * r(); }
  }
  const len = Math.max(...parts.map(([a, s]) => Math.round(a * HZ) + s.length)) + Math.round(0.08 * HZ), dry = new Float32Array(len);
  for (const [a, s, g] of parts) { let m = 1e-9; for (const v of s) m = Math.max(m, Math.abs(v)); const o = Math.round(a * HZ); for (let i = 0; i < s.length; i++) dry[o + i] += s[i] * g / m; }
  const y = room(dry, amount, seed); let m = 1e-9; for (const v of y) m = Math.max(m, Math.abs(v));
  // faint background, low-pass filtered noise: the pauses of a real recording are never digital silence
  const bg = Number.isFinite(ambience) ? dB(ambience) * 2.2 : 0; let b1 = 0, b2 = 0; const out = new Float32Array(y.length), fade = Math.round(0.02 * HZ);
  for (let k = 0; k < y.length; k++) { const w = r() * 2 - 1; b1 += (w - b1) * 0.12; b2 += (w - b2) * 0.6; out[k] = 0.9 * (y[k] / m + bg * (b1 + 0.25 * b2)) / (1 + bg) * Math.min(1, k / fade, (y.length - 1 - k) / fade); }
  return out;
}
export default hencall2;
