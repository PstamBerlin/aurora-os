// "Space Station", drawn by code: 1024 x 1536. Upper screen y 0-768 is outer space, lower screen y 768-1536 is the viewing deck.
// The one main light is the sun far up on the left: its lit sides look up and left, shaded sides look down and right.
let seed = 23; const R = () => (seed = (seed * 16807) % 2147483647) / 2147483647, r = (a, b) => a + R() * (b - a);
const f = n => n.toFixed(1); let s = ''; const add = t => { s += t; };
// darker (k below 1) or lighter (k above 1) shade of a hex colour
const shade = (c, k) => '#' + c.slice(1).replace(/../g, h => ('0' + Math.min(255, Math.round(parseInt(h, 16) * k)).toString(16)).slice(-2));
// n-pointed star, outer radius a, inner radius b
const star = (x, y, a, b, col, n = 5) => { let d = ''; for (let i = 0; i < n * 2; i++) { const q = i % 2 ? b : a, t = i / (n * 2) * 6.283 - 1.571; d += `${i ? 'L' : 'M'}${f(x + Math.cos(t) * q)} ${f(y + Math.sin(t) * q)}`; } add(`<path d="${d}Z" fill="${col}"/>`); };
// true when a small thing may stand here: it keeps 20 away from the cuts
const ok = (x, y, m = 20) => [256, 512, 768].every(c => Math.abs(x - c) > m) && [384, 1152].every(c => Math.abs(y - c) > m);
let pn = 0;

add(`<defs><linearGradient id="sky" x2="0" y2="1"><stop offset="0" stop-color="#05081a"/><stop offset=".6" stop-color="#0a1030"/><stop offset="1" stop-color="#151e4c"/></linearGradient>
<radialGradient id="halo"><stop offset="0" stop-color="#ffe9a0" stop-opacity=".7"/><stop offset=".4" stop-color="#ffd36e" stop-opacity=".25"/><stop offset="1" stop-color="#ffd36e" stop-opacity="0"/></radialGradient>
<radialGradient id="chalo"><stop offset="0" stop-color="#b8fbff" stop-opacity=".6"/><stop offset="1" stop-color="#8ff0ff" stop-opacity="0"/></radialGradient>
<radialGradient id="prad" cx=".35" cy=".3"><stop offset="0" stop-color="#ffc36a"/><stop offset=".5" stop-color="#ff8a4c"/><stop offset="1" stop-color="#e0507a"/></radialGradient>
<radialGradient id="hub" cx=".35" cy=".3"><stop offset="0" stop-color="#fff"/><stop offset="1" stop-color="#c9b8f0"/></radialGradient>
<linearGradient id="room" x2="0" y2="1"><stop offset="0" stop-color="#2a2350"/><stop offset="1" stop-color="#1a1440"/></linearGradient>
<linearGradient id="floor" x2="0" y2="1"><stop offset="0" stop-color="#4a3c86"/><stop offset="1" stop-color="#1e1846"/></linearGradient>
<radialGradient id="vig" cx=".5" cy=".5" r=".75"><stop offset=".55" stop-color="#05081a" stop-opacity="0"/><stop offset="1" stop-color="#05081a" stop-opacity=".45"/></radialGradient>
<filter id="nb" x="-60%" y="-120%" width="220%" height="340%"><feGaussianBlur stdDeviation="28"/></filter><filter id="bb"><feGaussianBlur stdDeviation="4"/></filter>
<clipPath id="win"><rect x="88" y="906" width="848" height="346" rx="14"/></clipPath></defs>`);
add('<rect width="1024" height="770" fill="url(#sky)"/>');
// nebula in purple and teal: big soft clouds
function neb(x, y, a, b, col, op) { const id = 'n' + Math.round(x * 7 + y); add(`<radialGradient id="${id}"><stop offset="0" stop-color="${col}" stop-opacity="${op}"/><stop offset=".35" stop-color="${col}" stop-opacity="${op * .62}"/><stop offset=".7" stop-color="${col}" stop-opacity="${op * .18}"/><stop offset="1" stop-color="${col}" stop-opacity="0"/></radialGradient>`);
  for (let i = 0; i < 9; i++) { const t = i / 8 * 2 - 1, k = 1 - t * t * .5; add(`<ellipse cx="${f(x + t * a * .8)}" cy="${f(y - t * b * .55 + r(-.22, .22) * b)}" rx="${f(a * .62 * k)}" ry="${f(b * r(.75, 1.1) * k)}" fill="url(#${id})"/>`); } }
