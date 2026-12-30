// "Underwater City", drawn by code: 1024 x 1536. Upper screen y 0-768, lower screen y 768-1536.
// Light falls from the bright surface at the top, so upper sides are lit and lower sides are shaded.
let seed = 11; const R = () => (seed = (seed * 16807) % 2147483647) / 2147483647, r = (a, b) => a + R() * (b - a);
const f = n => n.toFixed(1); let s = ''; const add = t => { s += t; };
// darker (k below 1) or lighter (k above 1) shade of a hex colour
const shade = (c, k) => '#' + c.slice(1).replace(/../g, h => ('0' + Math.min(255, Math.round(parseInt(h, 16) * k)).toString(16)).slice(-2));
// n-pointed star, outer radius a, inner radius b
const star = (x, y, a, b, col, n = 5) => { let d = ''; for (let i = 0; i < n * 2; i++) { const q = i % 2 ? b : a, t = i / (n * 2) * 6.283 - 1.571; d += `${i ? 'L' : 'M'}${f(x + Math.cos(t) * q)} ${f(y + Math.sin(t) * q)}`; } add(`<path d="${d}Z" fill="${col}"/>`); };
// true when a small thing may stand here: it keeps 20 away from the cuts
const ok = (x, y, m = 20) => [256, 512, 768].every(c => Math.abs(x - c) > m) && [384, 1152].every(c => Math.abs(y - c) > m);
function hills(y, amp, col, k, ph, op = 1) { let d = `M0 1536V${y}`; for (let x = 0; x <= 1024; x += 16) d += `L${x} ${f(y + Math.sin(x / k + ph) * amp + Math.sin(x / k * 2.3 + ph * 2) * amp * .35)}`; add(`<path d="${d}V1536Z" fill="${col}" opacity="${op}"/>`); }

add(`<defs><linearGradient id="sky" x2="0" y2="1"><stop offset="0" stop-color="#8ff0ff"/><stop offset=".08" stop-color="#7ce4f8"/><stop offset=".25" stop-color="#3f9fe0"/><stop offset=".5" stop-color="#1f5fb6"/><stop offset=".8" stop-color="#0f3a86"/><stop offset="1" stop-color="#0b2a6b"/></linearGradient>
<linearGradient id="deep" x2="0" y2="1"><stop offset="0" stop-color="#04122f" stop-opacity="0"/><stop offset="1" stop-color="#04122f" stop-opacity=".95"/></linearGradient>
<linearGradient id="ray" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="640"><stop offset="0" stop-color="#eaffff" stop-opacity=".6"/><stop offset="1" stop-color="#eaffff" stop-opacity="0"/></linearGradient>
<radialGradient id="halo"><stop offset="0" stop-color="#ffe9a0" stop-opacity=".8"/><stop offset=".4" stop-color="#ffd36e" stop-opacity=".3"/><stop offset="1" stop-color="#ffd36e" stop-opacity="0"/></radialGradient>
<radialGradient id="pink"><stop offset="0" stop-color="#ffb0e4" stop-opacity=".75"/><stop offset=".45" stop-color="#ff8ad0" stop-opacity=".3"/><stop offset="1" stop-color="#ff8ad0" stop-opacity="0"/></radialGradient>
<linearGradient id="glass" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".3"/><stop offset="1" stop-color="#dff4ff" stop-opacity=".06"/></linearGradient>
<linearGradient id="wh" x2="0" y2="1"><stop offset="0" stop-color="#79aee6"/><stop offset=".55" stop-color="#5a8ccc"/><stop offset="1" stop-color="#4472b4"/></linearGradient>
<linearGradient id="sub" x2="0" y2="1"><stop offset="0" stop-color="#ffe27a"/><stop offset=".6" stop-color="#ffc23c"/><stop offset="1" stop-color="#e09420"/></linearGradient>
<linearGradient id="beam" gradientUnits="userSpaceOnUse" x1="746" y1="700" x2="590" y2="700"><stop offset="0" stop-color="#fff6c9" stop-opacity=".75"/><stop offset="1" stop-color="#fff6c9" stop-opacity="0"/></linearGradient>
<linearGradient id="front" x2="0" y2="1"><stop offset="0" stop-color="#10336e"/><stop offset="1" stop-color="#081e48"/></linearGradient>
<radialGradient id="warm"><stop offset="0" stop-color="#ffd36e" stop-opacity=".5"/><stop offset="1" stop-color="#ffd36e" stop-opacity="0"/></radialGradient>
<radialGradient id="vig" cx=".5" cy=".5" r=".75"><stop offset=".55" stop-color="#04122e" stop-opacity="0"/><stop offset="1" stop-color="#04122e" stop-opacity=".4"/></radialGradient>
<filter id="b"><feGaussianBlur stdDeviation="7 3"/></filter><filter id="bb"><feGaussianBlur stdDeviation="5"/></filter></defs>`);
add('<rect width="1024" height="1536" fill="url(#sky)"/>');
// the surface: two light wavy lines
let wv = 'M0 16'; for (let x = 0; x < 1024; x += 32) wv += `Q${x + 16} ${16 + (x / 32 % 2 ? -9 : 9)} ${x + 32} 16`;
add(`<path d="${wv}" fill="none" stroke="#fff" stroke-width="6" opacity=".8" filter="url(#bb)"/>`);
// sun rays falling from the surface, blurred
{ let t = ''; for (let i = 0; i < 8; i++) { const x = -60 + i * 150; t += `<path d="M${x} -10L${x + 64} -10L${x + 64 + 210} 620L${x + 210} 620Z" fill="url(#ray)" opacity="${(.24 + (i % 3) * .07).toFixed(2)}"/>`; } add(`<g filter="url(#b)">${t}</g>`); }
// far and pale: little domes on a far ridge
hills(748, 6, '#3a78c0', 90, .5, .6);
for (const [x, y, q] of [[190, 746, 26], [300, 746, 20], [590, 746, 30], [660, 748, 20], [980, 746, 24]]) add(`<path d="M${x - q} ${y}A${q} ${q} 0 0 1 ${x + q} ${y}Z" fill="#bfe6ff" opacity=".55"/><rect x="${x - 2}" y="${y - q - 8}" width="4" height="8" fill="#bfe6ff"/><circle cx="${x}" cy="${y - q - 10}" r="3" fill="#ffe9a0"/>`);
// marine snow: small pale specks everywhere
for (let i = 0; i < 120; i++) add(`<circle cx="${f(r(0, 1024))}" cy="${f(r(0, 1536))}" r="${f(r(.6, 1.6))}" fill="#dff6ff" opacity="${f(r(.2, .55))}"/>`);
// bubbles behind everything else
for (let i = 0; i < 80; i++) { const q = r(2, 5); let x, y; do { x = r(0, 1024); y = r(0, 1536); } while (!ok(x, y, q + 15)); add(`<circle cx="${f(x)}" cy="${f(y)}" r="${f(q)}" fill="#dff6ff" fill-opacity=".12" stroke="#eafcff" stroke-width="1.2" opacity=".6"/><circle cx="${f(x - q * .35)}" cy="${f(y - q * .4)}" r="${f(q * .25)}" fill="#fff" opacity=".7"/>`); }

