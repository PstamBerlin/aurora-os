// "Snowy Village", drawn by code: 1024 x 1536. Upper screen y 0-768, lower screen y 768-1536.
// Evening: the last warm light glows at the horizon behind the village, windows and lamps glow in front.
let seed = 31; const R = () => (seed = (seed * 16807) % 2147483647) / 2147483647, r = (a, b) => a + R() * (b - a);
const f = n => n.toFixed(1); let s = ''; const add = t => { s += t; };
// darker (k below 1) or lighter (k above 1) shade of a hex colour
const shade = (c, k) => '#' + c.slice(1).replace(/../g, h => ('0' + Math.min(255, Math.round(parseInt(h, 16) * k)).toString(16)).slice(-2));
// n-pointed star, outer radius a, inner radius b
const star = (x, y, a, b, col, n = 5) => { let d = ''; for (let i = 0; i < n * 2; i++) { const q = i % 2 ? b : a, t = i / (n * 2) * 6.283 - 1.571; d += `${i ? 'L' : 'M'}${f(x + Math.cos(t) * q)} ${f(y + Math.sin(t) * q)}`; } add(`<path d="${d}Z" fill="${col}"/>`); };
// true when a small thing may stand here: it keeps 20 away from the cuts
const ok = (x, y, m = 20) => [256, 512, 768].every(c => Math.abs(x - c) > m) && [384, 1152].every(c => Math.abs(y - c) > m);
function hills(y, amp, col, k, ph, op = 1) { let d = `M0 1536V${y}`; for (let x = 0; x <= 1024; x += 16) d += `L${x} ${f(y + Math.sin(x / k + ph) * amp + Math.sin(x / k * 2.3 + ph * 2) * amp * .35)}`; add(`<path d="${d}V1536Z" fill="${col}" opacity="${op}"/>`); }
// aurora curtain: 70 thin upright strips, blurred as one group
function curtain(base, id, ph) { let t = ''; for (let i = 0; i < 70; i++) { const x = -20 + i * 15.4; t += `<rect x="${f(x)}" y="${f(base + Math.sin(x / 170 + ph) * 46 + Math.sin(x / 71 + ph) * 15)}" width="18" height="${f(225 + Math.sin(x / 53 + ph) * 75)}" fill="url(#${id})" opacity="${(.6 + Math.sin(x / 37 + ph) * .3).toFixed(2)}"/>`; } add(`<g filter="url(#b)">${t}</g>`); }

add(`<defs><linearGradient id="sky" x2="0" y2="1"><stop offset="0" stop-color="#16306e"/><stop offset=".35" stop-color="#4a4a8c"/><stop offset=".65" stop-color="#b86a9a"/><stop offset=".85" stop-color="#ffb090"/><stop offset="1" stop-color="#ffc7a0"/></linearGradient>
<linearGradient id="au" x2="0" y2="1"><stop offset="0" stop-color="#7affb0" stop-opacity="0"/><stop offset=".45" stop-color="#4ff0c8" stop-opacity=".85"/><stop offset="1" stop-color="#a8ffb0" stop-opacity="0"/></linearGradient>
<radialGradient id="halo"><stop offset="0" stop-color="#ffcf73" stop-opacity=".7"/><stop offset=".4" stop-color="#ff9d5c" stop-opacity=".25"/><stop offset="1" stop-color="#ff8a5c" stop-opacity="0"/></radialGradient>
<linearGradient id="farL" gradientUnits="userSpaceOnUse" x1="0" y1="300" x2="0" y2="700"><stop offset="0" stop-color="#e4ecfa"/><stop offset="1" stop-color="#c4d0ea"/></linearGradient><linearGradient id="farD" gradientUnits="userSpaceOnUse" x1="0" y1="300" x2="0" y2="700"><stop offset="0" stop-color="#bcc8ea"/><stop offset="1" stop-color="#9da8d8"/></linearGradient>
<linearGradient id="nearL" gradientUnits="userSpaceOnUse" x1="0" y1="300" x2="0" y2="700"><stop offset="0" stop-color="#fff6f0"/><stop offset="1" stop-color="#f0d8e0"/></linearGradient><linearGradient id="nearD" gradientUnits="userSpaceOnUse" x1="0" y1="300" x2="0" y2="700"><stop offset="0" stop-color="#d8c8e0"/><stop offset="1" stop-color="#b8a8d0"/></linearGradient>
<radialGradient id="glow"><stop offset="0" stop-color="#ffd0a0" stop-opacity=".7"/><stop offset="1" stop-color="#ffb090" stop-opacity="0"/></radialGradient>
<linearGradient id="snow" x2="0" y2="1"><stop offset="0" stop-color="#e8ecf8"/><stop offset=".5" stop-color="#d0d8f0"/><stop offset="1" stop-color="#a8b4dc"/></linearGradient>
<radialGradient id="ice" cx=".5" cy=".45"><stop offset="0" stop-color="#d8f0ff"/><stop offset=".7" stop-color="#a8d0f0"/><stop offset="1" stop-color="#7fa8dc"/></radialGradient>
<linearGradient id="front" x2="0" y2="1"><stop offset="0" stop-color="#c0cce8"/><stop offset="1" stop-color="#6a78b0"/></linearGradient>
<filter id="b"><feGaussianBlur stdDeviation="7 3"/></filter><filter id="bb"><feGaussianBlur stdDeviation="5"/></filter>
<radialGradient id="vig" cx=".5" cy=".5" r=".75"><stop offset=".55" stop-color="#0c1438" stop-opacity="0"/><stop offset="1" stop-color="#0c1438" stop-opacity=".4"/></radialGradient></defs>`);
add('<rect width="1024" height="660" fill="url(#sky)"/>');
for (let i = 0; i < 70; i++) { const y = r(0, 1) ** 1.5 * 420; add(`<circle cx="${f(r(0, 1024))}" cy="${f(y)}" r="${f(r(.7, 2))}" fill="#fff" opacity="${f(r(.35, .9) * (1 - y / 460))}"/>`); }
for (const [x, y, q] of [[70, 40, 8], [470, 60, 9], [760, 50, 7], [980, 120, 8], [300, 30, 6]]) star(x, y, q, q * .38, '#fff6dc', 4);
curtain(40, 'au', .4);
// mountains: whole ones standing one behind the other, each with a shaded and a lit side
function mountains() {
  for (const [px, py, sl, sr, far] of [[-30, 420, .9, .95, 1], [120, 370, .92, .88, 1], [575, 380, .95, .9, 1], [1010, 380, .98, .9, 1], [700, 450, 1, .9, 1], [340, 300, .82, .86, 0], [820, 350, .86, .84, 0]]) {
    const H = 700 - py, g = far ? 'far' : 'near', R1 = []; for (let k = 0; k <= 6; k++) R1.push([px + (k ? (k % 2 ? 1 : -1) * (5 + k * 2.2) + k * 3 : 0), py + H * k / 6]);
    const ridge = R1.map(p => `${f(p[0])} ${f(p[1])}`).join('L'), L = px - H / sl * .82, Q = px + H / sr * .82;
    add(`<path d="M${f(L)} 700L${px} ${py}L${f(Q)} 700Z" fill="url(#${g}L)"/><path d="M${ridge}L${f(L)} 700Z" fill="url(#${g}D)"/>`);
    const d = far ? 46 : 66, a = px - d / sl * .82, b = px + d / sr * .82, m = [px + 5, py + d * .82], t = far ? 13 : 20;
    add(`<path d="M${px} ${py}L${f(a)} ${f(py + d)}L${f(a + (px - a) * .3)} ${f(py + d - t * .5)}L${f(a + (px - a) * .5)} ${f(py + d + t)}L${f(a + (px - a) * .78)} ${f(py + d - t * .3)}L${f(m[0])} ${f(m[1] + t)}Z" fill="${far ? '#e8eefc' : '#fff8f4'}"/><path d="M${px} ${py}L${f(m[0])} ${f(m[1] + t)}L${f(px + (b - px) * .32)} ${f(py + d - t * .4)}L${f(px + (b - px) * .55)} ${f(py + d + t * .8)}L${f(px + (b - px) * .74)} ${f(py + d - t * .4)}L${f(b)} ${f(py + d)}Z" fill="${far ? '#eef2fc' : '#fffdf8'}"/>`); } }
