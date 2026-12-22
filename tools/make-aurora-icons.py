#!/usr/bin/env python3
# Aurora OS: the theme's icons in Aurora's own style, drawn with headless Chrome (no Pillow needed).
# The shapes and system colours are Plaza's (tools/plaza-theme/make.py: our own menu shapes, and RetroArch's system
# shapes in tools/plaza-theme/ra, libretro/retroarch-assets, CC BY 4.0); the tiles and their finish are Aurora's.
#
#   python3 -I tools/make-aurora-icons.py lab <out.html>       three styles side by side, to pick from
#   python3 -I tools/make-aurora-icons.py <style> [out dir]    every icon in that style (192 x 192 PNG)
import html, math, os, re, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLAZA = os.path.join(ROOT, "tools/plaza-theme")
OUT = os.path.join(ROOT, "system/rootfs/usr/share/banana/themes/aurora/icons")
CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
N = 192

# Plaza's colours and shapes: the plain data part of its make.py (no Pillow in it)
src = open(os.path.join(PLAZA, "make.py")).read()
part = src[src.index("# a system's colour on its tile"):src.index("def rgb(")]
ns = {"math": math}
exec(part, ns)
COLOURS, OURS = ns["COLOURS"], ns["OURS"]
# Aurora OS's own tile: Peter's Games, his H3 hexagon with a P, in his blue
COLOURS["petersgames"] = "#3a4de0"
OURS["petersgames"] = ('<path fill-rule="evenodd" d="M32 2 L58 17 L58 47 L32 62 L6 47 L6 17 Z M32 7.5 L53.2 19.8 L53.2 44.2 L32 56.5 L10.8 44.2 L10.8 19.8 Z"/>'
                       '<path fill-rule="evenodd" d="M24 18 H35 A9.5 9.5 0 0 1 35 37 H30 V46 H24 Z M30 23.5 V31.5 H35 A4 4 0 0 0 35 23.5 Z"/>')


def shape(sid):
    """the white shape as an <svg> (64 x 64 view)"""
    if sid in OURS:
        return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" fill="#ffffff">%s</svg>' % OURS[sid]
    return open(os.path.join(PLAZA, "ra", sid + ".svg")).read()


def inner(svg):
    """the shape's own viewBox and contents, to put inside our tile"""
    vb = re.search(r'viewBox="([^"]+)"', svg).group(1)
    body = re.sub(r"^.*?<svg[^>]*>", "", svg, flags=re.S)
    body = re.sub(r"</svg>\s*$", "", body.strip())
    return vb, body


def hexrgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def mix(a, b, t):
    a, b = hexrgb(a), hexrgb(b)
    return "#%02x%02x%02x" % tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def icon_html(sid, style, px):
    """one icon as HTML/SVG at px x px"""
    c = COLOURS[sid]
    vb, body = inner(shape(sid))
    s = px
    u = re.sub(r"[^a-z0-9]", "", sid + style)     # its own ids: several icons on one page must not share a gradient
    if style == "glass":
        # frosted glass in the system's colour: a see-through tile, a bright rim, light across its top, a white
        # shape that glows a little
        return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{s}' height='{s}' viewBox='0 0 192 192'>
<defs><linearGradient id='t{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='{mix(c, '#ffffff', .25)}' stop-opacity='.92'/>
<stop offset='1' stop-color='{mix(c, '#1a1236', .35)}' stop-opacity='.86'/></linearGradient>
<linearGradient id='g{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='#fff' stop-opacity='.55'/><stop offset='.5' stop-color='#fff' stop-opacity='0'/></linearGradient>
<filter id='glow{u}' x='-30%' y='-30%' width='160%' height='160%'><feGaussianBlur stdDeviation='5' result='b'/><feMerge><feMergeNode in='b'/><feMergeNode in='SourceGraphic'/></feMerge></filter></defs>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#t{u})'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#g{u})'/>
<rect x='9.5' y='9.5' width='173' height='173' rx='44.5' fill='none' stroke='#ffffff' stroke-opacity='.55' stroke-width='3'/>
<svg x='44' y='44' width='104' height='104' viewBox='{vb}' fill='#ffffff' filter='url(#glow{u})'>{body}</svg></svg>"""
    if style == "aurora":
        # the system's colour sweeping into Aurora's violet and pink, a soft glow, the shape white
        return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{s}' height='{s}' viewBox='0 0 192 192'>
<defs><linearGradient id='t{u}' x1='0' y1='0' x2='1' y2='1'><stop offset='0' stop-color='{mix(c, '#ffffff', .2)}'/>
<stop offset='.6' stop-color='{c}'/><stop offset='1' stop-color='{mix(c, '#7b4dff', .55)}'/></linearGradient>
<radialGradient id='h{u}' cx='.3' cy='.2' r='.7'><stop offset='0' stop-color='#fff' stop-opacity='.45'/><stop offset='1' stop-color='#fff' stop-opacity='0'/></radialGradient>
<filter id='sh{u}' x='-20%' y='-20%' width='140%' height='140%'><feDropShadow dx='0' dy='4' stdDeviation='4' flood-color='#1a1236' flood-opacity='.45'/></filter></defs>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#t{u})'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#h{u})'/>
<svg x='44' y='44' width='104' height='104' viewBox='{vb}' fill='#ffffff' filter='url(#sh{u})'>{body}</svg></svg>"""
    if style == "calm":
        # Peter, 22 Dec: Aurora's tinted glass tiles without glow (it looked "AI"): the shape plain and crisp, a fine
        # rim, a little light along the top edge
        return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{s}' height='{s}' viewBox='0 0 192 192'>
