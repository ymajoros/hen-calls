// henograph.js - draws the settings of synth/henphys.js on the organs that make the sound (in French: "poulographe").
// view "outside": the hen as one sees her, with only what is visible. view "inside": the same hen cut open. syrinx(): the sound source, enlarged. breath(): pushes of air.
// Schematic, not to scale. Anatomy: Myers 1917, Gaunt & Gaunt 1977 (muscles and membranes), Peek 1975 (expiratory muscles), Riede 2019 (trachea).
const clip = (x) => Math.min(1, Math.max(0, x)), mix = (a, b, x) => a + (b - a) * x, F = (x) => (+x).toFixed(1);
export const NAME = { fr: "Poulographe", en: "Henograph" };
export const PARTS = [
  { k: "pressure", lo: 0.5, hi: 1.8, unit: "%", mul: 100, seen: 1, fr: ["Pression dans les sacs aériens", "Les muscles du ventre serrent plus fort : le long cri monte et devient plus éclatant."], en: ["Air sac pressure", "The belly muscles push harder: the long call gets higher and brighter."] },
  { k: "tension", lo: 0.5, hi: 1.3, unit: "%", mul: 100, seen: 0, fr: ["Tension des membranes", "Plus tendues : plus aigu. Des muscles le long de la trachée les tendent ou les relâchent."], en: ["Membrane tension", "Tighter: higher. Muscles along the trachea tense or relax them."] },
  { k: "unequal", lo: 0, hi: 1.7, unit: "%", mul: 18, seen: 0, fr: ["Différence entre les deux membranes", "Elles ne battent plus ensemble : la voix devient rauque. Hypothèse."], en: ["Difference between the two membranes", "They no longer beat together: the voice gets rough. Hypothesis."] },
  { k: "gap", lo: 0.1, hi: 0.8, unit: "mm", mul: 1, dec: 2, seen: 0, fr: ["Écart entre les membranes", "Plus d'air passe sans vibrer : on entend du souffle. Hypothèse."], en: ["Gap between the membranes", "More air leaks through: a breathy voice. Hypothesis."] },
  { k: "trachea", lo: 130, hi: 220, unit: "mm", mul: 1, seen: 1, fr: ["Longueur de la trachée", "Plus longue : un peu plus grave. L'effet est faible dans la simulation."], en: ["Length of the trachea", "Longer: slightly lower. A small effect in the simulation."] },
  { k: "beak", lo: 0.1, hi: 1.8, unit: "%", mul: 55.6, seen: 1, fr: ["Ouverture du bec", "Plus ouvert : plus éclatant. Mesuré chez des oiseaux chanteurs, pas chez la poule."], en: ["Beak opening", "Wider: brighter. Measured in songbirds, not in hens."] },
  { k: "d", lo: 0.2, hi: 0.7, unit: "s", mul: 1, dec: 2, seen: 1, fr: ["Durée de la longue poussée d'air", "Les sacs se vident plus longtemps : le « dèèèc » dure plus."], en: ["Length of the long push of air", "The sacs empty for longer: a longer final note."] },
  { k: "tempo", lo: 0.14, hi: 0.29, unit: "s", mul: 1, dec: 2, seen: 1, fr: ["Temps entre deux poussées", "Une petite poussée d'air par « cot »."], en: ["Time between two pushes", "One small push of air per cluck."] },
];
const T = { fr: { air: "sacs aériens", lung: "poumon", tr: "trachée", sy: "syrinx", mu: "muscles du ventre", mem: "membranes", up: "tend", down: "relâche", tube: "vers le bec", br: "air des poumons" }, en: { air: "air sacs", lung: "lung", tr: "trachea", sy: "syrinx", mu: "belly muscles", mem: "membranes", up: "tenses", down: "relaxes", tube: "to the beak", br: "air from the lungs" } };
const norm = (s) => Object.fromEntries(PARTS.map((q) => [q.k, clip((s[q.k] - q.lo) / (q.hi - q.lo))]));
const label = (x, y, t, a = "start") => `<text x="${F(x)}" y="${F(y)}" text-anchor="${a}" font-size="19" font-weight="600" fill="#2b120c" stroke="#fff6ea" stroke-width="5" stroke-linejoin="round" paint-order="stroke">${t}</text>`;