mountains();
// pale far trees on the lowest slopes
for (let i = 0; i < 26; i++) { const x = r(0, 1024), y = r(548, 586); add(`<path d="M${f(x)} ${f(y - 16)}L${f(x - 7)} ${f(y + 2)}L${f(x + 7)} ${f(y + 2)}Z" fill="#b8c4e4" opacity=".6"/>`); }
add('<ellipse cx="512" cy="600" rx="620" ry="80" fill="url(#glow)" opacity=".7"/>');
// the cable car: one cable from left to right, three lit cabins
add('<path d="M0 205Q512 150 1024 128" fill="none" stroke="#2a2a58" stroke-width="3"/>');
for (const t of [.16, .6, .87]) { const u = 1 - t, x = u * u * 0 + 2 * u * t * 512 + t * t * 1024, y = u * u * 205 + 2 * u * t * 150 + t * t * 128;
  add(`<g transform="translate(${f(x)} ${f(y)})"><rect x="-2" y="0" width="4" height="14" fill="#2a2a58"/><circle cy="20" r="44" fill="url(#halo)" opacity=".8"/><rect x="-24" y="12" width="48" height="50" rx="10" fill="#d94a4a"/><rect x="-24" y="12" width="48" height="9" rx="4" fill="#fff" opacity=".85"/><rect x="-18" y="24" width="14" height="18" rx="3" fill="#ffe27a"/><rect x="4" y="24" width="14" height="18" rx="3" fill="#ffe27a"/><path d="M-18 24H-4M4 24H18" stroke="#a8663f" stroke-width="1.2"/><rect x="-20" y="46" width="40" height="5" rx="2" fill="#8a2a3a"/><path d="M-24 52Q0 60 24 52" fill="none" stroke="#fff" stroke-width="4"/></g>`); }
