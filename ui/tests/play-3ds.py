#!/usr/bin/env python3
"""Our own 3DS player (ui/src/play) with the real core: 3DS programs run with no screens, and the pictures are looked at.

play-3ds.py <aurora-play> <azahar_libretro.so> <folder for the pictures>
Needs EGL with OpenGL ES 3.1 (Mesa's llvmpipe has it) and Pillow. The programs are ours: 3ds/aurora-test.3dsx shows
every button, stick and touch that reaches it, light.3dsx two balls in the 3DS's own lighting (3ds/source), and
Blocks 3DS is a whole game.
"""
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
PLAY, CORE, OUT = (Path(a).resolve() for a in sys.argv[1:4])
W, H = 1024, 768
GREEN, DOT, BLUE, OFF = (60, 220, 110), (255, 190, 60), (80, 150, 255), (70, 62, 110)
bad = []


def check(ok, what):
    print(("ok      " if ok else "FAILED  ") + what, flush=True)
    if not ok:
        bad.append(what)


def run(game, todo, size=(W, H), look="", more={}):
    env = dict(os.environ, AURORA_THEME=str(HERE.parent.parent / "system/rootfs/usr/share/banana/themes/aurora"),
               AURORA_LOOK=look, AURORA_ROOT="/nonexistent", **more)
    began = time.time()
    r = subprocess.run([PLAY, "--data", OUT / "data", "--bare", "%dx%d" % size, "--pictures", OUT, "--do", todo, CORE, HERE / "3ds" / game],
                       env=env, capture_output=True, text=True, timeout=600, stdin=subprocess.DEVNULL)
    print(r.stderr[-1500 if r.returncode == 0 else -20000:], "(%.0f s)" % (time.time() - began), flush=True)
    check(r.returncode == 0, f"{game}: ended by itself ({r.returncode})")
    return r.stderr


def shot(name):
    return Image.open(OUT / f"{name}.png").convert("RGB")


def close(a, b, by=40):
    return all(abs(x - y) <= by for x, y in zip(a, b))


def up(im, x, y):  # a pixel of the 3DS's upper screen: 400 x 240, whole on the panel with bars over and under it
    return im.getpixel((int((x + .5) * W / 400), int((H - W * .6) / 2 + (y + .5) * W / 400)))


def low(im, x, y):  # and of its lower one, 320 x 240, as big as the panel
    return im.getpixel((int((x + .5) * W / 320), H + int((y + .5) * H / 240)))


