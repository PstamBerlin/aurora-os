#!/usr/bin/env python3
# Starlight: the boot animation's still layers and the logo, smooth (no pixel art), drawn with headless Chrome.
# Replaces tools/make-splash.mjs's pictures for Starlight. Same positions as src/splash.cpp (CSS px of a 640x480
# panel, x1.6 on the RG DS Plus), but the word, LOADING and the logo are drawn at the panel's own resolution
# (word-<size>.png, loading-<size>.png, logo-<size>.png) and src/splash.cpp draws them 1:1, with their soft edges.
#
#   python3 -I tools/make-aurora-splash.py [out dir]      (default: ui/assets/splash and ui/assets/banana)
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPLASH = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "ui/assets/splash")
BANANA = os.path.join(ROOT, "ui/assets/banana")
FONTS = os.path.join(ROOT, "system/rootfs/usr/share/banana/themes/aurora/fonts")
CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")

FACE = f"""
@font-face {{ font-family: Unbounded; src: url('file://{FONTS}/Unbounded-ExtraBold.ttf'); }}
@font-face {{ font-family: Manrope; src: url('file://{FONTS}/Manrope-ExtraBold.ttf'); }}
* {{ margin: 0; padding: 0; box-sizing: border-box; }}
html, body {{ background: transparent; overflow: hidden; }}
"""

SKY_TOP = ("radial-gradient(55% 60% at 18% 8%, #8a5cffaa, transparent 70%),"
           "radial-gradient(45% 55% at 88% 22%, #ff5fb466, transparent 70%),"
           "radial-gradient(60% 45% at 50% 108%, #3fd0ff55, transparent 70%), linear-gradient(180deg, #1a1036, #120c28)")
SKY_BOT = ("radial-gradient(60% 55% at 85% 0%, #7b4dff77, transparent 70%),"
           "radial-gradient(55% 60% at 5% 100%, #ff5fb444, transparent 70%), linear-gradient(180deg, #140d2c, #0e0a20)")

# the logo: three aurora ribbons, violet, pink and butter (Peter, 22 Dec: the four-pointed star looked "AI"; no glow)
def logo_svg(px):
    return f"""<svg xmlns='http://www.w3.org/2000/svg' width='{px}' height='{px}' viewBox='0 0 100 100'>
<path d='M10 60 C26 26 44 70 60 40 S84 20 92 26' fill='none' stroke='#8a5cff' stroke-width='11' stroke-linecap='round'/>
<path d='M10 72 C28 42 46 82 62 54 S84 38 92 42' fill='none' stroke='#ff7cc3' stroke-width='8' stroke-linecap='round'/>
<path d='M10 82 C30 60 48 90 64 68 S84 58 92 59' fill='none' stroke='#ffd86b' stroke-width='5' stroke-linecap='round'/></svg>"""

def shoot(html, path, w, h, scale):
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "p.html")
        open(f, "w").write(f"<!doctype html><html><head><style>{FACE}</style></head><body>{html}</body></html>")
        png = os.path.join(d, "p.png")
        subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files",
                        "--default-background-color=00000000", f"--window-size={w},{h}", f"--force-device-scale-factor={scale}",
                        f"--screenshot={png}", "file://" + f], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.replace(png, path)

# the old menu's own pictures (the kept backup): the status bar's name chip and the console drawn under a card, over
# ROCKNIXDS's, where BananaOS's banana and name were (ui/assets/overrides, and the copy in ui/assets/rnds)
def old_menu():
    for scale, suffix in ((1, "@1x"), (1.6, "@1.6x")):
        chip = f"""<div style='width:134px;height:20px;display:flex;align-items:center;justify-content:center;gap:4px'>
  {logo_svg(18)}<span style='font:800 10px/20px Unbounded;letter-spacing:1px;color:#fff;text-shadow:0 1px 0 #000'>STAR<span style='color:#ffd86b'>LIGHT</span></span></div>"""
        shots = [("logo", chip, 134, 20)]
        for pal, body, edge, ink, inner in (("dark", "#1a1230", "#cfc4ff", "#f3efff", "#241a40"),
                                            ("light", "#e6defc", "#6a55b8", "#1a1236", "#d9cdfb")):
            screws = "".join(f"<circle cx='{x}' cy='{y}' r='5' fill='none' stroke='{edge}' stroke-width='1.5'/>"
                             f"<path d='M{x-3} {y}h6M{x} {y-3}v6' stroke='{edge}' stroke-width='1.5'/>" for x, y in ((24, 22), (184, 20), (536, 22), (481, 70)))
            art = f"""<div style='position:relative;width:560px;height:172px'><svg width='560' height='172' style='position:absolute'>
  <rect x='1.5' y='1.5' width='557' height='200' rx='20' fill='{body}' stroke='{edge}' stroke-width='2'/>
  <path d='M214 1 V20 Q214 28 222 28 H338 Q346 28 346 20 V1' fill='#0b0718' stroke='{edge}' stroke-width='2'/>
  <rect x='7' y='52' width='12' height='50' rx='6' fill='#0b0718' stroke='{edge}' stroke-width='1.5'/>
  <rect x='421' y='44' width='120' height='160' rx='10' fill='{inner}' stroke='{edge}' stroke-opacity='.5'/>
  <path d='M272 56h16l-8 10z' fill='{ink}' opacity='.6'/>{screws}</svg>
  <div style='position:absolute;left:0;width:560px;top:80px;display:flex;justify-content:center;align-items:center;gap:12px'>
    {logo_svg(44)}<span style='font:800 24px Unbounded;letter-spacing:4px;color:{ink}'>STAR<span style='color:#ffb84d'>LIGHT</span></span></div></div>"""
            shots.append(("console-" + pal, art, 560, 172))
        for name, art, w, h in shots:
            for folder in ("overrides", "rnds"):
                shoot(art, os.path.join(ROOT, "ui/assets", folder, name + suffix + ".png"), w, h, scale)