// snow hills, then the back row of houses and trees
hills(596, 20, '#e4d8ec', 150, 1); hills(632, 26, '#dcc8e0', 120, 2.6);
function house(x, y, w, wall, roof) {
  const h = w * .72;
  add(`<g transform="translate(${x} ${y})"><rect x="${w * .2}" y="${-h * 1.5}" width="${w * .14}" height="${h * .5}" fill="${shade(wall, .8)}"/><rect x="${w * .17}" y="${-h * 1.56}" width="${w * .2}" height="${h * .06}" rx="2" fill="#fff"/>`);
  for (let i = 0; i < 3; i++) add(`<circle cx="${f(w * .265 + 10 + i * 10)}" cy="${f(-h * 1.62 - 8 - i * 8)}" r="${4 + i * 3}" fill="#e8e0f0" opacity="${[.5, .35, .22][i]}"/>`);
  add(`<rect x="${-w / 2}" y="${-h}" width="${w}" height="${h}" rx="4" fill="${wall}"/><path d="M${-w / 2} ${-h * .33}H${w / 2}M${-w / 2} ${-h * .66}H${w / 2}" stroke="${shade(wall, .8)}" stroke-width="1.5" opacity=".7"/><rect x="${w * .18}" y="${-h}" width="${w * .32}" height="${h}" fill="#1a1030" opacity=".18"/>`);
  add(`<path d="M${-w * .7} ${-h * .92}L0 ${-h * 1.78}L${w * .7} ${-h * .92}Z" fill="#f4f8ff" stroke="#f4f8ff" stroke-width="8" stroke-linejoin="round"/><path d="M${-w * .62} ${-h * .96}L0 ${-h * 1.5}L${w * .62} ${-h * .96}Z" fill="${roof}"/>`);
  add(`<path d="M${-w * .62} ${-h * .98}Q${-w * .3} ${-h * .9} 0 ${-h * .96}Q${w * .3} ${-h * .9} ${w * .62} ${-h * .98}" fill="none" stroke="#f4f8ff" stroke-width="7" stroke-linecap="round"/>`);
  for (const q of [-.27, .27]) add(`<circle cx="${q * w}" cy="${-h * .5}" r="${w * .36}" fill="url(#halo)" opacity=".8"/><rect x="${q * w - w * .11}" y="${-h * .68}" width="${w * .22}" height="${h * .36}" rx="${w * .05}" fill="#ffd982"/><path d="M${q * w - w * .11} ${-h * .5}H${q * w + w * .11}M${q * w} ${-h * .68}V${-h * .32}" stroke="#a8663f" stroke-width="2"/><rect x="${q * w - w * .13}" y="${-h * .32}" width="${w * .26}" height="${h * .05}" rx="2" fill="#fff"/>`);
  add(`<path d="M${-w * .1} ${-h * .5}V${-h * .18}Q0 ${-h * .1} ${w * .1} ${-h * .18}V0H${-w * .1}Z" fill="#4a2f1e"/><circle cx="${w * .055}" cy="${-h * .22}" r="${f(w * .02)}" fill="#ffd36e"/><path d="M${-w * .75} 0Q${-w * .3} ${-h * .22} ${w * .1} ${-h * .06}Q${w * .4} ${-h * .28} ${w * .78} 0Z" fill="#eef4ff"/></g>`);
}
// a fir tree: three dark tiers with the lit side towards the right and snow on every tier
function fir(x, y, h, dark, light) { add(`<rect x="${f(x - h * .05)}" y="${f(y - h * .2)}" width="${f(h * .1)}" height="${f(h * .2)}" fill="#3a2416"/>`);
  for (const [k, w] of [[0, .5], [1, .37], [2, .24]]) { const ty = y - h * (.36 + k * .3), by = y - h * (.04 + k * .3); add(`<path d="M${x} ${f(ty)}L${f(x - h * w)} ${f(by)}L${f(x + h * w)} ${f(by)}Z" fill="${dark}"/><path d="M${x} ${f(ty)}L${f(x + h * w)} ${f(by)}L${x} ${f(by)}Z" fill="${light}" opacity=".6"/><path d="M${f(x - h * w)} ${f(by)}Q${x} ${f(by - h * .09)} ${f(x + h * w)} ${f(by)}" fill="none" stroke="#f4f8ff" stroke-width="${f(h * .055)}" stroke-linecap="round"/>`); }
  add(`<circle cx="${x}" cy="${f(y - h * .97)}" r="${f(h * .05)}" fill="#fff"/>`); }