export function hen(s, view = "outside", lang = "en", title = "") {
  const v = norm(s), t = T[lang], inside = view === "inside", hx = 420, hy = mix(158, 78, v.trachea), gape = mix(1, 32, v.beak), belly = mix(12, -10, v.pressure);
  const body = `M92 226C130 196 215 176 292 186C340 184 ${hx - 48} ${F(hy + 78)} ${hx - 33} ${F(hy + 2)}A34 33 0 0 1 ${hx + 32} ${F(hy + 6)}C${hx + 24} ${F(hy + 84)} 412 262 388 306C352 ${F(384 + belly)} 206 ${F(396 + belly)} 138 ${F(338 + belly * 0.6)}C104 306 84 262 92 226Z`;
  const skin = inside ? "#f3cfae" : "#b5562f", tail = [[-6, "#3c1a12"], [16, "#5b2817"], [38, "#3c1a12"], [58, "#5b2817"]].map(([a, c]) => `<path d="M8 6C-30 -30 -92 -34 -112 -8C-92 14 -40 26 8 14Z" transform="translate(112 236) rotate(${a})" fill="${inside ? "#e3b693" : c}"/>`).join("");
  const legs = [[214, "#c98a1c"], [262, "#e9a92c"]].map(([x, c]) => `<path d="M${x} 360L${x + 4} 398L${x - 4} 440m-22 6l22 -6l30 6m-30 -6l10 9" fill="none" stroke="${c}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>`).join("");
  const mx = hx + 24, my = hy + 6, beak = `<path d="M0 -1C16 2 26 4 32 9C18 13 8 12 -2 10Z" transform="translate(${mx} ${F(my)}) rotate(${F(gape)})" fill="#cf8a1b"/><path d="M-4 2L38 6C32 -8 14 -15 -2 -14Z" transform="translate(${mx} ${F(my)}) rotate(${F(-gape * 0.25)})" fill="#efb03a"/>`;
  const comb = `<path d="M${hx - 27} ${F(hy - 10)}q-10 -32 6 -24q2 -22 18 -8q8 -20 20 -1q16 -8 12 14q8 6 -2 26q-24 -14 -44 -10Z" fill="#d1271f"/><path d="M${hx + 18} ${F(hy + 20)}q18 10 8 32q-18 4 -18 -22Z" fill="#d1271f"/>`;
  const face = `<path d="M${hx} ${F(hy - 12)}q22 -6 28 10q-2 20 -20 20q-20 -8 -8 -30Z" fill="#df5a44"/><circle cx="${hx + 11}" cy="${F(hy - 3)}" r="7" fill="#f2a51f"/><circle cx="${hx + 12}" cy="${F(hy - 3)}" r="3.8" fill="#160a06"/>`;
  let mid;
  if (!inside) {
    const row = (x0, y0, n, dx, dy, r, c) => Array.from({ length: n }, (_, i) => `<path d="M${F(x0 + i * dx)} ${F(y0 + i * dy)}q${r} ${F(r * 0.9)} ${F(-r * 0.2)} ${F(r * 1.5)}" fill="none" stroke="${c}" stroke-width="3" stroke-linecap="round"/>`).join("");
    const nk = [0.12, 0.3, 0.48, 0.66, 0.84].map((q) => [-14, 2, 18].map((o) => { const x = mix(hx - 6, 348, q ** 1.4) + o * (1 + q * 0.8), y = mix(hy + 34, 236, q); return `<path d="M${F(x)} ${F(y)}q-3 14 -10 22" fill="none" stroke="#e09a55" stroke-width="3.5" stroke-linecap="round"/>`; }).join("")).join("");
    mid = `<path d="M352 214C392 250 388 300 352 338C330 356 296 366 268 370C330 330 352 280 352 214Z" fill="#c9703f"/>${row(300, 318, 4, 20, -14, 9, "#a04a27")}${row(172, 344, 5, 28, 4, 9, "#97431f")}${nk}
<path d="M304 226C262 200 176 204 122 250C150 300 236 326 296 296C322 280 322 246 304 226Z" fill="#8a3a1e"/>${[[0, "#6b2a15"], [15, "#7b3319"], [30, "#6b2a15"]].map(([o, c]) => `<path d="M${270 - o} ${262 + o * 0.9}C220 ${262 + o} 160 ${256 + o * 0.7} ${124 + o * 0.7} ${250 + o}C160 ${278 + o * 0.7} 226 ${286 + o * 0.5} ${270 - o} ${262 + o * 0.9}Z" fill="${c}"/>`).join("")}${row(288, 226, 4, -30, 4, 10, "#c9703f")}${row(276, 246, 4, -30, 3, 10, "#c9703f")}`;
  } else {
    const p = v.pressure, out = mix(0.86, 0.5, v.d), sac = (x, y, rx, ry) => { const k = mix(0.84, 1.08, p); return `<ellipse cx="${x}" cy="${y}" rx="${F(rx * k)}" ry="${F(ry * k)}" fill="#8cc7dd" fill-opacity=".85" stroke="#2f7f9e" stroke-width="2.5"/><ellipse cx="${x}" cy="${y}" rx="${F(rx * k * out)}" ry="${F(ry * k * out)}" fill="none" stroke="#2f7f9e" stroke-width="2" stroke-dasharray="4 5"/>`; };
    const tr = `M338 268C372 258 ${hx - 14} ${F(mix(210, 172, v.trachea))} ${hx - 6} ${F(hy + 30)}`, w = mix(7, 20, p), arrow = (x, y, a) => `<path d="M0 0V${F(-mix(8, 24, p))}m-6 7l6 -8l6 8" transform="translate(${x} ${F(y + belly * 0.8)}) rotate(${a})" fill="none" stroke="#a3201b" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>`;
    mid = `${sac(168, 286, 52, 40)}${sac(254, 300, 36, 32)}${sac(336, 288, 32, 27)}<path d="M206 214C240 196 300 200 312 222C300 246 226 250 206 214Z" fill="#e58c8c" stroke="#b4504f" stroke-width="2.5"/>
<path d="M318 230L338 268M300 238L330 268" stroke="#8d5b3b" stroke-width="7" stroke-linecap="round"/><path d="${tr}" fill="none" stroke="#8d5b3b" stroke-width="19"/><path d="${tr}" fill="none" stroke="#fff6ea" stroke-width="14"/><path d="${tr}" fill="none" stroke="#cda47f" stroke-width="14" stroke-dasharray="2.5 7"/>
<path d="M${hx - 6} ${F(hy + 30)}C${hx - 4} ${F(hy + 14)} ${hx + 10} ${F(hy + 12)} ${mx + 8} ${F(my + 4)}" fill="none" stroke="#fff6ea" stroke-width="${F(mix(5, 13, v.beak))}" stroke-linecap="round"/>
<path d="M146 ${F(336 + belly * 0.6)}C206 ${F(382 + belly)} 300 ${F(380 + belly)} 352 ${F(338 + belly * 0.5)}" fill="none" stroke="#c43c32" stroke-width="${F(w)}" stroke-linecap="round"/>${arrow(186, 352, 12)}${arrow(250, 362, 0)}${arrow(312, 354, -14)}
<circle cx="338" cy="270" r="13" fill="#ffd34d" stroke="#7a1712" stroke-width="4"/>`;
  }
  const names = inside ? `${label(258, 176, t.lung, "middle")}<path d="M258 182V206" stroke="#2b120c" stroke-width="2"/>${label(166, 292, t.air, "middle")}${label(hx + 44, (hy + 250) / 2 + 10, t.tr)}<path d="M${hx + 40} ${F((hy + 250) / 2 + 4)}L${hx - 6} ${F((hy + 250) / 2)}" stroke="#2b120c" stroke-width="2"/>${label(424, 318, t.sy)}<path d="M420 311L354 276" stroke="#2b120c" stroke-width="2"/>${label(330, 418, t.mu)}<path d="M326 411L300 ${F(374 + belly)}" stroke="#2b120c" stroke-width="2"/>` : "";
  return `<svg viewBox="0 0 560 460" role="img" aria-label="${title}"><rect width="560" height="460" fill="${inside ? "#e9efe6" : "#cfe6ee"}"/><rect y="432" width="560" height="28" fill="${inside ? "#cdd6bd" : "#8c9b48"}"/>${legs}${tail}<path d="${body}" fill="${skin}" stroke="${inside ? "#8a4a2c" : "#b5562f"}" stroke-width="${inside ? 4 : 1}"/>${comb}${mid}${face}${beak}${names}</svg>`;
}