// the big friendly whale, head on the left, tail on the right, spouting
add('<g transform="translate(330 300)">'
  + '<path d="M140 -14Q190 -40 222 -66Q214 -30 208 -4Q216 24 224 62Q190 40 140 14Z" fill="#4472b4"/><path d="M150 -16Q190 -36 218 -60" fill="none" stroke="#8fc0ee" stroke-width="5" stroke-linecap="round" opacity=".5"/>'
  + '<path d="M-178 4C-178 -56 -118 -92 -10 -90C80 -88 150 -52 196 -4C150 44 80 84 -10 84C-118 84 -178 56 -178 4Z" fill="url(#wh)"/>'
  + '<path d="M-170 -30C-150 -74 -80 -95 0 -92C80 -90 150 -55 190 -8" fill="none" stroke="#a9d2f7" stroke-width="10" stroke-linecap="round" opacity=".55"/>'
  + '<path d="M-170 30C-120 78 -20 88 60 74C120 64 160 40 190 6C150 50 60 60 -20 56C-100 52 -150 44 -170 30Z" fill="#d8ecf8"/>'
  + '<path d="M-150 48C-100 62 -20 66 50 58M-140 60C-90 74 -10 78 70 62" fill="none" stroke="#9fc0e0" stroke-width="2" opacity=".6"/>'
  + '<path d="M-20 -86Q-30 -122 12 -126Q0 -104 10 -86Z" fill="#4a7abc" opacity=".85"/>'
  + '<path d="M-30 40Q-20 96 40 122Q26 76 22 40Z" fill="#4a7abc"/><path d="M-24 46Q-12 88 30 112" fill="none" stroke="#8fc0ee" stroke-width="3" stroke-linecap="round" opacity=".5"/>'
  + '<g fill="#fff" opacity=".85"><circle cx="7" cy="-124" r="3"/><circle cx="-12" cy="-132" r="2.5"/><circle cx="20" cy="-136" r="2"/></g>'
  + '<path d="M-90 -90Q-96 -124 -108 -140M-90 -90Q-84 -124 -72 -144M-90 -90L-90 -134" fill="none" stroke="#e8fbff" stroke-width="4" stroke-linecap="round" opacity=".8"/>'
  + '<g fill="#e8fbff"><circle cx="-108" cy="-144" r="3"/><circle cx="-72" cy="-148" r="3"/><circle cx="-90" cy="-140" r="2.5"/></g>'
  + '<g fill="#cfe3f7" opacity=".7"><circle cx="-150" cy="-40" r="3"/><circle cx="-138" cy="-52" r="2"/><circle cx="-158" cy="-28" r="2"/></g>'
  + '<circle cx="-128" cy="-14" r="6.5" fill="#fff"/><circle cx="-126.5" cy="-13" r="3.8" fill="#1a2a4a"/><circle cx="-129" cy="-16.5" r="1.6" fill="#fff"/>'
  + '<path d="M-141 -25Q-128 -31 -116 -26" fill="none" stroke="#3a5f9a" stroke-width="2" stroke-linecap="round"/>'
  + '<circle cx="-118" cy="4" r="10" fill="#ffb3c6" opacity=".4"/><path d="M-172 14Q-140 32 -96 30" fill="none" stroke="#3a5f9a" stroke-width="2.5" stroke-linecap="round"/>'
  + '</g>');
