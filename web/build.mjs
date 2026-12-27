// Puts synth/hencall2.js and the comparison recordings inside web/page.html and writes index.html: one file that also works offline.
import fs from "node:fs";
const synth = fs.readFileSync("synth/hencall2.js", "utf8").replace(/^export default .*$/gm, "").replace(/^export /gm, "");
const real = Object.fromEntries(["clucks", "series", "cackle"].map((k) => [k, fs.readFileSync(`web/real/${k}.mp3`).toString("base64")]));
fs.writeFileSync("index.html", fs.readFileSync("web/page.html", "utf8").replace("/*SYNTH*/", () => synth).replace("/*REAL*/", () => JSON.stringify(real)));
