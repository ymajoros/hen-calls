// Renders the synthetic calls that are analysed exactly like the recordings.
// Usage: node render.mjs <synth.js> <outdir>. Deterministic: seeded generator instead of Math.random.
import fs from "node:fs";
import path from "node:path";
const [, , synth, out] = process.argv, { hencall, HZ } = await import(path.resolve(synth));
const seeded = (a) => () => { a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const wav = (file, x) => { const b = Buffer.alloc(44 + 4 * x.length); b.write("RIFF", 0); b.writeUInt32LE(36 + 4 * x.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(3, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(HZ, 24); b.writeUInt32LE(4 * HZ, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(32, 34); b.write("data", 36); b.writeUInt32LE(4 * x.length, 40); x.forEach((v, i) => b.writeFloatLE(v, 44 + 4 * i)); fs.writeFileSync(file, b); };
const truth = ["file,t0,duration,kind,throat,f0"];
const r = seeded(2026), parts = [], gap = Math.round(0.35 * HZ); let n = gap;
const add = (kind, o) => { const s = hencall({ ...o, random: r }); parts.push([n, s]); truth.push(["S0", (n / HZ).toFixed(4), (s.length / HZ - 0.02).toFixed(4), kind, o.throat, o.f.toFixed(1)].join()); n += s.length + gap; };
for (let throat = 0; throat < 4; throat++) for (const type of ["cluck", "soft", "hard"]) for (let variant = 0; variant < 5; variant++) add("short", { type, throat, variant, d: 0.5, f: 500 + 500 * r() });
for (let throat = 0; throat < 4; throat++) for (let variant = 0; variant < 10; variant++) add("long", { type: "long", throat, variant, d: 0.4 + 1.4 * r(), f: 500 + 500 * r() });
const x = new Float32Array(n); for (let i = 0; i < n; i++) x[i] = 2e-4 * (r() * 2 - 1); // faint noise floor
for (const [o, s] of parts) s.forEach((v, i) => (x[o + i] += v)); wav(path.join(out, "S0.wav"), x);
// Demonstration excerpts for the figures: the rhythm, pitch and length are imposed, taken from the measurements.
for (const [name, type, throat, variant] of [["a", "cluck", 3, 1], ["b", "soft", 0, 0]]) {
  const r = seeded(7), a = new Float32Array(HZ * 1.8), b = new Float32Array(HZ * 2.9); for (const x of [a, b]) for (let i = 0; i < x.length; i++) x[i] = 2e-4 * (r() * 2 - 1);
  for (let k = 0; k < 7; k++) hencall({ type, f: 700 + 40 * (r() * 2 - 1), d: 0.5, throat: 0, variant: k, random: r }).forEach((v, i) => (a[Math.round((0.08 + 0.212 * k) * HZ) + i] += v));
  hencall({ type: "long", f: 700, d: 2.4, throat, variant, random: r }).forEach((v, i) => (b[Math.round(0.12 * HZ) + i] += v));
  wav(path.join(out, `demo_short_${name}.wav`), a); wav(path.join(out, `demo_long_${name}.wav`), b);
}
fs.writeFileSync(path.join(out, "synthetic_truth.csv"), truth.join("\n") + "\n");