/// The syrinx seen from the front: air comes from the two bronchi below, pushes between the two membranes and leaves by the trachea.
export function syrinx(s, lang = "en", title = "") {
  const v = norm(s), t = T[lang], g = mix(5, 38, v.gap), sp = mix(38, 14, v.tension), th = mix(17, 6, v.tension), un = v.unequal, up = mix(5, 19, v.tension), dn = mix(19, 5, v.tension);
  const mem = (side, big) => { const X = (x) => F(280 + side * x), h = 44 + big * 16; return `<path d="M${X(62)} ${F(190 - h)}C${X(62 - 4)} ${F(190 - sp)} ${X(g / 2 + th / 2)} ${F(190 - sp)} ${X(g / 2 + th / 2)} 190C${X(g / 2 + th / 2)} ${F(190 + sp)} ${X(62 - 4)} ${F(190 + sp)} ${X(62)} ${F(190 + h)}" fill="#f0a08c" stroke="#b3231b" stroke-width="${F(th * (1 + big * 0.7))}" stroke-linejoin="round" stroke-linecap="round"/>`; };
  const side = (k) => { const X = (x) => F(280 + k * x); return `<path d="M${X(66)} 0V136M${X(66)} 244L${X(140)} 360" stroke="#8d5b3b" stroke-width="12" fill="none" stroke-linecap="round"/><path d="M${X(86)} 0L${X(80)} 128" stroke="#c43c32" stroke-width="${F(up)}" stroke-linecap="round"/><path d="M${X(84)} 150L${X(176)} 196" stroke="#d98a80" stroke-width="${F(dn)}" stroke-linecap="round"/>`; };
  const air = [[-1, 0], [1, 0]].map(([k]) => `<path d="M${280 + k * 74} 336Q${280 + k * 22} 270 280 214" fill="none" stroke="#2f7f9e" stroke-width="${F(mix(3, 9, v.pressure))}" stroke-dasharray="14 9"/>`).join("");
  return `<svg viewBox="0 0 560 360" role="img" aria-label="${title}"><rect width="560" height="360" fill="#fbe7c2"/><path d="M214 0H346V244L420 360H140L214 244Z" fill="#eaf5f8"/>${air}<path d="M280 160V46m-12 14l12 -16l12 16" fill="none" stroke="#2f7f9e" stroke-width="${F(mix(3, 9, v.pressure))}" stroke-linecap="round" stroke-linejoin="round"/><path d="M280 262L322 360H238Z" fill="#cda47f" stroke="#8d5b3b" stroke-width="5" stroke-linejoin="round"/>${side(-1)}${side(1)}${mem(-1, 0)}${mem(1, un)}
${label(388, 66, t.up)}${label(470, 190, t.down)}${label(16, 262, t.mem)}<path d="M120 250L${F(244 - g / 2)} 200" stroke="#2b120c" stroke-width="2"/>${label(16, 34, t.tube)}${label(552, 340, t.br, "end")}</svg>`;
}
/// Pushes of air by the belly muscles during a call: height = pressure, width = duration. 2 s across.
export function breath(s, lang = "en", title = "") {
  const v = norm(s), h = mix(22, 70, v.pressure), S = 270; let x = 14, p = "M0 92H14"; const bump = (w, k) => { p += `L${F(x)} 92C${F(x + w * 0.2)} ${F(92 - h * k * 1.2)} ${F(x + w * 0.8)} ${F(92 - h * k * 1.2)} ${F(x + w)} 92`; };
  for (let i = 0; i < 4; i++) { bump(0.075 * S, 0.7); x += s.tempo * S; } bump(s.d * S, 1);
  return `<svg viewBox="0 0 560 104" role="img" aria-label="${title}"><rect width="560" height="104" fill="#f6d9d2"/><path d="${p}H560" fill="#c43c32" stroke="#8f1f19" stroke-width="3" stroke-linejoin="round"/></svg>`;
}
