#!/usr/bin/env python3
"""The pictures of Aurora OS's home screen: the icons' models (models.html), the small buttons and the scenery.

    python3 tools/aurora-art/make.py            all of them
    python3 tools/aurora-art/make.py files mail only these models

Run on a PC with Python's playwright and Pillow, and Chrome; the image build only copies what this wrote. The
scenery is saved as how much of each colour a pixel has (red: the app's light colour, green: its strong one, blue:
the far hills' highlight, alpha: white; the rest is the paper), so home.cpp can colour it for any app and look.
"""
import base64, io, pathlib, sys
from PIL import Image, ImageChops, ImageFilter
from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent.parent / "system/rootfs/usr/share/banana/themes/aurora/home"

HOME = ("files", "settings", "mail", "buddies", "consoles", "folder", "apps", "power", "card")

GRAD = """<defs><linearGradient id="gP" x2="1" y2="1"><stop stop-color="#ff8fb4"/><stop offset="1" stop-color="#e2458f"/></linearGradient>
<linearGradient id="gV" x2="1" y2="1"><stop stop-color="#b98cff"/><stop offset="1" stop-color="#6a3fdc"/></linearGradient>
<linearGradient id="gB" x2="1" y2="1"><stop stop-color="#5cc4ff"/><stop offset="1" stop-color="#5a5cf0"/></linearGradient>
<linearGradient id="gY" x2="1" y2="1"><stop stop-color="#ffd44f"/><stop offset="1" stop-color="#ff8a3d"/></linearGradient>
<linearGradient id="gR" x2="1" y2="1"><stop stop-color="#ff8a8f"/><stop offset="1" stop-color="#e2455b"/></linearGradient>
<linearGradient id="gG" x2="1" y2="1"><stop stop-color="#a9a3c4"/><stop offset="1" stop-color="#6f6790"/></linearGradient>
<linearGradient id="gE" x2="1" y2="1"><stop stop-color="#6fe08a"/><stop offset="1" stop-color="#1f9d74"/></linearGradient></defs>"""
TOOLS = {  # (drawn in a square of 24)
    "home": '<path d="M12 3.2 21 11a1 1 0 0 1-.7 1.8H19V19a2 2 0 0 1-2 2h-3v-5a2 2 0 0 0-4 0v5H7a2 2 0 0 1-2-2v-6.2H3.7A1 1 0 0 1 3 11z" fill="url(#gG)" stroke="url(#gG)" stroke-width="1.5" stroke-linejoin="round"/>',
    "consoles": '<rect x="2" y="6" width="20" height="13" rx="5.5" fill="url(#gB)"/><path d="M7.5 9.5v6M4.5 12.5h6" stroke="#fff" stroke-width="2" stroke-linecap="round"/><circle cx="15" cy="14" r="1.5" fill="#fff"/><circle cx="18.3" cy="11" r="1.5" fill="#fff"/>',
    "buddies": '<circle cx="16" cy="9.5" r="6" fill="url(#gV)"/><circle cx="9.5" cy="13.5" r="8" fill="url(#gP)" stroke="#fff" stroke-width="1.6"/><circle cx="6.9" cy="12" r="1.3" fill="#fff"/><circle cx="12.1" cy="12" r="1.3" fill="#fff"/><path d="M6.300 15.800c1.500 2.200 4.900 2.200 6.400 0" stroke="#fff" stroke-width="1.700" fill="none" stroke-linecap="round"/>',
    "files": '<path d="M2.500 7a3 3 0 0 1 3-3h4l2.500 2.500h6.500a3 3 0 0 1 3 3V17a3 3 0 0 1-3 3h-13a3 3 0 0 1-3-3z" fill="url(#gY)"/><path d="M2.500 11h19v6a3 3 0 0 1-3 3h-13a3 3 0 0 1-3-3z" fill="#fff" opacity=".38"/>',
    "settings": '<g fill="url(#gG)">' + "".join(f'<rect x="10" y="1.800" width="4" height="6" rx="1.500" transform="rotate({a} 12 12)"/>' for a in range(0, 360, 45)) + '<circle cx="12" cy="12" r="7.600"/></g><circle cx="12" cy="12" r="3.200" fill="#fff"/>',
    "power": '<circle cx="12" cy="12" r="9.500" fill="url(#gR)"/><path d="M8.600 8.700a4.900 4.900 0 1 0 6.800 0M12 6.500v5" stroke="#fff" stroke-width="2.100" fill="none" stroke-linecap="round"/>',
    "bigger": '<rect x="5" y="5" width="14" height="14" rx="3.500" fill="#6a6c84"/>',
    "smaller": "".join(f'<rect x="{x}" y="{y}" width="8" height="8" rx="2.300" fill="#6a6c84"/>' for x in (3, 13) for y in (3, 13)),
}
W = 'stroke="#fff" stroke-width="2.3" fill="none" stroke-linecap="round" stroke-linejoin="round"'