// the turtle on the right, flippers out
add('<g transform="translate(860 212) rotate(-8)"><path d="M-40 -18Q-84 -60 -104 -50Q-92 -18 -48 -4Z" fill="#4a9a72"/><path d="M30 20Q72 52 94 44Q80 20 44 8Z" fill="#3f8a64"/><circle cx="-68" cy="4" r="17" fill="#62b585"/><path d="M-80 6L-88 8" stroke="#3f8a64" stroke-width="2"/><circle cx="-74" cy="-1" r="2.6" fill="#173a2a"/><circle cx="-74.8" cy="-1.8" r=".9" fill="#fff"/><path d="M50 0L70 -5L67 7Z" fill="#4a9a72"/><ellipse rx="52" ry="38" fill="#4fa872"/><ellipse cy="-12" rx="40" ry="18" fill="#7fd39a" opacity=".55"/>'
  + '<path d="M-20 -14H20L30 0L20 14H-20L-30 0ZM-20 -14L-48 -9M20 -14L48 -9M-20 14L-48 9M20 14L48 9M-20 -14L-8 -34M20 -14L8 -34M-20 14L-8 34M20 14L8 34" fill="none" stroke="#2f7a4e" stroke-width="2"/></g>');
// a school of 25 small fish, all swimming the same way
function fish(x, y, c, a, k = 1) { add(`<g transform="translate(${f(x)} ${f(y)}) rotate(${f(a)}) scale(${k})"><path d="M7 0L15 -5.5L15 5.5Z" fill="${shade(c, .8)}"/><path d="M-9 0Q0 -6.5 9 0Q0 6.5 -9 0Z" fill="${c}"/><circle cx="-5" cy="-1" r="1.1" fill="#0b2a6b"/></g>`); }
{ let n = 0; while (n < 25) { const x = 650 + r(-95, 95), y = 300 + r(-75, 75) * (1 - Math.abs(x - 650) / 130), a = r(-12, 12); if (!ok(x, y, 22)) continue; fish(x, y, ['#ffb347', '#ffd166', '#ff8a5c'][n % 3], a, r(.8, 1.1)); n++; } }
// far and pale: two small schools seen from a distance
{ let n = 0; while (n < 20) { const cx = n < 12 ? 270 : 830, cy = n < 12 ? 620 : 350, x = cx + r(-70, 70), y = cy + r(-45, 45); if (!ok(x, y, 18)) continue; add(`<g opacity=".5" transform="translate(${f(x)} ${f(y)})"><path d="M-9 0Q0 -6 9 0Q0 6 -9 0Z" fill="#bfe6ff"/><path d="M7 0L15 -5L15 5Z" fill="#bfe6ff"/></g>`); n++; } }
// a manta ray and a small octopus in the middle depth
add('<g transform="translate(430 612)"><path d="M0 0Q-70 -34 -96 10Q-50 22 0 14Q50 22 96 10Q70 -34 0 0Z" fill="#2a5aa8"/><path d="M-4 12Q10 60 34 82" fill="none" stroke="#2a5aa8" stroke-width="3" stroke-linecap="round"/><path d="M-80 -4Q-40 -22 0 -4Q40 -22 80 -4" fill="none" stroke="#7fa8e0" stroke-width="4" stroke-linecap="round" opacity=".6"/><path d="M-14 4Q-8 14 -14 18M14 4Q8 14 14 18" fill="none" stroke="#2a5aa8" stroke-width="6" stroke-linecap="round"/><circle cx="-8" cy="8" r="2" fill="#dff6ff"/><circle cx="8" cy="8" r="2" fill="#dff6ff"/></g>');
add('<g transform="translate(112 640)"><path d="M-22 10q-6 22 8 30q-14 2 -10 14M-8 16q-2 22 10 28q-12 4 -6 14M8 16q2 22 -10 28q12 4 6 14M22 10q6 22 -8 30q14 2 10 14" fill="none" stroke="#e0508a" stroke-width="7" stroke-linecap="round"/><ellipse cy="-4" rx="24" ry="28" fill="#ff6fa5"/><path d="M-10 -22Q-14 -6 -10 8" fill="none" stroke="#ffc0d8" stroke-width="4" stroke-linecap="round" opacity=".6"/><circle cx="-8" cy="2" r="3" fill="#3a1030"/><circle cx="8" cy="2" r="3" fill="#3a1030"/><path d="M-6 14Q0 18 6 14" fill="none" stroke="#3a1030" stroke-width="2" stroke-linecap="round"/></g>');
// jellyfish that glow pink
function jelly(x, y, k) { add(`<g transform="translate(${x} ${y}) scale(${k})"><circle r="72" fill="url(#pink)"/><path d="M-24 8C-34 28 -14 40 -26 62C-32 74 -24 82 -28 92M-9 12C-2 34 -20 46 -10 70C-6 82 -14 92 -10 104M9 12C2 32 20 48 8 68C2 80 12 88 8 98M24 8C32 26 14 40 24 58C30 70 22 76 24 84" fill="none" stroke="#ffa0d8" stroke-width="3" stroke-linecap="round" opacity=".8"/><path d="M-4 12C-14 28 6 36 -4 54M6 12C16 26 -2 38 8 50" fill="none" stroke="#ffd0ee" stroke-width="6" stroke-linecap="round" opacity=".55"/>`
  + '<path d="M-32 0A32 32 0 0 1 32 0Q32 14 22 10Q12 18 0 10Q-12 18 -22 10Q-32 14 -32 0Z" fill="#ffb3e0"/><path d="M-24 -14A26 26 0 0 1 10 -26" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" opacity=".6"/><circle cx="-12" cy="-2" r="3" fill="#fff" opacity=".7"/><circle cx="10" cy="0" r="2.5" fill="#fff" opacity=".7"/></g>'); }