def main():
    for scale, size in ((1, 640), (1.6, 1024)):
        top = f"<div style='width:640px;height:480px;background:{SKY_TOP}'></div>"
        # the console: a frosted glass slab at the bottom with its slot (the mouth at 260,316 120x28, as splash.cpp's
        # CART_X / CLIP_Y expect), STARLIGHT on it, the power light off
        bot = f"""<div style='position:relative;width:640px;height:480px;background:{SKY_BOT}'>
  <div style='position:absolute;left:40px;top:322px;width:560px;height:190px;border-radius:28px;
    background:linear-gradient(180deg,#ffffff2e,#ffffff12);border:1.5px solid #ffffff55'></div>
  <div style='position:absolute;left:40px;top:322px;width:560px;height:60px;border-radius:28px 28px 0 0;
    background:linear-gradient(180deg,#ffffff26,#ffffff00)'></div>
  <div style='position:absolute;left:260px;top:316px;width:120px;height:28px;border-radius:9px;background:#0b0718;
    border:2px solid #ffffff70;box-shadow:inset 0 6px 8px #000a'></div>
  <div style='position:absolute;left:409px;top:336px;width:14px;height:10px;border-radius:3px;background:#3a2a4a;border:1.5px solid #ffffff50'></div>
  <div style='position:absolute;left:0;width:640px;top:396px;text-align:center;font:800 17px Unbounded;letter-spacing:4px;color:#f3efffd0'>STAR<span style='color:#ffd86b'>LIGHT</span></div>
  <div style='position:absolute;left:0;width:640px;top:424px;text-align:center;font:800 9px Manrope;letter-spacing:2px;color:#c4bbe480'>PETER STAM</div>
</div>"""
        # the slot's front lip, drawn over the cartridge as it goes in (126 x 22 at 257,325)
        lip = """<div style='position:relative;width:126px;height:22px'><div style='position:absolute;left:3px;top:0;width:120px;height:19px;
  border-radius:0 0 9px 9px;background:#0b0718;border:2px solid #ffffff70;border-top:0'></div>
  <div style='position:absolute;left:0;top:0;width:126px;height:3px;border-radius:2px;background:#ffffff90'></div></div>"""
        # the cartridge: frosted glass with an aurora label and the logo
        cart = f"""<div style='position:relative;width:100px;height:104px;border-radius:12px 12px 4px 4px;
  background:linear-gradient(180deg,#f4efff,#d9cdfb);border:1.5px solid #ffffffcc'>
  <div style='position:absolute;left:30px;top:6px;width:40px;height:3px;border-radius:2px;background:#1a123630'></div>
  <div style='position:absolute;left:8px;top:14px;width:84px;height:70px;border-radius:8px;overflow:hidden;background:{SKY_TOP}'>
    <div style='position:absolute;left:19px;top:12px'>{logo_svg(46)}</div></div>
  <div style='position:absolute;left:0;width:100px;top:88px;text-align:center;font:800 7px Unbounded;letter-spacing:1px;color:#1a123699'>STARLIGHT</div></div>"""
        for pal in ("dark", "light"):			# Aurora is always dark: the light palette gets the same pictures
            shoot(top, f"{SPLASH}/{pal}-{size}-top.png", 640, 480, scale)
            shoot(bot, f"{SPLASH}/{pal}-{size}-bot.png", 640, 480, scale)
            shoot(lip, f"{SPLASH}/{pal}-{size}-lip.png", 126, 22, scale)
        shoot(cart, f"{SPLASH}/cart-{size}.png", 100, 104, scale)
        # the logo the boot animation drops in (96 CSS px)
        shoot(f"<div style='width:96px;height:96px'>{logo_svg(96)}</div>", f"{SPLASH}/logo-{size}.png", 96, 96, scale)
        # the word and LOADING as masks (white on black; a letter is a run of columns with ink, so they're spaced)
        shoot("<div style='width:640px;height:46px;background:#000;color:#fff;text-align:center;font:800 34px/46px Unbounded;"
              "letter-spacing:5px'>STARLIGHT</div>", f"{SPLASH}/word-{size}.png", 640, 46, scale)
        shoot("<div style='width:640px;height:18px;background:#000;color:#fff;text-align:center;font:800 13px/18px Manrope;"
              "letter-spacing:4px'>LOADING</div>", f"{SPLASH}/loading-{size}.png", 640, 18, scale)
    # the logo everywhere else (the status bar's chip, Settings): the same star at the sizes the menu asks for
    for px in (16, 20, 24, 32, 48):
        shoot(f"<div style='width:{px}px;height:{px}px'>{logo_svg(px)}</div>", f"{BANANA}/banana-{px}.png", px, px, 1)
    old_menu()
    print("done")

if __name__ == "__main__":
    main()
