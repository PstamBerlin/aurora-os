#!/usr/bin/env python3
"""The pictures of Starlight's home screen: the icons' models (models.html), the small buttons and the scenery.

    python3 tools/aurora-art/make.py            all of them
    python3 tools/aurora-art/make.py files mail only these models
    python3 tools/aurora-art/make.py sets       only the signs of the settings and the small buttons
    python3 tools/aurora-art/make.py cut        only the stickers (stickers/*.svg: 256 wide, with nothing round them)

Run on a PC with Python's playwright and Pillow, and Chrome; the image build only copies what this wrote. The
scenery is saved as how much of each colour a pixel has (red: the app's light colour, green: its strong one, blue:
the far hills' highlight, alpha: white; the rest is the paper), so home.cpp can colour it for any app and look.
"""
import base64, io, math, pathlib, sys
from PIL import Image, ImageChops, ImageFilter
from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent.parent / "system/rootfs/usr/share/banana/themes/aurora/home"

HOME = ("files", "settings", "mail", "buddies", "consoles", "folder", "apps", "power", "card", "badges", "stickers", "media", "friends", "plaza", "plaza-tree", "plaza-lamp", "plaza-gate", "plaza-gate-open", "find")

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
    "widgets": '<rect x="2.500" y="2.500" width="9" height="9" rx="2.800" fill="url(#gP)"/><rect x="12.800" y="2.500" width="9" height="9" rx="2.800" fill="url(#gB)"/><rect x="2.500" y="12.800" width="9" height="9" rx="2.800" fill="url(#gY)"/><rect x="12.800" y="12.800" width="9" height="9" rx="2.800" fill="url(#gE)"/><path d="M17.300 15v4.600M15 17.300h4.600" stroke="#fff" stroke-width="1.700" stroke-linecap="round"/>',
    "power": '<circle cx="12" cy="12" r="9.500" fill="url(#gR)"/><path d="M8.600 8.700a4.900 4.900 0 1 0 6.800 0M12 6.500v5" stroke="#fff" stroke-width="2.100" fill="none" stroke-linecap="round"/>',
    "friends": '<rect x="2" y="3" width="15" height="11.500" rx="4.200" fill="url(#gV)"/><path d="M5 12v6l5.500-4z" fill="url(#gV)"/><circle cx="6.300" cy="8.700" r="1.200" fill="#fff"/><circle cx="9.600" cy="8.700" r="1.200" fill="#fff"/><circle cx="12.900" cy="8.700" r="1.200" fill="#fff"/><rect x="11.500" y="11" width="11" height="8.500" rx="3.600" fill="url(#gY)" stroke="#fff" stroke-width="1.400"/><path d="M17 17.600c-3-1.900-2.400-4.100-1-4.100.6 0 1 .5 1 .9 0-.4.4-.9 1-.9 1.400 0 2 2.200-1 4.100z" fill="#e2455b"/>',
    "plaza": '<path d="M12 7C9.500 3 5.500 5 5 14M12 7c2.500-4 6.500-2 7 7M12 7c-1.500-1.500-3.500 1-3.500 7M12 7c1.500-1.500 3.500 1 3.500 7" stroke="url(#gB)" stroke-width="1.700" fill="none" stroke-linecap="round"/><rect x="10.800" y="7" width="2.400" height="9" rx="1.200" fill="url(#gY)"/><path d="M2 14.500h20c0 4-3 6.500-6 6.500H8c-3 0-6-2.500-6-6.500z" fill="url(#gV)"/><ellipse cx="12" cy="14.700" rx="10" ry="2.300" fill="#7fd4ff"/>',
    "mail": '<rect x="2" y="4.500" width="20" height="15" rx="4" fill="url(#gV)"/><path d="M4.500 8l7.500 5.500L19.500 8" stroke="#fff" stroke-width="2" fill="none" stroke-linecap="round" stroke-linejoin="round"/>',
    "media": '<circle cx="12" cy="12" r="10" fill="url(#gP)"/><path d="M10 16V8.200l6-1.400v7.600" stroke="#fff" stroke-width="1.900" fill="none" stroke-linecap="round" stroke-linejoin="round"/><circle cx="8.400" cy="16" r="2" fill="#fff"/><circle cx="14.400" cy="14.500" r="2" fill="#fff"/>',
    "badges": '<path d="M7 2.500h4l2 7H9zM17 2.500h-4l-2 7h4z" fill="url(#gR)"/><circle cx="12" cy="15" r="7" fill="url(#gY)"/><path d="m12 10.800 1.300 2.600 2.800.4-2 2 .5 2.800-2.600-1.300-2.600 1.300.5-2.800-2-2 2.800-.4z" fill="#fff"/>',
    "find": '<path d="M14.800 14.800l5.400 5.400" stroke="url(#gY)" stroke-width="4" stroke-linecap="round"/><circle cx="10" cy="10" r="7.300" fill="#bfeeff" stroke="url(#gV)" stroke-width="2.800"/><path d="M6.700 9.300a3.600 3.600 0 0 1 3-2.800" stroke="#fff" stroke-width="1.700" fill="none" stroke-linecap="round"/>',
    "stickers": '<g transform="rotate(-12 12 12)"><path d="M7 3h10a4 4 0 0 1 4 4v7.500L14.500 21H7a4 4 0 0 1-4-4V7a4 4 0 0 1 4-4z" fill="url(#gV)"/><path d="M21 14.500 14.500 21v-3a3.500 3.500 0 0 1 3.500-3.500z" fill="#fff"/><path d="M21 14.500 14.500 21v-3a3.500 3.500 0 0 1 3.500-3.500z" fill="#6a3fdc" opacity=".25"/><path d="m10.800 6.200 1.500 3 3.300.500-2.400 2.300.600 3.300-3-1.600-3 1.600.600-3.300L6 9.700l3.300-.5z" fill="#ffe066" stroke="#ffe066" stroke-width="1" stroke-linejoin="round"/></g>',
    "dice": '<rect x="3" y="3" width="18" height="18" rx="5" fill="url(#gR)" transform="rotate(10 12 12)"/><g fill="#fff" transform="rotate(10 12 12)">' + "".join(f'<circle cx="{x}" cy="{y}" r="1.800"/>' for x, y in ((7.8, 7.8), (16.2, 7.8), (12, 12), (7.8, 16.2), (16.2, 16.2))) + '</g>',
    "star": '<path d="m12 2.300 3 6.200 6.800.9-5 4.700 1.300 6.800-6.100-3.300-6.100 3.300 1.300-6.800-5-4.700 6.800-.9z" fill="url(#gY)" stroke="url(#gY)" stroke-width="1.500" stroke-linejoin="round"/>',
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
T = W.replace("2.3", "1.7")
SETS = {  # the four groups of the settings, and Bluetooth
    "bluetooth": tile("V", f'<path d="M6.300 14.500v-2.200a5.700 5.700 0 0 1 11.400 0v2.200" {W}/><rect x="5" y="12.800" width="3.800" height="5.600" rx="1.700" fill="#fff"/><rect x="15.200" y="12.800" width="3.800" height="5.600" rx="1.700" fill="#fff"/>'),
    "wifi": tile("B", f'<path d="M5.500 10.200a9.200 9.200 0 0 1 13 0M8.100 13.200a5.500 5.500 0 0 1 7.800 0" {W}/><circle cx="12" cy="16.700" r="1.700" fill="#fff"/>'),
    "look": tile("P", '<path d="M12 5.200a6.900 6.900 0 1 0 0 13.800c1.500 0 1.900-1 1.500-1.900-.6-1.300.2-2.400 1.600-2.400h1.500a2.700 2.700 0 0 0 2.500-2.900A7 7 0 0 0 12 5.200z" fill="#fff"/>' + "".join(f'<circle cx="{x}" cy="{y}" r="1.200" fill="{c}"/>' for x, y, c in ((8.200, 11.700, "#ff8a3d"), (10.300, 8.400, "#7a57e0"), (14.200, 8.400, "#2fc9b2")))),
    "sleep": tile("V", '<path d="M16.900 14.300A6.300 6.300 0 0 1 9.700 6.100a.5.5 0 0 0-.7-.6 7 7 0 1 0 8.600 9.300.4.4 0 0 0-.7-.5z" fill="#fff" stroke="#fff" stroke-width=".9" stroke-linejoin="round"/><circle cx="16" cy="8" r="1.200" fill="#ffd54d"/>'),
    "system": tile("E", '<g fill="#fff">' + "".join(f'<rect x="10.600" y="5" width="2.800" height="4" rx="1" transform="rotate({a} 12 12)"/>' for a in range(0, 360, 45)) + '<circle cx="12" cy="12" r="5.100"/></g><circle cx="12" cy="12" r="2.100" fill="#38b47c"/>'),
}