neb(300, 330, 280, 120, '#b060ff', .34); neb(760, 540, 230, 95, '#30e0d0', .22); neb(940, 90, 170, 80, '#ff6ad0', .2); neb(110, 170, 130, 60, '#30e0d0', .16); neb(620, 150, 120, 60, '#b060ff', .22);
function stars(n, x1, y1, x2, y2, k = 1) { for (let i = 0; i < n; i++) { const x = r(x1, x2), y = r(y1, y2), q = r(.7, 2.3) * k; add(`<circle cx="${f(x)}" cy="${f(y)}" r="${f(q)}" fill="#fff" opacity="${f(r(.4, 1))}"/>`); } }
stars(190, 0, 0, 1024, 768);
for (const [x, y, q] of [[90, 60, 9], [180, 300, 8], [330, 250, 10], [470, 60, 7], [520, 330, 8], [610, 420, 10], [900, 320, 9], [980, 560, 10], [60, 640, 8], [210, 500, 7], [700, 690, 8]]) star(x, y, q, q * .36, '#fff', 4);
// a comet with a long tail, two small moons, three pale far ships
add('<path d="M290 120Q200 80 90 30" fill="none" stroke="#8fd8ff" stroke-width="14" opacity=".18" stroke-linecap="round"/><path d="M290 120Q200 80 90 30" fill="none" stroke="#dff6ff" stroke-width="4" opacity=".7" stroke-linecap="round"/><circle cx="290" cy="120" r="46" fill="url(#chalo)"/><circle cx="290" cy="120" r="8" fill="#fff"/>');
function moon(x, y, q, a, b) { add(`<circle cx="${x}" cy="${y}" r="${f(q * 1.9)}" fill="url(#chalo)" opacity=".5"/><circle cx="${x}" cy="${y}" r="${f(q)}" fill="${a}"/><ellipse cx="${f(x - q * .3)}" cy="${f(y - q * .3)}" rx="${f(q * .55)}" ry="${f(q * .35)}" fill="#fff" opacity=".18"/><g fill="${b}"><circle cx="${f(x + q * .3)}" cy="${f(y - q * .1)}" r="${f(q * .22)}"/><circle cx="${f(x - q * .2)}" cy="${f(y + q * .35)}" r="${f(q * .16)}"/><circle cx="${f(x + q * .15)}" cy="${f(y + q * .45)}" r="${f(q * .1)}"/></g>`); }
moon(560, 120, 16, '#c9c8e0', '#9a98c0'); moon(935, 420, 11, '#7fd8d0', '#4aa8a8');
add('<g fill="#c9d8ff"><path d="M150 336Q120 340 96 352" fill="none" stroke="#8fd8ff" stroke-width="3" opacity=".6" stroke-linecap="round"/><path d="M140 330Q158 330 166 340Q158 350 140 350Z"/><path d="M142 332L128 326L130 346Z" opacity=".7"/><path d="M830 556Q860 560 886 572" fill="none" stroke="#8fd8ff" stroke-width="3" opacity=".6" stroke-linecap="round"/><path d="M838 548Q820 550 814 560Q820 570 838 570Z"/><path d="M836 550L850 544L848 566Z" opacity=".7"/></g>');
// far and pale: a small pale blue planet with a thin ring and a line of asteroids
add('<g opacity=".55"><ellipse cx="420" cy="170" rx="52" ry="12" transform="rotate(-20 420 170)" fill="none" stroke="#9fb8ff" stroke-width="5"/><circle cx="420" cy="170" r="22" fill="#9fb8ff"/><ellipse cx="414" cy="163" rx="10" ry="6" fill="#d8e4ff" opacity=".6"/><path d="M404 170A22 22 0 0 0 432 182" fill="none" stroke="#9fb8ff" stroke-width="5" transform="rotate(-20 420 170)"/><g fill="#b8c8f0"><circle cx="300" cy="62" r="4"/><circle cx="316" cy="72" r="2.5"/><circle cx="330" cy="58" r="3"/><circle cx="345" cy="74" r="2"/><circle cx="150" cy="470" r="3"/><circle cx="168" cy="482" r="2"/></g></g>');
// the big ringed planet: the ring goes behind the top and in front of the bottom
function planet(x, y, q, tilt) { const pc = 'pc' + pn++;
  add(`<g transform="translate(${x} ${y}) rotate(${tilt})"><ellipse rx="${f(q * 1.85)}" ry="${f(q * .42)}" fill="none" stroke="#ffc9a0" stroke-opacity=".45" stroke-width="${f(q * .2)}"/><ellipse rx="${f(q * 1.52)}" ry="${f(q * .32)}" fill="none" stroke="#ffb0c8" stroke-opacity=".55" stroke-width="${f(q * .05)}"/>`);
  add(`<clipPath id="${pc}"><circle r="${f(q)}"/></clipPath><circle r="${f(q)}" fill="url(#prad)"/><g clip-path="url(#${pc})"><path d="M${-q} ${-q * .35}Q0 ${-q * .55} ${q} ${-q * .3}" stroke="#ff7a5a" stroke-width="${f(q * .13)}" fill="none" opacity=".55"/><path d="M${-q} ${-q * .05}Q${-q * .2} ${-q * .25} ${q} ${-q * .02}" stroke="#ff6a8a" stroke-width="${f(q * .1)}" fill="none" opacity=".45"/><path d="M${-q} ${q * .4}Q0 ${q * .2} ${q} ${q * .45}" stroke="#ffd36e" stroke-width="${f(q * .12)}" fill="none" opacity=".4"/><ellipse cx="${-q * .3}" cy="${-q * .1}" rx="${f(q * .18)}" ry="${f(q * .1)}" fill="#ffe3a0" opacity=".4"/><path d="M${q * .1} ${-q}A${q} ${q} 0 0 1 ${q} ${q * .2}V${q}A${q} ${q} 0 0 0 ${q * .4} ${-q * .85}Z" fill="#6a1a4a" opacity=".45"/></g><circle r="${f(q)}" fill="none" stroke="#ffd9a0" stroke-width="2" opacity=".5"/>`);
  add(`<path d="M${f(-q * 1.85)} 0A${f(q * 1.85)} ${f(q * .42)} 0 0 0 ${f(q * 1.85)} 0" fill="none" stroke="#ffc9a0" stroke-opacity=".85" stroke-width="${f(q * .2)}"/><path d="M${f(-q * 1.85)} 0A${f(q * 1.85)} ${f(q * .42)} 0 0 0 ${f(q * 1.85)} 0" fill="none" stroke="#fff0d8" stroke-opacity=".8" stroke-width="${f(q * .04)}"/></g>`);
}
planet(740, 230, 95, -18);
// a small satellite with a dish, seen in the middle distance
function probe(x, y, a) { add(`<g transform="translate(${x} ${y}) rotate(${a})"><path d="M-30 0H30" stroke="#cfc8ea" stroke-width="5"/>${[[-96, 1], [32, -1]].map(([px]) => `<rect x="${px}" y="-14" width="64" height="28" rx="3" fill="#3a6fe0"/><path d="M${px + 16} -14V14M${px + 32} -14V14M${px + 48} -14V14M${px} 0H${px + 64}" stroke="#8fd0ff" stroke-width="1.5" opacity=".7"/><rect x="${px}" y="-14" width="64" height="7" fill="#8fd0ff" opacity=".3"/>`).join('')}<rect x="-27" y="-20" width="54" height="40" rx="6" fill="#d8d2f0"/><rect x="14" y="-20" width="13" height="40" rx="6" fill="#a89ae0"/><circle cy="-2" r="6" fill="#ffe27a"/><circle cy="-40" r="20" fill="#e8e4f7"/><circle cy="-40" r="13" fill="#b8aee8"/><path d="M0 -40V-24" stroke="#cfc8ea" stroke-width="3"/><path d="M-27 20L-20 30M0 20V30M27 20L20 30" stroke="#cfc8ea" stroke-width="3" stroke-linecap="round"/></g>`); }
probe(650, 600, 12);
// the wheel-shaped station: a rim with lit windows, four spokes, a hub, solar panels, a docked rocket
function station(x, y, q) {
  add(`<g transform="translate(${x} ${y}) rotate(-15)"><path d="M${-q * .3} 0H${-q * 2.2}" stroke="#cfc8ea" stroke-width="6"/>`);
  for (const a of [-2.25, -1.6]) { const px = q * a, w = q * .55; add(`<rect x="${f(px)}" y="${f(-q * .3)}" width="${f(w)}" height="${f(q * .6)}" rx="4" fill="#3a6fe0"/><path d="M${f(px + w / 3)} ${f(-q * .3)}V${f(q * .3)}M${f(px + w * 2 / 3)} ${f(-q * .3)}V${f(q * .3)}M${f(px)} 0H${f(px + w)}" stroke="#8fd0ff" stroke-width="1.5" opacity=".7"/><rect x="${f(px)}" y="${f(-q * .3)}" width="${f(w)}" height="${f(q * .1)}" fill="#8fd0ff" opacity=".3"/>`); }
  add(`<circle r="${f(q)}" fill="none" stroke="#e8e4f7" stroke-width="${f(q * .2)}"/><circle r="${f(q)}" fill="none" stroke="#fff" stroke-width="3" opacity=".55" stroke-dasharray="1 ${f(q * .09)}"/>`);
  for (let i = 0; i < 24; i++) add(`<g transform="rotate(${f(i * 15)})"><rect x="-4.5" y="${f(-q - 3.5)}" width="9" height="7" rx="1.5" fill="${i % 5 ? '#ffe27a' : '#8ff0ff'}"/></g>`);
  add(`<circle r="${f(q * .84)}" fill="none" stroke="#c9b8f0" stroke-width="${f(q * .07)}"/><path d="M${f(-q * .84)} 0H${f(q * .84)}M0 ${f(-q * .84)}V${f(q * .84)}" stroke="#d8d2f0" stroke-width="${f(q * .1)}" stroke-linecap="round"/><path d="M${f(-q * .84)} ${f(-q * .035)}H${f(q * .84)}M${f(-q * .035)} ${f(-q * .84)}V${f(q * .84)}" stroke="#fff" stroke-width="2" opacity=".6"/>`);
  for (let i = 0; i < 8; i++) add(`<circle cx="${f(Math.cos(i * .785) * q * .45)}" cy="${f(Math.sin(i * .785) * q * .45)}" r="3" fill="#ffe27a"/>`);
  add(`<circle r="${f(q * .31)}" fill="url(#hub)"/><circle cx="${f(-q * .1)}" cy="${f(-q * .1)}" r="${f(q * .12)}" fill="#fff" opacity=".7"/>`);
  for (const a of [0, 2.1, 4.2]) add(`<circle cx="${f(Math.cos(a) * q * .18)}" cy="${f(Math.sin(a) * q * .18)}" r="${f(q * .05)}" fill="#8fd8ff" stroke="#a89ae0" stroke-width="2"/>`);
  // docked round rocket on the right spoke
  const k = q * .86; add(`<rect x="${f(k - 4)}" y="-5" width="16" height="10" fill="#cfc8ea"/><path d="M${f(k + 36)} ${-q * .3}L${f(k + 20)} ${-q * .14}ZM${f(k + 36)} ${q * .3}L${f(k + 20)} ${q * .14}Z" fill="#ff6f61"/><circle cx="${f(k + q * .22)}" r="${f(q * .2)}" fill="#f7f5ff"/><path d="M${f(k + q * .08)} ${-q * .19}A${f(q * .2)} ${f(q * .2)} 0 0 1 ${f(k + q * .36)} ${-q * .03}" fill="none" stroke="#fff" stroke-width="3" opacity=".8"/><circle cx="${f(k + q * .14)}" cy="${f(-q * .02)}" r="${f(q * .07)}" fill="#8fd8ff" stroke="#c9b8f0" stroke-width="2"/><rect x="${f(k + q * .04)}" y="${f(q * .06)}" width="${f(q * .32)}" height="${f(q * .05)}" fill="#ff6f61"/>`);
  // the helper robot stands on the rim and waves
  add(`<g transform="translate(${f(q * .5)} ${f(-q * .87 - 8)})"><rect x="-9" y="-6" width="6" height="8" rx="2" fill="#c9c8e0"/><rect x="3" y="-6" width="6" height="8" rx="2" fill="#c9c8e0"/><rect x="-13" y="-32" width="26" height="28" rx="7" fill="#f7f5ff"/><rect x="1" y="-32" width="12" height="28" rx="6" fill="#d8d2f0"/><circle cx="-4" cy="-19" r="4" fill="#8ff0ff"/><path d="M13 -28L28 -46" stroke="#f7f5ff" stroke-width="6" stroke-linecap="round"/><circle cx="29" cy="-47" r="4.5" fill="#ff6f61"/><path d="M-13 -26L-22 -14" stroke="#f7f5ff" stroke-width="6" stroke-linecap="round"/><circle cy="-42" r="12" fill="#f7f5ff"/><circle cx="-2" cy="-42" r="6" fill="#30b8e0"/><circle cx="-4" cy="-44" r="2" fill="#fff"/><path d="M0 -54V-60" stroke="#c9b8f0" stroke-width="2"/><circle cy="-61" r="2.5" fill="#ffe27a"/></g></g>`);
}
station(390, 610, 118);

