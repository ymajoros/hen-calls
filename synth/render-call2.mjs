// Writes one call of the second synthesiser to a 16-bit WAV file. Usage: node synth/render-call2.mjs out.wav type=cackle hen=7 seed=1
import fs from "node:fs"; import { hencall2, HZ } from "./hencall2.js";
const [out, ...args] = process.argv.slice(2), o = Object.fromEntries(args.map((a) => { const [k, v] = a.split("="); return [k, k === "type" ? v : +v]; }));
if (!out) { console.error("usage: node synth/render-call2.mjs out.wav [type=clucks|series|cackle] [hen=7] [seed=1] [d=0.4] [room=0.5]"); process.exit(1); }
const x = hencall2(o), b = Buffer.alloc(44 + 2 * x.length);
b.write("RIFF", 0); b.writeUInt32LE(36 + 2 * x.length, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(HZ, 24); b.writeUInt32LE(2 * HZ, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(2 * x.length, 40);
x.forEach((v, i) => b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, v)) * 32767), 44 + 2 * i)); fs.writeFileSync(out, b);