<defs><linearGradient id='t{u}' x1='0' y1='0' x2='1' y2='1'><stop offset='0' stop-color='{c}' stop-opacity='.62'/>
<stop offset='.6' stop-color='{mix(c, '#7b4dff', .45)}' stop-opacity='.34'/><stop offset='1' stop-color='#5a3fd0' stop-opacity='.40'/></linearGradient>
<linearGradient id='g{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='#fff' stop-opacity='.14'/><stop offset='.3' stop-color='#fff' stop-opacity='0'/></linearGradient></defs>
<rect x='8' y='8' width='176' height='176' rx='46' fill='#140c2e' fill-opacity='.88'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#t{u})'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#g{u})'/>
<rect x='9' y='9' width='174' height='174' rx='45' fill='none' stroke='{mix(c, '#ffffff', .55)}' stroke-opacity='.5' stroke-width='2'/>
<svg x='44' y='44' width='104' height='104' viewBox='{vb}' fill='{mix(c, '#ffffff', .82)}'>{body}</svg></svg>"""
    if style == "mix":
        # Peter's pick: C's glowing shape on dark glass, with a bit of B's colour sweep in the tile (the system's
        # colour at the top left fading into Aurora violet), and a rim in its colour
        return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{s}' height='{s}' viewBox='0 0 192 192'>
<defs><linearGradient id='t{u}' x1='0' y1='0' x2='1' y2='1'><stop offset='0' stop-color='{c}' stop-opacity='.55'/>
<stop offset='.55' stop-color='{mix(c, '#7b4dff', .5)}' stop-opacity='.28'/><stop offset='1' stop-color='#7b4dff' stop-opacity='.38'/></linearGradient>
<linearGradient id='g{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='#fff' stop-opacity='.22'/><stop offset='.45' stop-color='#fff' stop-opacity='0'/></linearGradient>
<linearGradient id='f{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='#ffffff'/><stop offset='1' stop-color='{mix(c, '#ffffff', .45)}'/></linearGradient>
<filter id='glow{u}' x='-40%' y='-40%' width='180%' height='180%'><feGaussianBlur in='SourceAlpha' stdDeviation='8' result='a'/>
<feFlood flood-color='{mix(c, '#ffffff', .2)}'/><feComposite in2='a' operator='in' result='b'/>
<feMerge><feMergeNode in='b'/><feMergeNode in='b'/><feMergeNode in='SourceGraphic'/></feMerge></filter></defs>
<rect x='8' y='8' width='176' height='176' rx='46' fill='#120b28' fill-opacity='.82'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#t{u})'/>
<rect x='8' y='8' width='176' height='176' rx='46' fill='url(#g{u})'/>
<rect x='9.5' y='9.5' width='173' height='173' rx='44.5' fill='none' stroke='{mix(c, '#ffffff', .35)}' stroke-opacity='.75' stroke-width='3'/>
<svg x='42' y='42' width='108' height='108' viewBox='{vb}' fill='url(#f{u})' filter='url(#glow{u})'>{body}</svg></svg>"""
    # "neon": no tile, the shape itself glowing in its colour on dark glass
    return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{s}' height='{s}' viewBox='0 0 192 192'>
<defs><linearGradient id='f{u}' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='{mix(c, '#ffffff', .55)}'/><stop offset='1' stop-color='{mix(c, '#ffffff', .1)}'/></linearGradient>
<filter id='glow{u}' x='-40%' y='-40%' width='180%' height='180%'><feGaussianBlur stdDeviation='9' result='b'/><feMerge><feMergeNode in='b'/><feMergeNode in='b'/><feMergeNode in='SourceGraphic'/></feMerge></filter></defs>
<rect x='8' y='8' width='176' height='176' rx='46' fill='#140d2c' fill-opacity='.72'/>
<rect x='9.5' y='9.5' width='173' height='173' rx='44.5' fill='none' stroke='{mix(c, '#ffffff', .3)}' stroke-opacity='.6' stroke-width='3'/>
<svg x='40' y='40' width='112' height='112' viewBox='{vb}' fill='url(#f{u})' filter='url(#glow{u})'>{body}</svg></svg>"""


