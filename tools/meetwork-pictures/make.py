#!/usr/bin/env python3
# The pictures that Meetwork's visitors bring a piece of: each is a drawing in SVG (NAME.js beside this file, 1024 x 1536),
# made here into its two halves, one for each screen. Needs Playwright and Chrome, Pillow.
#	python3 make.py [NAME...]
import io, os, sys
from PIL import Image
from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "../../system/rootfs/usr/share/banana/themes/aurora/home/meetwork")
names = sys.argv[1:] or sorted(f[:-3] for f in os.listdir(HERE) if f.endswith(".js"))
with sync_playwright() as p:
    chrome = p.chromium.launch(channel="chrome")
    for name in names:
        page = chrome.new_page(viewport={"width": 1024, "height": 1536})
        page.on("pageerror", lambda e: sys.exit(f"{name}: {e}"))
        page.set_content("<!doctype html><style>body{margin:0}svg{display:block}</style><body></body>")
        page.add_script_tag(path=os.path.join(HERE, name + ".js"))
        whole = Image.open(io.BytesIO(page.screenshot())).convert("RGB")
        for half, y in (("top", 0), ("bottom", 768)):
            whole.crop((0, y, 1024, y + 768)).save(os.path.join(OUT, f"{name}-{half}.jpg"), quality=92, subsampling=0)
    chrome.close()