def tile(g, body):
    return f'<rect x="1" y="1" width="22" height="22" rx="6.6" fill="url(#g{g})"/>{body}'


PAUSE = {  # the menu inside a game (ui/pause): white signs on coloured tiles, in the same square of 24
    "play": tile("E", '<path d="M9 7.200v9.600a.6.6 0 0 0 .9.500l7.800-4.800a.6.6 0 0 0 0-1L9.900 6.700a.6.6 0 0 0-.9.500z" fill="#fff" stroke="#fff" stroke-width="1.200" stroke-linejoin="round"/>'),
    "save": tile("B", f'<path d="M12 5.500v8M8.700 10.600l3.300 3.300 3.300-3.300M6.500 14.500v2.200a1.800 1.800 0 0 0 1.800 1.800h7.400a1.800 1.800 0 0 0 1.800-1.800v-2.200" {W}/>'),
    "load": tile("V", f'<path d="M12 13.900v-8M8.700 8.900 12 5.600l3.300 3.300M6.500 14.500v2.200a1.800 1.800 0 0 0 1.800 1.800h7.400a1.800 1.800 0 0 0 1.800-1.800v-2.200" {W}/>'),
    "quick": tile("G", f'<path d="M6 8.500h12M6 15.500h12" {W}/><circle cx="9.500" cy="8.500" r="2.600" fill="#fff"/><circle cx="14.500" cy="15.500" r="2.600" fill="#fff"/>'),
    "restart": tile("Y", f'<path d="M17.500 12a5.500 5.500 0 1 1-1.800-4.100M17.500 5.200v3.600h-3.600" {W}/>'),
    "more": tile("Y", "".join(f'<circle cx="{x}" cy="12" r="1.900" fill="#fff"/>' for x in (7, 12, 17))),
    "quit": tile("R", f'<path d="M8.600 8.700a4.900 4.900 0 1 0 6.800 0M12 6.300v5.200" {W}/>'),
    "volume": tile("B", f'<path d="M5.500 10.200v3.600h2.300l3.200 2.700V7.500l-3.200 2.700z" fill="#fff" stroke="#fff" stroke-width="1.200" stroke-linejoin="round"/><path d="M14 9.700a3.300 3.300 0 0 1 0 4.600M16.300 7.500a6.300 6.300 0 0 1 0 9" {W.replace("2.3", "1.9")}/>'),
    "sun": tile("Y", '<circle cx="12" cy="12" r="3.600" fill="#fff"/>' + "".join(f'<rect x="11" y="4.600" width="2" height="2.800" rx="1" fill="#fff" transform="rotate({a} 12 12)"/>' for a in range(0, 360, 45))),
    "mic": tile("P", f'<rect x="9.600" y="4.800" width="4.800" height="8.600" rx="2.400" fill="#fff"/><path d="M7 11.500a5 5 0 0 0 10 0M12 16.700v2.300" {W.replace("2.3", "1.9")}/>'),
    "cheats": tile("V", '<path d="m12 5.200 2 4.300 4.700.6-3.500 3.200.9 4.700-4.100-2.300L7.900 18l.9-4.700-3.500-3.200 4.700-.6z" fill="#fff" stroke="#fff" stroke-width="1.200" stroke-linejoin="round"/>'),
    "option": tile("G", f'<path d="M6 12h12" {W}/><circle cx="12" cy="12" r="3" fill="#fff"/>'),
}
PLAIN = ("home", "bigger", "smaller")  # on the grey tabs: no white edge