function wire(x1, y1, x2, y2) { const cx = (x1 + x2) / 2, cy = Math.max(y1, y2) + 50; add(`<path d="M${x1} ${y1}Q${cx} ${cy} ${x2} ${y2}" fill="none" stroke="#2b1a45" stroke-width="2.5"/>`); for (let i = 0; i < 6; i++) { const t = .13 + i * .148, u = 1 - t, px = u * u * x1 + 2 * u * t * cx + t * t * x2, py = u * u * y1 + 2 * u * t * cy + t * t * y2 + 6, c = ['#ffd36e', '#ff9ec4', '#8fe6ff', '#a6f08a'][i % 4]; add(`<circle cx="${f(px)}" cy="${f(py)}" r="17" fill="${c}" opacity=".2"/><circle cx="${f(px)}" cy="${f(py)}" r="10" fill="${c}" opacity=".3"/><ellipse cx="${f(px)}" cy="${f(py)}" rx="4.8" ry="6" fill="${c}"/><circle cx="${f(px - 1.4)}" cy="${f(py - 2)}" r="1.5" fill="#fff"/>`); } }
const up = [[90, 735, 90, '#8a5a3c', '#4a2f24'], [215, 752, 76, '#a06a48', '#3a2a2a'], [340, 738, 88, '#7a4a34', '#4a2f24'], [690, 738, 88, '#96604a', '#3a2a2a'], [815, 752, 76, '#b07a50', '#4a2f24'], [935, 735, 90, '#8a5a3c', '#3a2a2a']];
for (const [x, y, w, a, b] of up) house(x, y, w, a, b);
fir(160, 760, 130, '#1f4a3a', '#2f6a4a'); fir(640, 760, 120, '#1f4a3a', '#2f6a4a'); fir(1012, 770, 110, '#1f4a3a', '#2f6a4a');
wire(150, 690, 310, 692); wire(715, 692, 870, 690); wire(470, 660, 380, 700); wire(554, 660, 640, 700);
// the clock tower in the centre, standing through both screens
function tower() {
  add('<rect x="458" y="990" width="108" height="22" rx="4" fill="#6a5a9c"/><rect x="468" y="620" width="88" height="380" fill="#8a7cc0"/><rect x="524" y="620" width="32" height="380" fill="#5a4e8a" opacity=".5"/><path d="M468 640H556M468 900H556" stroke="#6a5a9c" stroke-width="3"/>');
  for (const [x, y] of [[492, 830], [532, 900], [492, 960]]) add(`<circle cx="${x}" cy="${y}" r="26" fill="url(#halo)"/><path d="M${x - 7} ${y + 12}V${y - 4}A7 7 0 0 1 ${x + 7} ${y - 4}V${y + 12}Z" fill="#ffe27a"/><path d="M${x} ${y - 8}V${y + 12}" stroke="#a8663f" stroke-width="1.5"/>`);
  add('<path d="M494 1012V960A18 18 0 0 1 530 960V1012Z" fill="#3a2a4a"/><circle cx="523" cy="988" r="2.5" fill="#ffd36e"/>');
  add('<rect x="462" y="760" width="100" height="14" rx="3" fill="#6a5a9c"/><rect x="462" y="760" width="100" height="5" rx="2" fill="#a89ad8"/><rect x="474" y="676" width="76" height="84" rx="4" fill="#9a8cd0"/><rect x="474" y="676" width="76" height="84" rx="4" fill="none" stroke="#6a5a9c" stroke-width="3"/>');
  add('<circle cx="512" cy="700" r="62" fill="url(#halo)"/><circle cx="512" cy="700" r="36" fill="#e09420"/><circle cx="512" cy="700" r="31" fill="#fff4dc"/><circle cx="512" cy="700" r="31" fill="none" stroke="#fff" stroke-width="2"/>');
  for (let i = 0; i < 12; i++) { const a = i / 12 * 6.283; add(`<line x1="${f(512 + Math.cos(a) * 26)}" y1="${f(700 + Math.sin(a) * 26)}" x2="${f(512 + Math.cos(a) * 29)}" y2="${f(700 + Math.sin(a) * 29)}" stroke="#4a3a5a" stroke-width="${i % 3 ? 1.5 : 3}"/>`); }
  add('<path d="M512 700L512 680M512 700L498 708" stroke="#2a1a3a" stroke-width="3.5" stroke-linecap="round"/><circle cx="512" cy="700" r="2.5" fill="#2a1a3a"/>');
  add('<rect x="476" y="566" width="72" height="64" fill="#8a7cc0"/><path d="M496 630V600A16 16 0 0 1 528 600V630Z" fill="#2a1a3a"/><path d="M512 586A12 12 0 0 1 512 610Z" fill="#ffd36e"/><path d="M500 612Q512 618 524 612" stroke="#ffd36e" stroke-width="4" fill="none"/>');
  add('<path d="M458 572L512 462L566 572Z" fill="#f4f8ff" stroke="#f4f8ff" stroke-width="8" stroke-linejoin="round"/><path d="M468 574L512 490L556 574Z" fill="#4a2f5a"/><path d="M470 576Q512 566 554 576" fill="none" stroke="#f4f8ff" stroke-width="7" stroke-linecap="round"/><circle cx="512" cy="458" r="16" fill="url(#halo)"/><path d="M512 458V440" stroke="#ffd36e" stroke-width="3"/><circle cx="512" cy="438" r="4" fill="#ffe27a"/>');
  add('<path d="M450 1012Q480 990 520 1006Q560 992 576 1012Z" fill="#eef4ff"/>');
}
tower();
hills(776, 18, '#c8d0ec', 160, .3);
// the slope between the rows: long dunes with a lit edge, small far trees and a ski track
add('<ellipse cx="512" cy="784" rx="84" ry="13" fill="#eef3ff"/>');
for (const [x, y, w, o] of [[150, 806, 210, .75], [820, 800, 240, .75], [330, 838, 190, .55], [660, 846, 200, .55], [930, 852, 160, .5], [60, 850, 150, .5]]) add(`<path d="M${x - w} ${y + 16}Q${x - w * .3} ${y - 20} ${x + w} ${y + 14}Q${x} ${y + 2} ${x - w} ${y + 16}Z" fill="#fff" opacity="${o}"/><path d="M${x - w} ${y + 16}Q${x} ${y + 2} ${x + w} ${y + 14}Q${x + w * .2} ${y + 34} ${x - w} ${y + 16}Z" fill="#a9b6de" opacity="${o * .55}"/>`);
for (const [x, y, h] of [[36, 822, 34], [62, 830, 44], [196, 824, 36], [222, 816, 28], [398, 832, 34], [622, 826, 32], [806, 830, 42], [836, 820, 30], [986, 834, 40]]) add(`<ellipse cx="${x + 8}" cy="${y}" rx="${h * .5}" ry="4" fill="#8f9ecb" opacity=".5"/><path d="M${x} ${y - h}L${x - h * .34} ${y}H${x + h * .34}Z" fill="#4f7f86"/><path d="M${x} ${y - h}L${x} ${y}H${x + h * .34}Z" fill="#6b9a9c"/><path d="M${x} ${y - h}L${x - h * .17} ${y - h * .5}L${x} ${y - h * .6}L${x + h * .17} ${y - h * .5}Z" fill="#fff"/>`);
add('<path d="M612 790Q760 800 700 830Q650 852 760 862M618 787Q772 797 710 830Q664 850 768 858" fill="none" stroke="#93a2d0" stroke-width="2" opacity=".7"/>');
// the front row of houses and the string of lights between them
const low = [[90, 1030, 96, '#96604a', '#4a2f24'], [290, 1005, 88, '#b07a50', '#3a2a2a'], [730, 1005, 88, '#8a5a3c', '#4a2f24'], [935, 1030, 96, '#a06a48', '#4a2f24']];
for (const [x, y, w, a, b] of low) house(x, y, w, a, b);
fir(380, 1035, 140, '#1a4034', '#2a6046'); fir(650, 1035, 130, '#1a4034', '#2a6046'); fir(14, 1050, 150, '#1a4034', '#2a6046');
wire(140, 960, 245, 950); wire(335, 950, 452, 912); wire(572, 912, 690, 950); wire(775, 950, 885, 960);
hills(1060, 14, '#c0cce8', 170, 1.2);
// a snowy path from the tower door down to the ice, with footprints, and a fence with snow caps
add('<path d="M494 784Q500 900 474 1012Q492 1080 430 1160Q512 1178 594 1160Q532 1080 550 1012Q524 900 530 784Z" fill="#e4eafa"/><path d="M494 784Q500 900 474 1012Q492 1080 430 1160" fill="none" stroke="#aab8de" stroke-width="3" opacity=".7"/>');
// two lamp posts where the strings of lights end, one on each side of the path
for (const x of [452, 572]) add(`<ellipse cx="${x}" cy="1012" rx="16" ry="5" fill="#fff"/><rect x="${x - 3.5}" y="908" width="7" height="104" rx="3" fill="#6a4a3c"/><circle cx="${x}" cy="898" r="34" fill="url(#halo)"/><rect x="${x - 9}" y="886" width="18" height="24" rx="5" fill="#ffe27a" stroke="#4a2f24" stroke-width="2.5"/><path d="M${x - 14} 887L${x} 874L${x + 14} 887Z" fill="#fff"/>`);
for (let i = 0; i < 16; i++) { const y = 806 + i * 22, w = 5 + i * 1.3; add(`<ellipse cx="${f(512 - w)}" cy="${y}" rx="${f(2.5 + i * .2)}" ry="${f(1.6 + i * .11)}" fill="#a8b4d4"/><ellipse cx="${f(512 + w)}" cy="${y + 10}" rx="${f(2.5 + i * .2)}" ry="${f(1.6 + i * .11)}" fill="#a8b4d4"/>`); }
for (let x = 32; x < 1000; x += 64) { if (x > 440 && x < 586) continue; add(`<rect x="${x - 3}" y="866" width="6" height="26" rx="2" fill="#7a5a48"/><rect x="${x - 5}" y="864" width="10" height="5" rx="2" fill="#fff"/>`); }
add('<path d="M0 872H440M590 872H1024" stroke="#8a6a58" stroke-width="4"/><path d="M0 872H440M590 872H1024" stroke="#fff" stroke-width="2" opacity=".8"/><path d="M0 884H440M590 884H1024" stroke="#8a6a58" stroke-width="3"/>');
// the black cat sits on the fence, above the right house
cat(886, 868, 1, 0);
// the frozen pond with skate tracks
add('<ellipse cx="512" cy="1290" rx="478" ry="134" fill="#9fb0d8"/><ellipse cx="512" cy="1286" rx="470" ry="128" fill="url(#ice)"/>');
add('<ellipse cx="512" cy="1286" rx="470" ry="128" fill="none" stroke="#fff" stroke-width="4" opacity=".7"/>');
for (const [cx, cy, a, b, k] of [[420, 1300, 150, 60, 0], [640, 1250, 120, 48, 1], [300, 1250, 110, 44, 2], [560, 1330, 170, 50, 3], [780, 1330, 120, 40, 4]]) add(`<ellipse cx="${cx}" cy="${cy}" rx="${a}" ry="${b}" fill="none" stroke="#fff" stroke-width="2.5" opacity=".55" transform="rotate(${k * 8 - 12} ${cx} ${cy})" stroke-dasharray="${80 + k * 30} ${20 + k * 6}"/>`);
add('<path d="M120 1330Q300 1260 480 1300Q660 1340 900 1270" fill="none" stroke="#fff" stroke-width="2" opacity=".45"/><path d="M160 1220Q360 1290 560 1240Q760 1196 900 1300" fill="none" stroke="#fff" stroke-width="2" opacity=".4"/>');
for (const [x, y] of [[230, 1270], [790, 1270]]) add(`<ellipse cx="${x}" cy="1330" rx="30" ry="70" fill="#ffd982" opacity=".12"/>`);
// a red sledge on the ice
add('<g transform="translate(96 1336)"><ellipse cy="8" rx="52" ry="9" fill="#6a88b8" opacity=".5"/><path d="M-48 6Q-52 -6 -36 -6H40Q52 -6 50 6" fill="none" stroke="#c8d0dc" stroke-width="4" stroke-linecap="round"/><path d="M-34 -6V-30M34 -6V-30" stroke="#8a2a3a" stroke-width="4"/><path d="M-44 -30H44V-16H-44Z" fill="#e0503c"/><path d="M-40 -30H40" stroke="#ff8a7a" stroke-width="3"/><path d="M-44 -34Q0 -46 44 -34Q0 -28 -44 -34Z" fill="#f4f8ff"/><path d="M40 -28Q62 -40 80 -22" fill="none" stroke="#8a5a3c" stroke-width="2.5"/></g>');
// the snowman with a scarf and a bucket
add('<g transform="translate(870 1236)"><ellipse cy="6" rx="62" ry="14" fill="#6a88b8" opacity=".5"/><circle cy="-42" r="42" fill="#f4f8ff"/><path d="M-36 -28A42 42 0 0 0 36 -28" fill="none" stroke="#c8d4ec" stroke-width="5" opacity=".7"/><circle cy="-100" r="30" fill="#f4f8ff"/><circle cx="-10" cy="-110" r="4" fill="#2a1a3a"/><circle cx="10" cy="-110" r="4" fill="#2a1a3a"/><path d="M0 -102L18 -96L0 -94Z" fill="#ff8a3c"/><path d="M-14 -86Q0 -78 14 -86" fill="none" stroke="#2a1a3a" stroke-width="2" stroke-linecap="round"/>'
  + '<path d="M-30 -122Q0 -108 30 -122L30 -112Q0 -98 -30 -112Z" fill="#e0503c"/><rect x="10" y="-112" width="12" height="36" rx="5" fill="#e0503c"/><path d="M-6 -60V-40M-6 -30V-14" stroke="#2a1a3a" stroke-width="2"/>'
  + '<path d="M-38 -62L-78 -96M-76 -94L-88 -84M38 -62L80 -90M78 -88L92 -82" stroke="#4a2f1e" stroke-width="4" stroke-linecap="round"/><path d="M-24 -126L-20 -146H22L26 -126Z" fill="#8a7cc0"/><rect x="-28" y="-128" width="58" height="6" rx="2" fill="#6a5a9c"/><path d="M-24 -146Q0 -152 22 -146" stroke="#f4f8ff" stroke-width="5" fill="none"/></g>');
