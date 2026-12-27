// Puts synth/hencall.js inside web/page.html and writes index.html: one file that also works offline.
import fs from "node:fs";
const synth = fs.readFileSync("synth/hencall.js", "utf8").replace(/^export /gm, "");
fs.writeFileSync("index.html", fs.readFileSync("web/page.html", "utf8").replace("/*SYNTH*/", () => synth));