// the viewing deck: ceiling with light strips, walls, the big window, a curved floor
add('<rect y="768" width="1024" height="770" fill="url(#room)"/>');
add('<path d="M0 768H1024V886Q512 846 0 886Z" fill="#221c48"/><path d="M0 812Q512 782 1024 812" fill="none" stroke="#8ff0ff" stroke-width="10" opacity=".18"/><path d="M0 812Q512 782 1024 812" fill="none" stroke="#dffcff" stroke-width="3.5"/><path d="M0 850Q512 822 1024 850" fill="none" stroke="#8ff0ff" stroke-width="10" opacity=".15"/><path d="M0 850Q512 822 1024 850" fill="none" stroke="#b8f5ff" stroke-width="2" opacity=".8"/>');
for (let i = 0; i < 9; i++) { const x = 60 + i * 112; add(`<circle cx="${x}" cy="${f(832 - 18 * Math.sin(x / 1024 * 3.14))}" r="14" fill="url(#chalo)" opacity=".7"/><circle cx="${x}" cy="${f(832 - 18 * Math.sin(x / 1024 * 3.14))}" r="4" fill="#fff"/>`); }
for (const sx of [0, 1]) { const x = sx * 954; add(`<rect x="${x}" y="886" width="70" height="430" fill="#342a68"/>`); for (let k = 0; k < 3; k++) add(`<rect x="${x + 18}" y="${920 + k * 120}" width="34" height="80" rx="6" fill="#2a2350"/><circle cx="${f(x + 35)}" cy="${960 + k * 120}" r="9" fill="#8ff0ff" opacity="${(.4 + k * .2).toFixed(1)}"/>`); }
// the window: the space scene is seen through it
add('<rect x="70" y="888" width="884" height="382" rx="26" fill="#8f7fd6"/>');
add('<g clip-path="url(#win)"><rect x="88" y="906" width="848" height="346" fill="url(#sky)"/>');
neb(250, 1130, 200, 90, '#b060ff', .34); neb(760, 980, 200, 80, '#ff6ad0', .26); neb(560, 1220, 220, 70, '#30e0d0', .2);
stars(110, 100, 910, 920, 1240);
for (const [x, y, q] of [[150, 940, 7], [330, 985, 6], [470, 1180, 7], [830, 1210, 6], [960, 1160, 7]]) star(x, y, q, q * .36, '#fff', 4);
add('<path d="M560 930Q500 905 430 890" fill="none" stroke="#8fd8ff" stroke-width="10" opacity=".2" stroke-linecap="round"/><path d="M560 930Q500 905 430 890" fill="none" stroke="#dff6ff" stroke-width="3" opacity=".8" stroke-linecap="round"/><circle cx="560" cy="930" r="30" fill="url(#chalo)"/><circle cx="560" cy="930" r="5" fill="#fff"/>');
moon(160, 960, 10, '#c9c8e0', '#9a98c0'); moon(885, 1140, 8, '#7fd8d0', '#4aa8a8');
planet(740, 1000, 60, -18); station(250, 1150, 56); probe(600, 1200, 12);
add('<path d="M120 1250L400 900M300 1252L560 900M560 1252L820 900" stroke="#fff" stroke-width="26" opacity=".05"/></g>');
add('<rect x="70" y="888" width="884" height="382" rx="26" fill="none" stroke="#a99ce6" stroke-width="4"/><rect x="86" y="904" width="852" height="350" rx="16" fill="none" stroke="#5a4e9a" stroke-width="4"/>');
for (const x of [364, 660]) add(`<rect x="${x - 9}" y="890" width="18" height="388" fill="#8f7fd6"/><rect x="${x - 9}" y="890" width="5" height="388" fill="#c9bdf2"/>`);
add('<rect x="72" y="1064" width="880" height="16" fill="#8f7fd6"/><rect x="72" y="1064" width="880" height="5" fill="#c9bdf2"/>');
// glow from the window on the walls
add('<ellipse cx="512" cy="1270" rx="470" ry="36" fill="#8fd8ff" opacity=".14"/>');
// the curved floor with light strips
add('<path d="M0 1536V1296Q512 1214 1024 1296V1536Z" fill="url(#floor)"/>');
for (const k of [0, .13, .32, .58, .9]) { const y = 1296 + k * 230, c = 1214 + k * 130; add(`<path d="M0 ${f(y)}Q512 ${f(c)} 1024 ${f(y)}" fill="none" stroke="#8ff0ff" stroke-width="9" opacity=".14"/><path d="M0 ${f(y)}Q512 ${f(c)} 1024 ${f(y)}" fill="none" stroke="#c8f8ff" stroke-width="2.5" opacity="${(0.75 - k * .3).toFixed(2)}"/>`); }
for (let i = -2; i < 14; i++) add(`<path d="M${f(512 + i * 70)} 1222L${f(512 + i * 150)} 1536" stroke="#8ff0ff" stroke-width="1.5" opacity=".13"/>`);
// a potted plant
function pot(x, y, h, col) { let d = ''; for (const [a, k] of [[-1.9, .7], [-1.3, 1], [-.7, .95], [-.2, .7], [-2.4, .5], [.2, .45]]) d += `<ellipse cx="${f(x + Math.cos(a) * h * .3 * k)}" cy="${f(y - h * .45 - Math.sin(-a) * h * .45 * k)}" rx="${f(h * .09)}" ry="${f(h * .42 * k)}" transform="rotate(${f(a * 57 - 90)} ${f(x + Math.cos(a) * h * .3 * k)} ${f(y - h * .45 - Math.sin(-a) * h * .45 * k)})" fill="${col}"/>`;
  add(`${d}<path d="M${f(x - h * .2)} ${f(y - h * .42)}H${f(x + h * .2)}L${f(x + h * .15)} ${y}H${f(x - h * .15)}Z" fill="#e08a4c"/><path d="M${f(x + h * .05)} ${f(y - h * .42)}H${f(x + h * .2)}L${f(x + h * .15)} ${y}H${f(x + h * .05)}Z" fill="#b86a34"/><rect x="${f(x - h * .22)}" y="${f(y - h * .46)}" width="${f(h * .44)}" height="${f(h * .07)}" rx="3" fill="#ffb070"/>`); }