// the market stall with hot chocolate
add('<g transform="translate(150 1200)"><ellipse cy="6" rx="84" ry="12" fill="#6a88b8" opacity=".4"/><rect x="-74" y="-92" width="6" height="96" fill="#6a4a2a"/><rect x="68" y="-92" width="6" height="96" fill="#6a4a2a"/><path d="M-90 -92Q0 -112 90 -92L78 -58Q0 -76 -78 -58Z" fill="#e0503c"/><path d="M-90 -92Q0 -112 90 -92L84 -78Q0 -98 -84 -78Z" fill="#f4f8ff"/>'
  + '<path d="M-78 -58Q0 -76 78 -58L70 -30Q0 -46 -70 -30Z" fill="#fff" opacity=".9"/><path d="M-70 -30Q0 -46 70 -30L62 -4Q0 -20 -62 -4Z" fill="#e0503c"/><path d="M-62 -4Q0 -20 62 -4" fill="none" stroke="#fff" stroke-width="4"/>'
  + '<rect x="-66" y="-6" width="132" height="14" rx="3" fill="#8a5a3c"/><rect x="-60" y="-34" width="120" height="26" rx="3" fill="#a06a48"/><path d="M-60 -22H60" stroke="#6a4a2a" stroke-width="1.5"/>'
  + '<circle cx="-34" cy="-40" r="34" fill="url(#halo)"/><path d="M-48 -34Q-48 -52 -34 -52Q-20 -52 -20 -34Z" fill="#5a3a5a"/><path d="M-34 -52V-58" stroke="#5a3a5a" stroke-width="3"/><path d="M-40 -58Q-44 -68 -38 -76M-28 -58Q-24 -68 -30 -78" fill="none" stroke="#fff" stroke-width="3" stroke-linecap="round" opacity=".7"/>'
  + '<rect x="0" y="-44" width="16" height="12" rx="2" fill="#fff"/><rect x="14" y="-52" width="16" height="20" rx="2" fill="#ff9ec4"/><rect x="28" y="-46" width="16" height="14" rx="2" fill="#8fe6ff"/><circle cx="52" cy="-38" r="7" fill="#e0a67e"/><circle cx="44" cy="-30" r="6" fill="#c98a5a"/>'
  + '<circle cx="-2" cy="-124" r="20" fill="url(#halo)"/><rect x="-16" y="-130" width="30" height="24" rx="5" fill="#4a2f1e"/><path d="M-8 -124Q-8 -112 2 -112Q12 -112 12 -124Z" fill="#fff"/><path d="M12 -122Q18 -122 16 -116" fill="none" stroke="#fff" stroke-width="2"/><path d="M-1 -112V-92M14 -112V-92" stroke="#2a1a45" stroke-width="1.5"/><path d="M-20 -112Q-2 -104 16 -112" fill="none" stroke="#ffd36e" stroke-width="2"/><circle cx="-10" cy="-110" r="2.5" fill="#ffd36e"/><circle cx="8" cy="-110" r="2.5" fill="#8fe6ff"/></g>');