SCENE = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 640 480" width="1024" height="768" style="display:block">
<linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop stop-color="{b}"/><stop offset=".75" stop-color="{a}"/></linearGradient>
<radialGradient id="melt" cx=".5" cy=".47" r=".56" gradientTransform="translate(0 .02) scale(1 .96)"><stop offset=".4" stop-color="#fff"/><stop offset="1" stop-color="#000"/></radialGradient>
<mask id="mm"><rect width="640" height="480" fill="url(#melt)"/></mask><rect width="640" height="480" fill="#000"/>
<g mask="url(#mm)"><rect width="640" height="480" fill="url(#sky)"/><circle cx="490" cy="120" r="38" fill="{w}" opacity="{moon}"/>
<g fill="{w}" opacity="{cloud}"><path d="M90 170a26 26 0 0 1 6-51 40 40 0 0 1 74-8 30 30 0 0 1 12 59z"/><path d="M430 215a20 20 0 0 1 4-40 32 32 0 0 1 60-5 23 23 0 0 1 8 45z"/></g>
<path fill="{b}" d="M0 330q90-90 190-30t190-25 260 30v175H0z"/><path fill="{h}" fill-opacity=".3" d="M0 330q90-90 190-30t190-25 260 30v175H0z"/>
<path fill="{b}" d="M0 372q170-60 330-14t310-22v144H0z"/></g></svg>"""

COZY = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 640 480" width="1024" height="768" style="display:block">
<linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#4a2c7c"/><stop offset="1" stop-color="#f59a7c"/></linearGradient><rect width="640" height="480" fill="url(#s)"/>
""" + "".join(f'<circle cx="{x}" cy="{y}" r="{2 + i % 3}" fill="#fff3d6" opacity=".8"/>' for i, (x, y) in enumerate(((60, 90), (150, 130), (250, 75), (395, 100), (470, 150), (585, 85), (540, 205), (90, 215)))) + """
<circle cx="545" cy="120" r="34" fill="#ffe7b5"/><path fill="#8a4f93" d="M0 330q130-90 300-30t340-50v230H0z"/><path fill="#5b3480" d="M0 385q180-70 340-15t300-35v145H0z"/>
<g transform="translate(52 296)"><path fill="#3c2157" d="M58 2h12v24H58zM0 34 42 0l42 34v52H0z"/><path fill="#ffc861" d="M14 44h18v18H14zM52 44h18v18H52z"/></g>
""" + "".join(f'<path fill="#3c2157" d="M{x} {y - 70}l26 62h-20v22h-12v-22h-20z"/>' for x, y in ((500, 330), (560, 300), (590, 365))) + "".join(f'<circle r="4" cx="{x}" cy="{y}" fill="#ffe27a" opacity=".9"/>' for x, y in ((180, 350), (260, 400), (430, 380), (600, 250), (330, 240))) + "</svg>"


def sticker(im, edge, shadow=0):
    """a white edge round the picture's shape, as a cut-out sticker has"""
    a = im.getchannel("A")
    wide = a
    for _ in range(edge):
        wide = wide.filter(ImageFilter.MaxFilter(3))
    wide = wide.filter(ImageFilter.GaussianBlur(1))
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    if shadow:
        s = ImageChops.offset(wide, 0, shadow).filter(ImageFilter.GaussianBlur(shadow))
        out.paste(Image.new("RGBA", im.size, (42, 28, 102, 255)), mask=s.point(lambda v: v * 60 // 255))
    white = Image.new("RGBA", im.size, (255, 255, 255, 0))
    white.putalpha(wide)
    return Image.alpha_composite(Image.alpha_composite(out, white), im)


def save(im, name):
    im.save(OUT / name, optimize=True)


def main():
    only = sys.argv[1:]
    (OUT / "consoles").mkdir(parents=True, exist_ok=True)
    with sync_playwright() as p:
        b = p.chromium.launch(channel="chrome")
        page = b.new_page(viewport={"width": 1024, "height": 768})
        page.goto((HERE / "models.html").as_uri())
        for name in page.evaluate("names()"):
            console = name.startswith("c-")
            if (only and name not in only) or not (console or name in HOME):
                continue
            size = 384 if console else 512
            turn = "0,0" if name == "card" else "-.42,.22"
            raw = page.evaluate(f"shot({name!r},{size * 2},{turn})").split(",")[1]
            im = Image.open(io.BytesIO(base64.b64decode(raw))).convert("RGBA").resize((size, size), Image.LANCZOS)
            save(im, f"consoles/{name[2:]}.png" if console else f"{name}.png")
            if name == "files":
                save(sticker(im, 9, 6).resize((256, 256), Image.LANCZOS), "files-tile.png")
        if not only:
            draw = b.new_page(viewport={"width": 1024, "height": 768}, device_scale_factor=1)

            def svg(text, w, h):
                draw.set_content(f'<body style="margin:0;background:none">{text}</body>')
                return Image.open(io.BytesIO(draw.screenshot(clip={"x": 0, "y": 0, "width": w, "height": h}, omit_background=True))).convert("RGBA")

            for name, body in TOOLS.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1.500 -1.500 27 27" width="288" height="288">{GRAD}{body}</svg>', 288, 288)
                save((im if name in PLAIN else sticker(im, 11, 5)).resize((96, 96), Image.LANCZOS), f"tool-{name}.png")
            (OUT.parent / "pause").mkdir(exist_ok=True)
            for name, body in PAUSE.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1.500 -1.500 27 27" width="512" height="512">{GRAD}{body}</svg>', 512, 512)
                save(im.resize((160, 160), Image.LANCZOS), f"../pause/{name}.png")
            for name, cloud, moon in (("scene", .9, .55), ("scene-night", .13, .5)):
                k = dict(cloud=cloud, moon=moon)
                rgb = svg(SCENE.format(a="#f00", b="#0f0", h="#00f", w="#000", **k), 1024, 768)
                white = svg(SCENE.format(a="#000", b="#000", h="#000", w="#fff", **k), 1024, 768)
                rgb.putalpha(white.getchannel("R"))
                save(rgb, f"{name}.png")
            svg(COZY, 1024, 768).convert("RGB").save(OUT / "cozy.jpg", quality=90)
        b.close()


if __name__ == "__main__":
    main()