for (const [x, y, k] of [[190, 120, .9], [600, 125, 1], [960, 490, .8], [90, 480, 1.1], [330, 545, .75], [820, 560, .6]]) jelly(x, y, k);

// little house and tree inside a dome
function ihouse(x, y, w, wall, roof) { const h = w * .8; add(`<g transform="translate(${f(x)} ${f(y)})"><rect x="${-w / 2}" y="${-h}" width="${f(w)}" height="${f(h)}" rx="2" fill="${wall}"/><rect x="${w * .12}" y="${-h}" width="${f(w * .38)}" height="${f(h)}" fill="#0b2a6b" opacity=".16"/><circle cx="${-w * .28}" cy="${-h * .55}" r="${f(w * .5)}" fill="url(#halo)"/><rect x="${-w * .4}" y="${-h * .72}" width="${f(w * .24)}" height="${f(h * .34)}" rx="1.5" fill="#ffe27a"/><path d="M${-w * .28} ${-h * .72}V${-h * .38}" stroke="#a8663f" stroke-width="1"/><rect x="${-w * .1}" y="${-h * .45}" width="${f(w * .2)}" height="${f(h * .45)}" rx="2" fill="#8a5a3c"/><path d="M${-w * .64} ${-h * .9}L0 ${-h * 1.55}L${w * .64} ${-h * .9}Z" fill="${roof}"/><path d="M${-w * .64} ${-h * .9}L0 ${-h * 1.55}" stroke="${shade(roof, 1.4)}" stroke-width="2"/></g>`); }
function itree(x, y, h) { add(`<rect x="${f(x - h * .05)}" y="${f(y - h * .4)}" width="${f(h * .1)}" height="${f(h * .4)}" fill="#7a4a2a"/><circle cx="${f(x)}" cy="${f(y - h * .62)}" r="${f(h * .42)}" fill="#2f9a62"/><circle cx="${f(x - h * .14)}" cy="${f(y - h * .7)}" r="${f(h * .3)}" fill="#6ad994"/>`); }
// a glass dome on legs, with houses, trees and yellow windows inside
function dome(x, y, q) {
  const n = Math.max(1, Math.round(q / 36)); for (let k = 0; k < n; k++) { const hx = x + (k - (n - 1) / 2) * (q * 1.25 / n), w = q * r(.3, .4); ihouse(hx, y - 2, w, ['#ffd9a8', '#f7b98a', '#e8d6ff', '#c9e9ff'][k % 4], ['#e8743f', '#c94f5a', '#7a5fb0'][k % 3]); if (k < n - 1) itree(x + (k - (n - 1) / 2 + .5) * (q * 1.25 / n), y - 2, q * r(.3, .4)); }
  add(`<rect x="${f(x - q - 8)}" y="${y - 3}" width="${f(2 * q + 16)}" height="16" rx="8" fill="#6f5aa8"/><rect x="${f(x - q - 8)}" y="${y - 3}" width="${f(2 * q + 16)}" height="5" rx="2.5" fill="#b39ae0"/>`);
  for (const k of [-.62, .62]) { const lx = x + k * q, fy = floor(lx) + 8; add(`<rect x="${f(lx - 5)}" y="${y + 12}" width="10" height="${f(fy - y - 12)}" fill="#5a4790"/><rect x="${f(lx - 5)}" y="${y + 12}" width="4" height="${f(fy - y - 12)}" fill="#7c68b8"/><ellipse cx="${f(lx)}" cy="${f(fy)}" rx="14" ry="5" fill="#173c7a"/>`); }
  add(`<path d="M${f(x - q)} ${y}A${f(q)} ${f(q)} 0 0 1 ${f(x + q)} ${y}Z" fill="url(#glass)" stroke="#d9f3ff" stroke-width="3"/><path d="M${x} ${f(y - q)}C${f(x - q * .5)} ${f(y - q * .9)} ${f(x - q * .56)} ${f(y - q * .4)} ${f(x - q * .56)} ${y}M${x} ${f(y - q)}C${f(x + q * .5)} ${f(y - q * .9)} ${f(x + q * .56)} ${f(y - q * .4)} ${f(x + q * .56)} ${y}" fill="none" stroke="#eafbff" stroke-width="1.5" opacity=".4"/><path d="M${f(x - q * .84)} ${f(y - q * .48)}A${f(q)} ${f(q)} 0 0 1 ${f(x - q * .3)} ${f(y - q * .95)}" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" opacity=".55"/>`);
  add(`<circle cx="${x}" cy="${f(y - q - 14)}" r="16" fill="url(#halo)"/><rect x="${x - 1.5}" y="${f(y - q - 8)}" width="3" height="10" fill="#b39ae0"/><circle cx="${x}" cy="${f(y - q - 12)}" r="4" fill="#ffe9a0"/>`);
}
// glass tube from dome to dome, with little lights
function tube(x1, y1, x2, y2) { add(`<path d="M${x1} ${y1}L${x2} ${y2}" stroke="#9fd4ff" stroke-width="24" stroke-linecap="round" opacity=".42"/><path d="M${x1} ${y1}L${x2} ${y2}" stroke="#fff" stroke-width="3" opacity=".5" transform="translate(-2 -7)"/>`); for (let k = .2; k < .9; k += .24) add(`<circle cx="${f(x1 + (x2 - x1) * k)}" cy="${f(y1 + (y2 - y1) * k - 5)}" r="2.4" fill="#ffe9a0"/>`); }
// height of the first sea floor at x, so that the legs of the domes stand on it
const floor = x => 970 + Math.sin(x / 130 + 1) * 14 + Math.sin(x / 299 + 2) * 4.9;
hills(970, 14, '#1f4c8c', 130, 1);
const D = [[150, 860, 95], [395, 905, 125], [640, 850, 105], [862, 940, 78], [950, 806, 48], [82, 990, 60]];
tube(196, 832, 304, 872); tube(487, 870, 568, 825); tube(714, 828, 800, 912); tube(903, 916, 914, 840); tube(62, 880, 100, 968);
for (const [x, y, q] of D) dome(x, y, q);
// the small yellow submarine with its headlight
add('<g><path d="M746 700L590 664L590 736Z" fill="url(#beam)"/><circle cx="746" cy="700" r="34" fill="url(#warm)"/>'
  + '<path d="M846 684L876 668V732L846 716Z" fill="#c98a1e"/><rect x="850" y="697" width="16" height="6" fill="#e3b24a"/><ellipse cx="800" cy="700" rx="54" ry="30" fill="url(#sub)"/>'
  + '<rect x="778" y="638" width="52" height="38" rx="8" fill="url(#sub)"/><rect x="784" y="642" width="40" height="7" rx="3.5" fill="#fff3c0" opacity=".7"/><path d="M800 638V620H814" fill="none" stroke="#c98a1e" stroke-width="3.5" stroke-linecap="round"/><circle cx="816" cy="620" r="3" fill="#e09420"/>'
  + '<circle cx="804" cy="656" r="7" fill="#8fd8ff" stroke="#e09420" stroke-width="2.5"/><circle cx="802" cy="654" r="2" fill="#fff"/>'
  + '<path d="M752 684Q800 666 848 684" fill="none" stroke="#fff3c0" stroke-width="4.5" stroke-linecap="round" opacity=".6"/><path d="M750 722Q800 736 850 722" fill="none" stroke="#b07514" stroke-width="4" stroke-linecap="round" opacity=".5"/>');