// two lamps at the edge of the pond
function lamp(x, y, h) { add(`<circle cx="${x}" cy="${y - h}" r="${h * .75}" fill="url(#halo)"/><rect x="${x - 3}" y="${y - h}" width="6" height="${h}" rx="3" fill="#2b1a45"/><circle cx="${x}" cy="${y - h}" r="${h * .14}" fill="#fff0b8"/><ellipse cx="${x}" cy="${y}" rx="${h * .5}" ry="${h * .1}" fill="#ffd982" opacity=".25"/><path d="M${x - 10} ${y}Q${x} ${y - 10} ${x + 10} ${y}" fill="#fff"/>`); }
lamp(230, 1270, 140); lamp(790, 1270, 140);
// the front snow bank with dark fir trees at the edge of the wood, and the fox
add('<path d="M0 1536V1400Q160 1364 330 1404Q520 1440 700 1398Q870 1362 1024 1400V1536Z" fill="url(#front)"/>');
add('<path d="M0 1400Q160 1364 330 1404Q520 1440 700 1398Q870 1362 1024 1400" fill="none" stroke="#fff" stroke-width="6" opacity=".8"/>');
for (const [x, h] of [[1012, 320], [948, 250], [56, 290], [4, 230]]) fir(x, 1536, h, '#14342c', '#205a44');
add('<path d="M60 1420Q110 1396 170 1420Q120 1432 60 1420Z" fill="#eef4ff"/>');
add('<g transform="translate(876 1404)"><ellipse cy="4" rx="44" ry="8" fill="#4a5890" opacity=".5"/><path d="M26 -4Q58 -20 56 -50Q54 -62 44 -54Q40 -36 22 -30Z" fill="#ff8a3c"/><path d="M56 -56Q56 -64 46 -56Q46 -50 50 -48Z" fill="#fff"/><path d="M-26 0Q-40 -30 -20 -50Q0 -66 22 -52Q40 -40 28 -10Q20 0 -10 0Z" fill="#ff8a3c"/><path d="M-4 -12Q10 -36 22 -50Q30 -40 26 -20Q20 0 0 0Z" fill="#fff"/><path d="M-28 0V-22M-14 0V-24M14 0V-22M26 -2V-22" stroke="#4a2a1e" stroke-width="7" stroke-linecap="round"/>'
  + '<circle cx="-26" cy="-54" r="17" fill="#ff8a3c"/><path d="M-38 -62L-40 -84L-24 -70ZM-14 -64L-8 -86L-24 -72Z" fill="#ff8a3c"/><path d="M-36 -66L-37 -78L-28 -70ZM-13 -68L-10 -79L-22 -71Z" fill="#4a2a1e"/><path d="M-40 -54Q-48 -58 -50 -62Q-42 -60 -38 -56Z" fill="#fff"/><circle cx="-22" cy="-58" r="2.2" fill="#2a1a1a"/><circle cx="-34" cy="-58" r="2.2" fill="#2a1a1a"/><circle cx="-22.7" cy="-58.7" r=".8" fill="#fff"/></g>');
