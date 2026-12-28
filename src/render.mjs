// Renders the synthetic calls that are analysed exactly like the recordings.
// Usage: node render.mjs <synth.js> <outdir>. Deterministic: every call has its own seed.
import fs from "node:fs";
import path from "node:path";
const [, , synth, out] = process.argv, { hencall3, HZ } = await import(path.resolve(synth));
const seeded = (a) => () => { a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const wav = (file, x) => { const b = Buffer.alloc(44 + 4 * x.length); b.write("RIFF", 0); b.writeUInt32LE(36 + 4 * x.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(3, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(HZ, 24); b.writeUInt32LE(4 * HZ, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(32, 34); b.write("data", 36); b.writeUInt32LE(4 * x.length, 40); x.forEach((v, i) => b.writeFloatLE(v, 44 + 4 * i)); fs.writeFileSync(file, b); };
const truth = ["file,t0,duration,kind,hen"];
const r = seeded(2026), parts = [], gap = Math.round(0.7 * HZ); let n = gap;
const level = (x) => { let m = 0; for (const v of x) m = Math.max(m, Math.abs(v)); return x.map((v) => 0.5 * v / m); };
const add = (kind, hen, s) => { parts.push([n, level(s)]); truth.push(["S0", (n / HZ).toFixed(4), (s.length / HZ).toFixed(4), kind, hen].join()); n += s.length + gap; };
// Clucking of 10 birds, 12 notes each, with the default rhythm and room; 40 single long notes of 40 birds, 0.4 to 1.8 s.
for (let hen = 1; hen <= 10; hen++) add("short", hen, hencall3({ type: "series", hen, seed: hen, n: 12 }));
for (let hen = 1; hen <= 40; hen++) add("long", hen, hencall3({ type: "gawk", hen, seed: 100 + hen, d: 0.4 + 1.4 * r() }));
const x = new Float32Array(n); for (let i = 0; i < n; i++) x[i] = 2e-4 * (r() * 2 - 1); // faint noise floor
for (const [o, s] of parts) s.forEach((v, i) => (x[o + i] += v)); wav(path.join(out, "S0.wav"), x);
// Excerpts for the figures: clucking of two birds, a cackle, and one long note whose length (2.4 s) is imposed.
const demo = (name, seconds, s) => { const a = new Float32Array(HZ * seconds), r = seeded(7); for (let i = 0; i < a.length; i++) a[i] = 2e-4 * (r() * 2 - 1); level(s).forEach((v, i) => { const k = Math.round(0.06 * HZ) + i; if (k < a.length) a[k] += v; }); wav(path.join(out, `demo_${name}.wav`), a); };
demo("short_a", 1.8, hencall3({ type: "series", hen: 7, seed: 1 })); demo("short_b", 1.8, hencall3({ type: "series", hen: 12, seed: 3 }));
demo("long_a", 2.9, hencall3({ type: "cackle", hen: 7, seed: 1 })); demo("long_b", 2.9, hencall3({ type: "gawk", hen: 3, seed: 5, d: 2.4 }));
fs.writeFileSync(path.join(out, "synthetic_truth.csv"), truth.join("\n") + "\n");