def square(im, i):
    return up(im, 42 + i % 7 * 52, 42 + i // 7 * 52)


def bar(im):  # how far the bar along the foot has grown (after 400 it starts over)
    return next((x for x in range(400) if not close(up(im, x, 233), DOT)), 400)


shutil.rmtree(OUT, ignore_errors=True)
OUT.mkdir(parents=True)
NAMES = ["B", "Y", "Select", "Start", "Up", "Down", "Left", "Right", "A", "X", "L", "R", "ZL", "ZR"]
steps = ["150 wait", "shot start"]
for n in NAMES:
    steps += [f"8 press {n}", f"press {n}", f"shot press-{n}", "4 wait"]
# (shot is a step of its own, with nothing held: the picture is the one before it)
steps += ["8 touch .5 .25", "shot touch", "4 wait", "8 stick 1 0", "shot stick", "4 wait", "8 cstick 0 1", "shot cstick", "4 wait",
          "shot before", "save", "4 wait", "60 wait", "shot later", "load", "4 wait", "shot loaded",
          "menu", "5 wait", "shot menu-flying", "60 wait", "shot menu", "key B", "20 wait", "shot after"]
log = run("aurora-test.3dsx", "; ".join(steps))

im = shot("start")
check(close(im.getpixel((W // 2, 20)), (0, 0, 0)) and close(up(im, 390, 10), (24, 20, 44)), "the upper screen whole, with bars")
check(all(im.getpixel((x, H)) == im.getpixel((x, H + 1)) for x in (30, 100, 200)), "nothing of the upper screen at the lower one's edge")
check(all(close(square(im, i), OFF) for i in range(14)), "nothing is held at the start")
check(close(up(im, 200, 170), OFF), "the first start: no file on its SD card yet")
for i, n in enumerate(NAMES):
    im = shot(f"press-{n}")
    lit = [NAMES[k] for k in range(14) if close(square(im, k), GREEN)]
    check(lit == [n], f"{n} arrives, and nothing else ({lit})")
check(close(low(shot("touch"), 160, 60), DOT) and not close(low(shot("touch"), 60, 180), DOT), "a touch is where the finger is")
check(close(up(shot("stick"), 130, 170), DOT), "the left stick to the right")
check(close(up(shot("cstick"), 300, 200), DOT), "the right stick down")
a, b, c = (bar(shot(n)) for n in ("before", "later", "loaded"))
check((b - a) % 400 >= 50 and (c - a + 4) % 400 <= 16, f"a save loaded puts the game back ({a}, {b}, {c})")
check(shot("menu").getpixel((W // 2, 20)) != (0, 0, 0) and shot("menu").tobytes() != shot("menu-flying").tobytes(), "the menu flies in over the game")
check((bar(shot("after")) - c) % 400 <= 45, "and the game waited meanwhile")
check("saved in slot 1" in log, "the save's size and time are said")

run("aurora-test.3dsx", "150 wait; shot second; menu; 60 wait; key Down; key A; 60 wait; key Down; key Down; key A; key Down; key A; "
    "60 wait; shot quick; key B; key B; 60 wait; shot filled")
check(close(up(shot("second"), 200, 170), BLUE), "the second start: the file it wrote is there")
im = shot("filled")
check(close(im.getpixel((W // 2, 8)), (24, 20, 44)), "the upper screen filled: no bars")

run("Blocks 3DS.3dsx", "240 wait; shot blocks-1; 8 press A; 120 wait; shot blocks-2; 60 stick 0 -1; shot blocks-3; menu; 70 wait; shot blocks-menu")
for n in ("blocks-1", "blocks-3"):
    im = shot(n)
    check(len(set(im.crop((0, 0, W, H)).resize((128, 96)).getdata())) > 20, f"{n}: a picture, not one colour")
run("Blocks 3DS.3dsx", "240 wait; shot small-blocks; menu; 70 wait; shot small-menu", (640, 480), "-night")
# only what the console's Mali-G52 can do with Mesa's Panfrost: OpenGL ES 3.1, no geometry shaders
CHIP = {"MESA_GLES_VERSION_OVERRIDE": "3.1", "MESA_EXTENSION_OVERRIDE": "-GL_EXT_geometry_shader -GL_OES_geometry_shader -GL_EXT_tessellation_shader -GL_OES_tessellation_shader"}
run("light.3dsx", "90 wait; shot light")
run("light.3dsx", "90 wait; shot chip-light", more=CHIP)
run("Blocks 3DS.3dsx", "240 wait; shot chip-1; 60 stick 0 -1; shot chip-2", (640, 480), more=CHIP)
if bad:
    print(f"{len(bad)} checks failed")
    sys.exit(1)
for n in ("light", "chip-light"):
    im = shot(n)
    check(sum(up(im, 60, 90)) > sum(up(im, 130, 160)) + 100, f"{n}: the left ball is lit from the upper left {up(im, 60, 90)} {up(im, 130, 160)}")
    check(sum(up(im, 90, 120)) != sum(up(im, 310, 120)), f"{n}: and the right one's normal map does something")
# without geometry shaders the light has to fall the same way: es31.patch in tools/azahar
a, b = (shot(n).crop((0, 0, W, H)) for n in ("light", "chip-light"))
far = sum(max(abs(p - q) for p, q in zip(x, y)) > 16 for x, y in zip(a.getdata(), b.getdata())) * 100 / (W * H)
check(far < 1, "the same light as with all of OpenGL ES 3.2 (%.2f %% of the picture differs)" % far)
check(len(set(shot("chip-1").resize((160, 240)).crop((0, 0, 160, 120)).getdata())) > 20, "a whole game with no more than the console's graphics chip can do")
print(f"{len(bad)} checks failed" if bad else "all checks passed")
sys.exit(bool(bad))