// a robin on the snow
add('<g transform="translate(110 1396)"><circle cy="-4" r="34" fill="url(#halo)" opacity=".5"/><ellipse cy="-10" rx="12" ry="9" fill="#8a6a4a"/><ellipse cx="-3" cy="-9" rx="8" ry="6" fill="#ff6f61"/><path d="M6 -14L18 -10L6 -6Z" fill="#5a3a2a"/><circle cx="-7" cy="-16" r="7" fill="#8a6a4a"/><path d="M-12 -14L-22 -12L-12 -10Z" fill="#3a2a1a"/><circle cx="-8" cy="-17" r="1.2" fill="#111"/><path d="M-4 -1V3M4 -1V3" stroke="#3a2a1a" stroke-width="1.5"/><path d="M-12 -2Q0 4 12 -2" fill="#eef4ff"/></g>');
folk(330, 1450, 200, '#7c5cf0', '#3a2130', 1, '#7c5cf0', '#8d5a3c', 0, 'snow', '#7c5cf0', '#ffd36e'); folk(520, 1470, 180, '#ff6f61', '#6b3d22', 0, '#ff6f61', '#f2c3a2', 0, 'snow', '#ff6f61', '#8fe6ff'); folk(690, 1452, 190, '#2fb7e0', '#20182e', 0, '#2fb7e0', '#e0a67e', 2, 'snow', '#2fb7e0', '#ff9ec4');
// falling snow in three sizes: fine dots, middle flakes and big six-armed flakes
for (let i = 0; i < 130; i++) add(`<circle cx="${f(r(0, 1024))}" cy="${f(r(0, 1536))}" r="${f(r(1, 1.7))}" fill="#fff" opacity="${f(r(.5, .95))}"/>`);
for (let i = 0; i < 70; i++) { let x, y; do { x = r(0, 1024); y = r(0, 1536); } while (!ok(x, y, 18)); add(`<circle cx="${f(x)}" cy="${f(y)}" r="${f(r(2.4, 3.6))}" fill="#fff" opacity="${f(r(.7, 1))}"/>`); }
function flake(x, y, q) { let d = ''; for (let i = 0; i < 6; i++) { const a = i / 6 * 6.283; d += `M${f(x)} ${f(y)}L${f(x + Math.cos(a) * q)} ${f(y + Math.sin(a) * q)}M${f(x + Math.cos(a) * q * .6)} ${f(y + Math.sin(a) * q * .6)}L${f(x + Math.cos(a + .9) * q * .3 + Math.cos(a) * q * .6)} ${f(y + Math.sin(a + .9) * q * .3 + Math.sin(a) * q * .6)}`; } add(`<path d="${d}" stroke="#fff" stroke-width="1.8" stroke-linecap="round" opacity=".9"/>`); }
for (let i = 0; i < 24; i++) { let x, y; do { x = r(0, 1024); y = r(0, 1536); } while (!ok(x, y, 24)); flake(x, y, r(6, 9)); }
add('<rect width="1024" height="1536" fill="url(#vig)"/>');

