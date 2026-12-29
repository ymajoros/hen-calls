// Writes the two pages of the site.
// index.html: puts the synthesiser (synth/hencall3.js and the two files it uses) and the comparison recordings inside web/page.html and writes index.html: one file that also works offline.
import fs from "node:fs";
const real = Object.fromEntries(["clucks", "series", "cackle"].map((k) => [k, fs.readFileSync(`web/real/${k}.mp3`).toString("base64")]));

// henograph.html: the same with the physical model and the drawings. Each file becomes a function scope, since they share short names.
const scope = (file, gives) => `const { ${gives} } = (() => {\n${fs.readFileSync(file, "utf8").replace(/^import .*$/gm, "").replace(/^export default .*$/gm, "").replace(/^export \{.*$/gm, "").replace(/^export /gm, "")}\nreturn { ${gives} };\n})();\n`;
const synth = scope("synth/hencall2.js", "HZ, hencall2, makeHen, gauss, gawk, seeded") + scope("synth/henphys.js", "BASE, anatomyOf, henVoice, makeVoice, CLUCK, CLUCK_LOW");
fs.writeFileSync("index.html", fs.readFileSync("web/page.html", "utf8").replace("/*SYNTH*/", () => synth + scope("synth/hencall3.js", "hencall3, lowBird")).replace("/*REAL*/", () => JSON.stringify(real)));
const modules = synth + scope("web/henograph.js", "PARTS, hen, syrinx, breath");
fs.writeFileSync("henograph.html", fs.readFileSync("web/henograph.html", "utf8").replace("/*MODULES*/", () => modules).replace("/*REAL*/", () => JSON.stringify({ series: real.series, cackle: real.cackle })));