pot(60, 1336, 110, '#4fbf7a'); pot(790, 1338, 90, '#3fa870');
// the rail in front of the window
for (const x of [150, 480, 860]) add(`<rect x="${x - 5}" y="1292" width="10" height="48" rx="3" fill="#b8aee8"/><rect x="${x - 5}" y="1292" width="4" height="48" fill="#e8e4f7"/>`);
add('<path d="M40 1304H984" stroke="#8ff0ff" stroke-width="10" opacity=".2"/><path d="M40 1304H984" stroke="#f7f5ff" stroke-width="6"/><path d="M40 1302H984" stroke="#fff" stroke-width="2"/><path d="M40 1332H984" stroke="#c9b8f0" stroke-width="5"/>');
// a snack table with two cups, a cake and a flask
add('<g transform="translate(130 1348)"><ellipse cy="4" rx="52" ry="10" fill="#0d0620" opacity=".4"/><rect x="-5" y="-62" width="10" height="62" fill="#a89ae0"/><ellipse cy="-62" rx="50" ry="13" fill="#f0ecff"/><ellipse cy="-66" rx="50" ry="13" fill="#fff"/><ellipse cy="-66" rx="50" ry="13" fill="none" stroke="#c9b8f0" stroke-width="2"/><path d="M-30 -70V-84H-14V-70Z" fill="#ff6f61"/><path d="M-14 -80H-6V-74H-14" fill="#ff6f61"/><ellipse cx="-22" cy="-84" rx="8" ry="2.5" fill="#6a3a2a"/><path d="M8 -70Q8 -92 26 -92Q44 -92 44 -70Z" fill="#dff6ff" opacity=".55"/><path d="M12 -70Q12 -88 26 -88Q40 -88 40 -70Z" fill="#ffb070"/><circle cx="26" cy="-90" r="3" fill="#e0503c"/><rect x="36" y="-108" width="10" height="26" rx="4" fill="#8ff0ff"/><rect x="38" y="-114" width="6" height="8" rx="2" fill="#a89ae0"/></g>');
// a telescope on a tripod, pointed up at the window
add('<g transform="translate(940 1340)"><ellipse cy="4" rx="46" ry="10" fill="#0d0620" opacity=".4"/><path d="M-30 0L0 -70L30 0M0 -70V0" fill="none" stroke="#c9b8f0" stroke-width="5" stroke-linecap="round"/><circle cy="-72" r="8" fill="#8f7fd6"/><g transform="translate(0 -72) rotate(-38)"><rect x="-17" y="-70" width="34" height="112" rx="15" fill="#8f7fd6"/><rect x="-17" y="-70" width="12" height="112" rx="6" fill="#c9bdf2"/><rect x="-21" y="-86" width="42" height="16" rx="4" fill="#5a4e9a"/><circle cy="-95" r="9" fill="#8ff0ff"/><rect x="-10" y="42" width="20" height="18" rx="4" fill="#5a4e9a"/></g></g>');
// the cat floats upside down under the ceiling lights
add('<radialGradient id="catlight"><stop offset="0" stop-color="#b9a4ff" stop-opacity=".75"/><stop offset="1" stop-color="#8f7ae8" stop-opacity="0"/></radialGradient><ellipse cx="160" cy="832" rx="86" ry="66" fill="url(#catlight)"/>');
cat(160, 812, .95, 180);
folk(330, 1450, 200, '#f7f5ff', '#3a2130', 1, 0, '#8d5a3c', 0, 'space', '#7c5cf0'); folk(520, 1470, 180, '#f7f5ff', '#6b3d22', 0, 0, '#f2c3a2', 0, 'space', '#ff6f61'); folk(690, 1452, 190, '#f7f5ff', '#20182e', 0, 0, '#e0a67e', 2, 'space', '#2fb7e0');
add('<rect width="1024" height="1536" fill="url(#vig)"/>');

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

document.body.innerHTML = `<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1536" viewBox="0 0 1024 1536">${s}</svg>`;