STYLES = [("calm", "Calm: no glow", "Aurora's tinted glass, crisp shapes, no glow."), ("mix", "C + B: Neon with colour", "C's glowing shapes on dark glass, with a bit of B's colour sweep in each tile."), ("glass", "A · Glass", "See-through frosted tiles in each system's colour, a bright rim and light across the top. Matches the glass menu best."),
          ("aurora", "B · Aurora colour", "Solid tiles: each system's colour sweeping into Aurora violet, with a soft shine. Bold and easy to tell apart."),
          ("neon", "C · Neon", "Dark glass tiles, the shape itself glowing in the system's colour. Calm and night-like, a bit harder to read small.")]


def lab(out):
    sample = ["nds", "gba", "snes", "n64", "psx", "psp", "favorites", "recently-played", "storeapps", "rocknixdsstore", "files", "gear"]
    bg = ("radial-gradient(60% 55% at 85% 0%,#7b4dff77,transparent 70%),radial-gradient(55% 60% at 5% 100%,#ff5fb444,transparent 70%),"
          "linear-gradient(180deg,#140d2c,#0e0a20)")
    cards = ""
    for key, title, note in [x for x in STYLES if x[0] in ("calm", "mix")]:
        icons = "".join(f"<div class='i{' sel' if k == 0 else ''}'>{icon_html(s, key, 74)}</div>" for k, s in enumerate(sample))
        pick = " pick" if key == "calm" else ""
        tag = "<span class='tag'>your pick</span>" if key == "calm" else ""
        cards += f"<div class='card{pick}'>{tag}<h2>{html.escape(title)}</h2><div class='scr' style='background:{bg}'>{icons}</div><p>{html.escape(note)}</p></div>"
    open(out, "w").write(f"""<!doctype html><html><head><meta charset='utf-8'><style>
body{{margin:0;padding:22px;background:#0b0a14;color:#efeaff;font:600 15px/1.4 -apple-system,sans-serif;width:1360px}}
h1{{font-size:24px;margin:0 0 4px}} .lead{{color:#b9b0d9;margin:0 0 18px}}
.row{{display:flex;gap:18px}} .card{{background:#151322;border:2px solid #2a2640;border-radius:18px;padding:14px;width:420px}}
.card.pick{{border-color:#7be08a}} .tag{{background:#7be08a;color:#0b1a0e;font-weight:800;font-size:12px;padding:2px 8px;border-radius:99px}}
h2{{font-size:17px;margin:8px 0}} p{{color:#c9c1e6;font-size:13.5px;margin:10px 0 0}}
.scr{{border-radius:10px;padding:14px;display:grid;grid-template-columns:repeat(4,1fr);gap:14px 10px;justify-items:center}}
.i{{width:74px;height:74px;border-radius:22px}} .i.sel{{outline:3px solid #ffd86b;outline-offset:3px;box-shadow:0 0 18px #ffd86b80}}
</style></head><body><h1>Aurora OS icons: pick a style</h1>
<p class='lead'>The same 12 icons three ways, on the real Aurora background (yellow frame = selected). Pick a letter, or mix.</p>
<div class='row'>{cards}</div></body></html>""")


def shoot(markup, path, px):
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "i.html")
        open(f, "w").write(f"<!doctype html><html><body style='margin:0;background:transparent'>{markup}</body></html>")
        subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--default-background-color=00000000",
                        f"--window-size={px},{px}", f"--screenshot={path}", "file://" + f],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def build(style, out):
    os.makedirs(out, exist_ok=True)
    for sid in COLOURS:
        if sid == "pad":
            continue
        shoot(icon_html(sid, style, N), os.path.join(out, sid + ".png"), N)
    print("wrote", len(COLOURS) - 1, "icons to", out)


if __name__ == "__main__":
    if sys.argv[1] == "lab":
        lab(sys.argv[2])
    else:
        build(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else OUT)