// a child seen from behind. shape: 0 round hair, 1 two plaits, 2 a bun. up: 1 both arms up, 2 left arm up, 3 right arm up
function folk(x, y, h, shirt, hair, up, hat, skin = '#f2c3a2', shape = 0, gear = '', trim = '', sc = '#ffd36e') {
  add(`<g transform="translate(${x} ${y}) scale(${(h / 200).toFixed(3)})"><ellipse cy="2" rx="52" ry="9" fill="#0d0620" opacity=".35"/><rect x="-26" y="-46" width="20" height="46" rx="10" fill="${gear == 'space' ? '#dcdcf5' : '#43358a'}"/><rect x="6" y="-46" width="20" height="46" rx="10" fill="${gear == 'space' ? '#dcdcf5' : '#43358a'}"/>`);
  if (gear == 'dive') add('<path d="M-32 -2H-12L-4 9H-36ZM4 -2H24L34 9H2Z" fill="#ff6f61"/>'); else add(`<rect x="-30" y="-7" width="26" height="10" rx="5" fill="${gear == 'snow' ? '#5a3a2a' : '#e8e0ff'}"/><rect x="4" y="-7" width="26" height="10" rx="5" fill="${gear == 'snow' ? '#5a3a2a' : '#e8e0ff'}"/>`);
  if (up == 1) add(`<path d="M-26 -84L-58 -138M26 -84L58 -138" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/><circle cx="-60" cy="-142" r="11" fill="${skin}"/><circle cx="60" cy="-142" r="11" fill="${skin}"/>`);
  else if (up == 2 || up == 3) { const a = up == 2 ? -1 : 1; add(`<path d="M${a * 26} -84L${a * 46} -50M${-a * 26} -84L${-a * 66} -118" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/><circle cx="${-a * 68}" cy="-120" r="11" fill="${skin}"/>`); }
  else add(`<path d="M-26 -84L-46 -50M26 -84L46 -50" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/>${gear == 'snow' ? `<circle cx="-46" cy="-50" r="10" fill="${trim}"/><circle cx="46" cy="-50" r="10" fill="${trim}"/>` : ''}`);
  add(`<path d="M-34 -34Q-36 -98 0 -98Q36 -98 34 -34Z" fill="${shirt}"/>`);
  if (gear == 'dive') add('<rect x="-17" y="-88" width="34" height="52" rx="14" fill="#c3d2e3"/><rect x="-10" y="-86" width="8" height="48" rx="4" fill="#eef5fb" opacity=".7"/><rect x="-24" y="-70" width="48" height="6" fill="#43358a"/>');
  if (gear == 'space') add(`<rect x="-22" y="-90" width="44" height="56" rx="12" fill="${trim}"/><rect x="-13" y="-84" width="8" height="44" rx="4" fill="#fff" opacity=".35"/><circle cx="74" cy="-50" r="30" fill="#dff6ff" fill-opacity=".2" stroke="#eafcff" stroke-width="3"/><path d="M54 -64A30 30 0 0 1 70 -78" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round"/><circle cx="48" cy="-50" r="9" fill="${skin}"/>`);
  if (gear == 'snow') add(`<path d="M-30 -100Q0 -88 30 -100L32 -82Q0 -70 -32 -82Z" fill="${sc}"/><rect x="8" y="-84" width="16" height="42" rx="6" fill="${sc}"/><path d="M8 -48h16" stroke="${shade(sc, .7)}" stroke-width="2"/>`);
  add(`<circle cx="-50" cy="-138" r="9" fill="${skin}"/><circle cx="50" cy="-138" r="9" fill="${skin}"/><circle cy="-142" r="52" fill="${hair}"/><path d="M-28 -188Q-22 -158 -12 -126M-4 -194Q0 -164 6 -126M20 -186Q24 -156 20 -126" fill="none" stroke="${shade(hair, .6)}" stroke-width="3" stroke-linecap="round" opacity=".8"/><path d="M-16 -94Q0 -84 16 -94" fill="none" stroke="${shade(shirt, 1.5)}" stroke-width="6" stroke-linecap="round"/>`);
  if (gear == 'jungle') add(`<rect x="-21" y="-84" width="42" height="46" rx="10" fill="${trim}"/><rect x="-11" y="-64" width="22" height="17" rx="5" fill="#e0a67e"/><circle cy="-56" r="2.5" fill="#a8663f"/>`);
  if (shape == 1) add(`<path d="M-46 -150Q-56 -116 -50 -86M46 -150Q56 -116 50 -86" fill="none" stroke="${hair}" stroke-width="16" stroke-linecap="round"/><circle cx="-50" cy="-84" r="5" fill="#ffd36e"/><circle cx="50" cy="-84" r="5" fill="#ffd36e"/>`);
  if (shape == 2) add(`<circle cy="-198" r="17" fill="${hair}"/><path d="M-13 -206A17 17 0 0 1 13 -206" fill="none" stroke="${shade(hair, 1.6)}" stroke-width="4" stroke-linecap="round"/>`);
  add(`<path d="M-46 -166A52 52 0 0 1 46 -166" fill="none" stroke="#ffe2a0" stroke-width="5" stroke-linecap="round" opacity=".75"/>`);
  if (gear == 'dive') add('<circle cy="-140" r="70" fill="#dff6ff" fill-opacity=".18" stroke="#eafcff" stroke-width="4"/><path d="M-48 -180A58 58 0 0 1 -6 -206" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" opacity=".85"/><rect x="-34" y="-82" width="68" height="12" rx="6" fill="#9fb3c8"/><rect x="-34" y="-82" width="68" height="5" rx="2.5" fill="#d9e6f2"/>');
  if (gear == 'jungle' && up) add('<path d="M-124 -136H-62L-68 -94H-130Z" fill="#fff3d0" stroke="#d9b37a" stroke-width="2"/><path d="M-116 -120Q-100 -106 -76 -118" fill="none" stroke="#7a9a5a" stroke-width="2" stroke-dasharray="4 3"/><path d="M-82 -112l8 8m0 -8l-8 8" stroke="#e0503c" stroke-width="2.5" stroke-linecap="round"/><circle cx="-114" cy="-110" r="4" fill="#8fd8ff"/>');
  if (hat) add(`<path d="M-50 -162Q-40 -214 6 -210Q44 -204 50 -162Z" fill="${hat}"/><rect x="-54" y="-172" width="108" height="20" rx="10" fill="#fff"/><circle cx="6" cy="-214" r="13" fill="#fff"/>`); add('</g>'); }
// the black cat, sitting. rot turns it whole, bubble gives it a clear helmet
function cat(x, y, k = 1, rot = 0, bubble = 0) { add(`<g transform="translate(${x} ${y}) rotate(${rot}) scale(${k})"><path d="M9 -6Q24 2 21 24Q18 40 27 44" fill="none" stroke="#1c1033" stroke-width="6" stroke-linecap="round"/><path d="M-15 0Q-20 -30 -7 -36H7Q20 -30 15 0Z" fill="#1c1033"/><circle cy="-45" r="14.5" fill="#1c1033"/><path d="M-13 -49L-13 -67L-2 -58ZM13 -49L13 -67L2 -58Z" fill="#1c1033"/><path d="M-15 -5Q-19 -28 -9 -34M-14 -47Q-13 -54 -8 -57" fill="none" stroke="#ffd9a0" stroke-width="2.2" stroke-linecap="round" opacity=".85"/>` + (bubble ? '<circle cy="-48" r="30" fill="#dff6ff" fill-opacity=".18" stroke="#eafcff" stroke-width="2.5"/><path d="M-22 -66A28 28 0 0 1 -4 -75" fill="none" stroke="#fff" stroke-width="3" stroke-linecap="round" opacity=".8"/>' : '') + '</g>'); }

document.body.innerHTML = `<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1536" viewBox="0 0 1024 1536">${s}</svg>`;