for (const q of [778, 806, 834]) add(`<circle cx="${q}" cy="702" r="7.5" fill="#8fd8ff" stroke="#e09420" stroke-width="2.5"/><circle cx="${q - 2}" cy="700" r="2" fill="#fff"/>`);
add('<circle cx="744" cy="700" r="8" fill="#fff6c9" stroke="#e09420" stroke-width="2"/><g fill="#dff6ff" opacity=".7"><circle cx="886" cy="690" r="4"/><circle cx="900" cy="676" r="3"/><circle cx="912" cy="700" r="4.5"/><circle cx="926" cy="684" r="3"/><circle cx="936" cy="704" r="3"/></g></g>');
hills(1030, 12, '#173c7a', 110, 2.6);

// coral in three shapes: 0 branches, 1 a fan, 2 tubes. the tips towards the light are lighter
function coral(x, y, h, col, k) {
  if (k == 0) { add(`<g fill="none" stroke="${col}" stroke-width="${f(h * .13)}" stroke-linecap="round"><path d="M${x} ${y}V${f(y - h * .62)}M${x} ${f(y - h * .34)}q${f(-h * .28)} ${f(-h * .1)} ${f(-h * .36)} ${f(-h * .5)}M${x} ${f(y - h * .46)}q${f(h * .3)} ${f(-h * .04)} ${f(h * .38)} ${f(-h * .4)}M${x} ${f(y - h * .62)}q${f(-h * .05)} ${f(-h * .12)} ${f(-h * .12)} ${f(-h * .22)}"/></g>`); for (const [a, b] of [[0, -.62], [-.36, -.84], [.38, -.86], [-.12, -.84]]) add(`<circle cx="${f(x + a * h)}" cy="${f(y + b * h)}" r="${f(h * .08)}" fill="${shade(col, 1.45)}"/>`); }
  if (k == 1) { add(`<rect x="${f(x - h * .07)}" y="${f(y - h * .3)}" width="${f(h * .14)}" height="${f(h * .3)}" fill="${shade(col, .7)}"/><path d="M${f(x - h * .62)} ${f(y - h * .3)}A${f(h * .62)} ${f(h * .62)} 0 0 1 ${f(x + h * .62)} ${f(y - h * .3)}Z" fill="${col}" opacity=".85"/><path d="M${x} ${f(y - h * .3)}L${f(x - h * .5)} ${f(y - h * .5)}M${x} ${f(y - h * .3)}L${f(x - h * .34)} ${f(y - h * .72)}M${x} ${f(y - h * .3)}L${x} ${f(y - h * .9)}M${x} ${f(y - h * .3)}L${f(x + h * .34)} ${f(y - h * .72)}M${x} ${f(y - h * .3)}L${f(x + h * .5)} ${f(y - h * .5)}" stroke="${shade(col, .7)}" stroke-width="2" fill="none"/><path d="M${f(x - h * .5)} ${f(y - h * .5)}A${f(h * .62)} ${f(h * .62)} 0 0 1 ${f(x + h * .2)} ${f(y - h * .88)}" fill="none" stroke="${shade(col, 1.4)}" stroke-width="3" opacity=".7"/>`); }
  if (k == 2) { for (const [a, b] of [[-.34, .6], [0, .95], [.34, .5]]) add(`<rect x="${f(x + a * h - h * .13)}" y="${f(y - b * h)}" width="${f(h * .26)}" height="${f(b * h)}" rx="${f(h * .13)}" fill="${col}"/><rect x="${f(x + a * h - h * .09)}" y="${f(y - b * h + h * .12)}" width="${f(h * .07)}" height="${f(b * h - h * .2)}" rx="3" fill="${shade(col, 1.35)}" opacity=".55"/><ellipse cx="${f(x + a * h)}" cy="${f(y - b * h + h * .12)}" rx="${f(h * .1)}" ry="${f(h * .06)}" fill="${shade(col, .6)}"/>`); }
}
function grass(x, y, h, col) { let d = ''; for (let i = -2; i <= 2; i++) d += `M${x} ${y}q${f(i * 7)} ${f(-h * .45)} ${f(i * 12 + 2)} ${f(-h * (.7 + .06 * Math.abs(i)))}`; add(`<path d="${d}" fill="none" stroke="${col}" stroke-width="4.5" stroke-linecap="round"/><path d="${d}" fill="none" stroke="${shade(col, 1.4)}" stroke-width="1.5" stroke-linecap="round" opacity=".6"/>`); }
// the sea floor behind the garden, with lighter corals
hills(1150, 10, '#143a78', 160, .8, .8);
for (const [x, y, h, c, k] of [[90, 1125, 80, '#ff6fa5', 0], [310, 1108, 70, '#ff9a3c', 2], [560, 1112, 75, '#a66be0', 1], [720, 1100, 62, '#ff6fa5', 2], [960, 1108, 82, '#a66be0', 0], [200, 1140, 50, '#ffd166', 1]]) coral(x, y, h, c, k);
for (const [x, y, h] of [[250, 1130, 60], [455, 1120, 50], [640, 1135, 66], [860, 1128, 54]]) grass(x, y, h, '#3aa0a0');
// the front sand
add('<path d="M0 1536V1250Q160 1218 330 1252Q520 1286 690 1250Q860 1220 1024 1256V1536Z" fill="url(#front)"/>');
add('<rect y="1100" width="1024" height="436" fill="url(#deep)" opacity=".6"/>');
// sand lines and pebbles
for (let i = 0; i < 46; i++) { const x = r(0, 1024), y = r(1275, 1520); add(`<ellipse cx="${f(x)}" cy="${f(y)}" rx="${f(r(10, 26))}" ry="${f(r(1.5, 3))}" fill="#5a86c8" opacity="${f(r(.15, .35))}"/>`); }
// the cat with its own bubble helmet, behind a sea fan
add('<ellipse cx="826" cy="1212" rx="46" ry="16" fill="#1f3f78"/><ellipse cx="826" cy="1206" rx="44" ry="13" fill="#3a5fa8"/>');
add('<circle cx="828" cy="1153" r="33" fill="#8fd0ff" opacity=".55"/>');
cat(828, 1206, 1.1, 0, 1);
// the treasure chest, open, with gold that glows
add('<g transform="translate(432 1252)"><ellipse cy="4" rx="74" ry="14" fill="#03102a" opacity=".55"/><circle cy="-34" r="72" fill="url(#warm)"/><path d="M-58 -36Q0 -100 58 -36Z" fill="#4a2814"/><path d="M-56 -40Q0 -94 56 -40" fill="none" stroke="#b8662f" stroke-width="8"/>'
  + '<g fill="#ffd36e"><circle cx="-30" cy="-40" r="8"/><circle cx="-10" cy="-46" r="9"/><circle cx="14" cy="-44" r="8"/><circle cx="34" cy="-40" r="7"/><circle cx="-22" cy="-34" r="7"/><circle cx="4" cy="-36" r="8"/><circle cx="24" cy="-34" r="7"/></g><g fill="#fff3b0"><circle cx="-12" cy="-48" r="3"/><circle cx="16" cy="-46" r="3"/><circle cx="-28" cy="-42" r="2.5"/></g>'
  + '<path d="M-60 -34H60V0Q0 10 -60 0Z" fill="#8a4b2a"/><path d="M10 -34H60V0Q40 6 10 4Z" fill="#5a2f18"/><path d="M-60 -34H60" stroke="#c98a5a" stroke-width="3"/>'
  + '<rect x="-46" y="-34" width="9" height="38" fill="#e3b24a"/><rect x="37" y="-34" width="9" height="38" fill="#e3b24a"/><rect x="-7" y="-40" width="14" height="18" rx="3" fill="#ffd36e"/><circle cy="-32" r="2.5" fill="#8a5a1e"/></g>');
