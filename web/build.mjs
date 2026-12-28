// Writes the two pages of the site.
// index.html: puts synth/hencall2.js and the comparison recordings inside web/page.html and writes index.html: one file that also works offline.
import fs from "node:fs";
const synth = fs.readFileSync("synth/hencall2.js", "utf8").replace(/^export default .*$/gm, "").replace(/^export /gm, "");
const real = Object.fromEntries(["clucks", "series", "cackle"].map((k) => [k, fs.readFileSync(`web/real/${k}.mp3`).toString("base64")]));
fs.writeFileSync("index.html", fs.readFileSync("web/page.html", "utf8").replace("/*SYNTH*/", () => synth).replace("/*REAL*/", () => JSON.stringify(real)));

// henograph.html: the same with the physical model and the drawings. Each file becomes a function scope, since they share short names.
const scope = (file, gives) => `const { ${gives} } = (() => {\n${fs.readFileSync(file, "utf8").replace(/^import .*$/gm, "").replace(/^export default .*$/gm, "").replace(/^export /gm, "")}\nreturn { ${gives} };\n})();\n`;
const modules = scope("synth/hencall2.js", "HZ, hencall2, makeHen, gauss") + scope("synth/henphys.js", "BASE, anatomyOf, henVoice") + scope("web/henograph.js", "PARTS, hen, syrinx, breath");
fs.writeFileSync("henograph.html", fs.readFileSync("web/henograph.html", "utf8").replace("/*MODULES*/", () => modules).replace("/*REAL*/", () => JSON.stringify({ series: real.series, cackle: real.cackle })));