def medal(g, body):
    """a coin with a wavy edge and a sign on it"""
    edge = "".join(f'<circle cx="{12 + 8.700 * math.cos(a * math.pi / 6):.3f}" cy="{12 + 8.700 * math.sin(a * math.pi / 6):.3f}" r="2.700"/>' for a in range(12))
    return f'<g fill="url(#g{g})"><circle cx="12" cy="12" r="9.300"/>{edge}</g><circle cx="12" cy="12" r="8.300" fill="#fff" opacity=".2"/>{body}'


BADGES = {  # the achievements (ui/src/menu/badges.cpp)
    "first": medal("E", '<path d="M10 8.500v7a.5.5 0 0 0 .8.400l5.400-3.500a.5.5 0 0 0 0-.8L10.800 8.100a.5.5 0 0 0-.8.400z" fill="#fff" stroke="#fff" stroke-width="1" stroke-linejoin="round"/>'),
    "hour": medal("B", f'<circle cx="12" cy="12" r="5" {T}/><path d="M12 9.200V12l2 1.300" {T}/>'),
    "ten": medal("B", f'<path d="M8.500 7h7M8.500 17h7M9.500 7c0 3 2 3.500 2 5s-2 2-2 5M14.500 7c0 3-2 3.500-2 5s2 2 2 5" {T}/><path d="M10.300 16.500h3.400l-1.700-2.200z" fill="#fff"/>'),
    "friend": medal("R", '<path d="M12 16.700c-3.400-2.300-5-4.200-5-6.200a2.600 2.600 0 0 1 5-1.100 2.600 2.600 0 0 1 5 1.100c0 2-1.600 3.900-5 6.200z" fill="#fff"/>'),
    "homemade": medal("Y", '<path d="M12 6.800 6.700 11.500h1.500v4.700a.8.8 0 0 0 .8.800h6a.8.8 0 0 0 .8-.8v-4.700h1.500z" fill="#fff" stroke="#fff" stroke-width=".8" stroke-linejoin="round"/><rect x="10.900" y="13" width="2.200" height="4" rx=".6" fill="#ff9a3d"/>'),
    "explorer": medal("E", f'<circle cx="12" cy="12" r="5.200" {T}/><path d="m14.700 9.300-1.700 3.700-3.700 1.700 1.700-3.700z" fill="#fff"/>'),
    "collector": medal("V", '<rect x="7" y="7" width="7" height="8" rx="1.500" fill="#fff" opacity=".55"/><rect x="10" y="9" width="7" height="8" rx="1.500" fill="#fff"/><rect x="11.300" y="10.300" width="4.400" height="3.300" rx=".7" fill="#8a5ce6"/>'),
    "traveller": medal("P", '<rect x="6.200" y="8.500" width="11.600" height="7.400" rx="3.300" fill="#fff"/><path d="M9.500 10.700v3M8 12.200h3" stroke="#e2458f" stroke-width="1.200" stroke-linecap="round"/><circle cx="13.900" cy="13" r=".9" fill="#e2458f"/><circle cx="15.600" cy="11.300" r=".9" fill="#e2458f"/>'),
    "museum": medal("G", '<path d="M12 6.300 6.700 9.200v1h10.600v-1z" fill="#fff" stroke="#fff" stroke-width=".6" stroke-linejoin="round"/><path d="M8.400 11.500v3.200M12 11.500v3.200M15.600 11.500v3.200" stroke="#fff" stroke-width="1.500" stroke-linecap="round"/><rect x="6.700" y="15.700" width="10.600" height="1.600" rx=".6" fill="#fff"/>'),
    "week": medal("B", '<rect x="7" y="7.700" width="10" height="9.500" rx="1.800" fill="#fff"/><path d="M9.500 6.600v2M14.500 6.600v2" stroke="#fff" stroke-width="1.400" stroke-linecap="round"/><path d="M10.200 11.200h3.700l-2.200 4.300" stroke="#5a7cf5" stroke-width="1.400" fill="none" stroke-linecap="round" stroke-linejoin="round"/>'),
    "short": medal("P", '<path d="M8.700 12 5.900 9.700v4.600zM15.300 12l2.800-2.300v4.600z" fill="#fff" stroke="#fff" stroke-width=".9" stroke-linejoin="round"/><circle cx="12" cy="12" r="3.600" fill="#fff"/><path d="M11.200 9.900c1 1.200 1 3 0 4.200M13.300 10.300c.7 1 .7 2.400 0 3.400" stroke="#f0649c" stroke-width=".9" fill="none" stroke-linecap="round"/>'),
    "air": medal("E", '<path d="M12 6.200c3 2 4.300 4 4.300 5.900a4.300 4.300 0 0 1-8.600 0c0-1.900 1.300-3.900 4.300-5.900z" fill="#fff"/><path d="M12 10.500v7.300M12 14.200l1.800-1.700" stroke="#1f9d74" stroke-width="1.100" stroke-linecap="round"/><path d="M12 16.500v1.700" stroke="#fff" stroke-width="1.500" stroke-linecap="round"/>'),
    "back": medal("Y", f'<path d="M8.300 10h5.200a3.100 3.100 0 0 1 0 6.200H9.700M10.700 7.500 8.200 10l2.500 2.500" {T}/>'),
    "buddy": medal("V", '<circle cx="12" cy="12" r="5.200" fill="#fff"/><circle cx="10.200" cy="11.200" r=".9" fill="#6a3fdc"/><circle cx="13.800" cy="11.200" r=".9" fill="#6a3fdc"/><path d="M9.900 13.700c1 1.400 3.200 1.400 4.200 0" stroke="#6a3fdc" stroke-width="1.100" fill="none" stroke-linecap="round"/>'),
    "gang": medal("R", "".join(f'<circle cx="{x}" cy="{y}" r="2.100" fill="#fff"/><path d="M{x - 3.1} {y + 6.100}a3.100 3.100 0 0 1 6.200 0z" fill="#fff"/>' for x, y in ((8.300, 9.300), (15.700, 9.300))) + '<g stroke="#ea6274" stroke-width=".8" fill="#fff"><path d="M8.100 17.800a3.900 3.900 0 0 1 7.800 0z"/><circle cx="12" cy="11.200" r="2.700"/></g>'),
}
FLAME = '<path d="M12.500 1.800c.6 3.600 6.300 5.900 6.300 12a6.800 6.800 0 0 1-13.600 0c0-2.700 1.300-4.500 2.700-5.900.2 1.500.8 2.300 1.700 2.700C9.500 6.900 10.700 3.800 12.500 1.800z" fill="url(#gR)"/><path d="M12.200 11c.4 1.900 3 2.800 3 5.500a3.200 3.200 0 0 1-6.400 0c0-2.400 2.200-3 3.400-5.500z" fill="#ffd44f"/>'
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
            turn = "0,0" if name == "card" else "0,.3" if name.startswith("plaza") else "-.42,.22"
            raw = page.evaluate(f"shot({name!r},{size * 2},{turn})").split(",")[1]
            im = Image.open(io.BytesIO(base64.b64decode(raw))).convert("RGBA").resize((size, size), Image.LANCZOS)
            save(im, f"consoles/{name[2:]}.png" if console else f"{name}.png")
            if name == "files":
                save(sticker(im, 9, 6).resize((256, 256), Image.LANCZOS), "files-tile.png")
        if not only or "sets" in only:
            draw = b.new_page(viewport={"width": 1024, "height": 768}, device_scale_factor=1)

            def svg(text, w, h):
                draw.set_content(f'<body style="margin:0;background:none">{text}</body>')
                return Image.open(io.BytesIO(draw.screenshot(clip={"x": 0, "y": 0, "width": w, "height": h}, omit_background=True))).convert("RGBA")

            for name, body in SETS.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-.5 -.5 25 25" width="640" height="640">{GRAD}{body}</svg>', 640, 640)
                save(im.resize((320, 320), Image.LANCZOS), f"set-{name}.png")
            for name, body in TOOLS.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1.500 -1.500 27 27" width="288" height="288">{GRAD}{body}</svg>', 288, 288)
                save((im if name in PLAIN else sticker(im, 11, 5)).resize((96, 96), Image.LANCZOS), f"tool-{name}.png")
        if not only or "cut" in only:
            # with a sixteenth free on every side: the rim and the shadow (ui/src/menu/stickers.cpp) come there
            draw = b.new_page(viewport={"width": 640, "height": 640})
            (OUT / "stickers").mkdir(exist_ok=True)
            for f in sorted((HERE / "stickers").glob("*.svg")):
                text = f.read_text().replace('viewBox="0 0 256 256"', 'viewBox="-16 -16 288 288" width="640" height="640"', 1)
                draw.set_content(f'<body style="margin:0;background:none">{text}</body>')
                im = Image.open(io.BytesIO(draw.screenshot(omit_background=True))).convert("RGBA")
                save(im.resize((320, 320), Image.LANCZOS), f"stickers/{f.stem}.png")
        if not only:
            draw = b.new_page(viewport={"width": 1024, "height": 768}, device_scale_factor=1)
            (OUT.parent / "pause").mkdir(exist_ok=True)
            for name, body in PAUSE.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1.500 -1.500 27 27" width="512" height="512">{GRAD}{body}</svg>', 512, 512)
                save(im.resize((160, 160), Image.LANCZOS), f"../pause/{name}.png")
            (OUT / "badges").mkdir(exist_ok=True)
            for name, body in BADGES.items():
                im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-.5 -.5 25 25" width="640" height="640">{GRAD}{body}</svg>', 640, 640)
                save(im.resize((320, 320), Image.LANCZOS), f"badges/{name}.png")
            im = svg(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1.500 -1.500 27 27" width="288" height="288">{GRAD}{FLAME}</svg>', 288, 288)
            save(sticker(im, 11, 5).resize((96, 96), Image.LANCZOS), "streak.png")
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