star(486, 1186, 9, 4, '#fff6c9'); star(392, 1204, 6, 2.5, '#fff6c9');
// starfish
function starfish(x, y, a, c) { star(x, y, a, a * .46, shade(c, .75)); star(x, y, a * .82, a * .38, c); for (let i = 0; i < 5; i++) { const t = i / 5 * 6.283 - 1.571; add(`<circle cx="${f(x + Math.cos(t) * a * .5)}" cy="${f(y + Math.sin(t) * a * .5)}" r="1.6" fill="#fff" opacity=".6"/>`); } }
starfish(206, 1298, 20, '#ff8a5c'); starfish(636, 1226, 17, '#ff6fa5'); starfish(986, 1420, 22, '#ffb347');
// a seahorse, a little crab
add('<g transform="translate(946 1342)"><path d="M0 -40Q20 -18 10 0Q4 18 -8 24Q-18 30 -10 36Q0 40 6 30" fill="none" stroke="#ffb347" stroke-width="13" stroke-linecap="round"/><path d="M2 -36Q14 -18 8 0" fill="none" stroke="#ffe9a0" stroke-width="4" stroke-linecap="round" opacity=".8"/><circle cx="-2" cy="-44" r="11" fill="#ffb347"/><path d="M-12 -46L-24 -42L-12 -40Z" fill="#ffb347"/><circle cx="-5" cy="-47" r="2.2" fill="#3a1a0a"/><path d="M6 -24Q20 -20 14 -6" fill="none" stroke="#ff8a5c" stroke-width="3" stroke-linecap="round"/><path d="M-6 -54Q-10 -62 -16 -64" fill="none" stroke="#ff8a5c" stroke-width="3" stroke-linecap="round"/></g>');
add('<g transform="translate(132 1372)"><path d="M-22 -6L-36 -16M-18 -2L-34 0M18 -2L34 0M22 -6L36 -16" stroke="#e0503c" stroke-width="3.5" stroke-linecap="round"/><path d="M-14 -12L-24 -22L-30 -18M14 -12L24 -22L30 -18" stroke="#e0503c" stroke-width="4" stroke-linecap="round"/><circle cx="-29" cy="-19" r="5" fill="#e0503c"/><circle cx="29" cy="-19" r="5" fill="#e0503c"/><ellipse rx="20" ry="12" fill="#ff6f61"/><ellipse cy="-4" rx="14" ry="6" fill="#ff9a8c" opacity=".6"/><circle cx="-7" cy="-14" r="2" fill="#3a1a0a"/><circle cx="7" cy="-14" r="2" fill="#3a1a0a"/></g>');
// the coral garden in front: dark and rich
for (const [x, y, h, c, k] of [[60, 1536, 190, '#e0508a', 0], [150, 1536, 150, '#d96a2a', 2], [250, 1420, 110, '#c96fd0', 1], [600, 1536, 170, '#e0508a', 2], [760, 1536, 200, '#d96a2a', 0], [990, 1536, 190, '#c96fd0', 1], [900, 1452, 100, '#e0508a', 2], [30, 1310, 90, '#c96fd0', 0]]) coral(x, y, h, c, k);
for (const [x, y, h] of [[300, 1360, 90], [470, 1400, 70], [790, 1300, 80], [1010, 1310, 90], [60, 1400, 70], [560, 1310, 60]]) grass(x, y, h, '#2a8a78');
add('<path d="M-40 1300Q40 1236 120 1300Z" fill="#1a3f7e"/><path d="M-30 1298Q40 1250 104 1298" fill="none" stroke="#5a86c8" stroke-width="3" opacity=".5"/>');
// bubbles in front, bigger
for (let i = 0; i < 34; i++) { const q = r(5, 12); let x, y; do { x = r(0, 1024); y = r(60, 1520); } while (!ok(x, y, q + 15)); add(`<circle cx="${f(x)}" cy="${f(y)}" r="${f(q)}" fill="#dff6ff" fill-opacity=".12" stroke="#eafcff" stroke-width="1.5" opacity=".8"/><circle cx="${f(x - q * .35)}" cy="${f(y - q * .4)}" r="${f(q * .25)}" fill="#fff" opacity=".8"/>`); }
coral(850, 1300, 100, '#ff6fa5', 1);

