// Writes one synthetic call to a WAV file.
// Usage: node synth/render-call.mjs out.wav [type=cluck] [f=700] [d=1.2] [throat=0] [variant=0]
import fs from "node:fs";
import { hencall, FAMILIES, HZ } from "./hencall.js";
const [, , out, ...rest] = process.argv, o = { type: "cluck", f: 700, d: 1.2, throat: 0, variant: 0 };
for (const a of rest) { const [k, v] = a.split("="); if (!(k in o)) { console.error(`unknown option ${k}`); process.exit(1); } o[k] = k === "type" ? v : Number(v); }
if (!out || !(o.type in FAMILIES) || Object.values(o).some((v) => Number.isNaN(v))) { console.error(`usage: render-call.mjs out.wav [type=${Object.keys(FAMILIES).join("|")}] [f=Hz] [d=s] [throat=0..3] [variant=n]`); process.exit(1); }
const x = hencall(o), b = Buffer.alloc(44 + 2 * x.length);
b.write("RIFF", 0); b.writeUInt32LE(36 + 2 * x.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(HZ, 24); b.writeUInt32LE(2 * HZ, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(2 * x.length, 40);
x.forEach((v, i) => b.writeInt16LE(Math.round(v * 32767), 44 + 2 * i)); fs.writeFileSync(out, b);