// a child seen from behind. shape: 0 round hair, 1 two plaits, 2 a bun. up: 1 both arms up, 2 left arm up, 3 right arm up
function folk(x, y, h, shirt, hair, up, hat, skin = '#f2c3a2', shape = 0, gear = '', trim = '') {
  add(`<g transform="translate(${x} ${y}) scale(${(h / 200).toFixed(3)})"><ellipse cy="2" rx="52" ry="9" fill="#0d0620" opacity=".45"/><rect x="-26" y="-46" width="20" height="46" rx="10" fill="${gear == 'space' ? '#dcdcf5' : '#43358a'}"/><rect x="6" y="-46" width="20" height="46" rx="10" fill="${gear == 'space' ? '#dcdcf5' : '#43358a'}"/>`);
  if (gear == 'dive') add('<path d="M-32 -2H-12L-4 9H-36ZM4 -2H24L34 9H2Z" fill="#ff6f61"/>'); else add(`<rect x="-30" y="-7" width="26" height="10" rx="5" fill="${gear == 'snow' ? '#5a3a2a' : '#e8e0ff'}"/><rect x="4" y="-7" width="26" height="10" rx="5" fill="${gear == 'snow' ? '#5a3a2a' : '#e8e0ff'}"/>`);
  if (up == 1) add(`<path d="M-26 -84L-58 -138M26 -84L58 -138" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/><circle cx="-60" cy="-142" r="11" fill="${skin}"/><circle cx="60" cy="-142" r="11" fill="${skin}"/>`);
  else if (up == 2 || up == 3) { const a = up == 2 ? -1 : 1; add(`<path d="M${a * 26} -84L${a * 46} -50M${-a * 26} -84L${-a * 66} -118" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/><circle cx="${-a * 68}" cy="-120" r="11" fill="${skin}"/>`); }
  else add(`<path d="M-26 -84L-46 -50M26 -84L46 -50" stroke="${shirt}" stroke-width="19" stroke-linecap="round"/>${gear == 'snow' ? `<circle cx="-46" cy="-50" r="10" fill="${trim}"/><circle cx="46" cy="-50" r="10" fill="${trim}"/>` : ''}`);
  add(`<path d="M-34 -34Q-36 -98 0 -98Q36 -98 34 -34Z" fill="${shirt}"/>`);
  if (gear == 'dive') add('<rect x="-17" y="-88" width="34" height="52" rx="14" fill="#c3d2e3"/><rect x="-10" y="-86" width="8" height="48" rx="4" fill="#eef5fb" opacity=".7"/><rect x="-24" y="-70" width="48" height="6" fill="#43358a"/>');
  if (gear == 'space') add(`<rect x="-22" y="-90" width="44" height="56" rx="12" fill="${trim}"/><rect x="-13" y="-84" width="8" height="44" rx="4" fill="#fff" opacity=".35"/><circle cx="74" cy="-50" r="30" fill="#dff6ff" fill-opacity=".2" stroke="#eafcff" stroke-width="3"/><path d="M54 -64A30 30 0 0 1 70 -78" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round"/><circle cx="48" cy="-50" r="9" fill="${skin}"/>`);
  if (gear == 'snow') add(`<path d="M-30 -100Q0 -88 30 -100L32 -82Q0 -70 -32 -82Z" fill="${trim}"/><rect x="8" y="-84" width="16" height="42" rx="6" fill="${trim}"/><path d="M8 -48h16" stroke="${shade(trim, .7)}" stroke-width="2"/><circle cx="-22" cy="-62" r="7" fill="#fff" opacity=".8"/>`);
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

folk(330, 1450, 200, '#7c5cf0', '#3a2130', 1, 0, '#8d5a3c', 0, 'dive'); folk(520, 1470, 180, '#ff6f61', '#6b3d22', 0, 0, '#f2c3a2', 0, 'dive'); folk(690, 1452, 190, '#2fb7e0', '#20182e', 0, 0, '#e0a67e', 2, 'dive');
add('<rect width="1024" height="1536" fill="url(#vig)"/>');
document.body.innerHTML = `<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1536" viewBox="0 0 1024 1536">${s}</svg>`;
