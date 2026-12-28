#!/usr/bin/env python3
"""The menu inside a game, in the three emulators that have one of their own: SuperDrastic, BananaDS and BananaFront.
Their menu.c are copies of one design. This takes the drawing out and puts Starlight's in (ui/pause), and writes the
patches the image build applies:

    python3 -I tools/aurora-menus.py superdrastic path/to/its/menu.c     (as upstream has it, after our other patches)

What a menu does stays theirs: pausing the game, its saves, the buttons. Their packages copy ui/pause beside menu.c.
"""
import difflib, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent / "buildroot/patches"
WHERE = {
    "superdrastic": ("src/menu.c", "0002-aurora-our-own-menu-in-the-game.patch"),
    "bananads": ("bananads/src/menu.c", "0014-aurora-our-own-menu-in-the-game.patch"),
    "bananafront": ("src/menu.c", "0001-aurora-our-own-menu-in-the-game.patch"),
}
FONTS = "/usr/share/banana/themes/aurora/fonts/Manrope-"


def change(s, which):
    def once(old, new):
        nonlocal s
        if s.count(old) != 1:
            raise SystemExit(f"{which}: {s.count(old)} times: {old[:90]}")
        s = s.replace(old, new)

    def cut(start, end, new=""):
        nonlocal s
        a = s.index(start)
        b = s.index(end, a)
        s = s[:a] + new + s[b:]

    sd = which == "superdrastic"
    own = {"superdrastic": "#define AURORA_SD\n", "bananads": "", "bananafront": "#define AURORA_BF\n"}[which]
    # the colours: the look's
    cut("/* ---------- colours", "/* ---------- drawing: XRGB8888", f'#include "aurora_look.h"   /* Starlight: its colours */\n{own}\n')
    if sd:
        s = re.sub(r"    \{ const char \*t = getenv\(\"DSFLIP_MENU_THEME\"\);.*\n", "", s)
    # the pixel pictures, and every page drawn with them
    cut("static void dotbox(", "/* ---------- text (stb_truetype)")
    a, b = s.index("/* ---------- top panel ---------- */"), s.index("/* the latest achievements, read" if sd else "/* RetroAchievements (ra.c)")
    s = s[:a] + s[b:]
    cut("static void draw_top(void) {", "/* ---------- bottom panel ---------- */")
    cut("static void keycap(", "/* the Hotkeys page's rows" if not sd else "/* ---------- the Hotkeys page")
    cut("static void draw_header(", "static void show(int i) {", '#include "aurora_pause.h"   /* Starlight: every page */\n\n')
    # its movements
    a = s.index("static void redraw(void) {")
    b = s.index("\n}\n", a)
    top = "if (!single) { draw_top(); au_show(0); } dirty_top = 0;" if which == "bananafront" else "draw_top(); au_show(0); dirty_top = 0;"
    s = s[:a] + """static void redraw(void) {
    if (!dirty_bot && (mq_moving || (mq_wake_at && mq_now() >= mq_wake_at))) dirty_bot = 1;   /* a marquee's next step */
    au_notice();
    if (dirty_top) { """ + top + """ }
    else if (au_moving(0)) au_show(0);
    if (dirty_bot) { mq_moving = 0; mq_wake_at = 0; draw_bottom(); au_picked(); au_show(1); dirty_bot = 0; }
    else if (au_moving(1)) au_show(1);""" + s[b:]
    once("static void close_menu(void) { open_ = 0; }", "static void close_menu(void) { au_leave(); open_ = 0; }")
    # the letters: Manrope first, the lists one longer
    for name, face in (("med", "ExtraBold"), ("reg", "Bold")):
        s, n = re.subn(r"(const char \*const %s\[\] = \{ )" % name, r'\g<1>"%s%s.ttf",\n        ' % (FONTS, face), s)
        s, m = re.subn(r"(font_load\(&F_%s, %s, )(\d+)\)" % (name.upper(), name), lambda k: f"{k[1]}{int(k[2]) + 1})", s)
        if n != 1 or m != 1:
            raise SystemExit(f"{which}: fonts {n} {m}")
    # the clicks
    once('"/usr/share/banana/rnds/sounds/%s"', '"/usr/share/banana/themes/aurora/pause/%s"')
    if not sd:
        cut("/* ROCKNIXDS's card:", "void bmenu_fps(int", '#include "aurora_popups.h"\n')
        cut("static const char *const PX_STAR", "typedef struct { uint32_t *rgb;")
        s = s.replace("op_accent = C_CYAN;", "op_accent = 0;")
        # the number's card as wide as our letters need
        once('S(210) + (wide ? S(70) : 0) : wide ? S(188) : S(118), S(34)', 'S(160) + (wide ? S(70) : 0) : wide ? S(180) : S(108), S(32)')
    return s


def main():
    which, path = sys.argv[1], pathlib.Path(sys.argv[2])
    old = path.read_text()
    new = change(old, which)
    name, patch = WHERE[which]
    diff = "".join(difflib.unified_diff(old.splitlines(True), new.splitlines(True), "a/" + name, "b/" + name, n=3))
    (ROOT / which / patch).write_text("Starlight's own menu inside a game (tools/aurora-menus.py wrote this; the drawing is in ui/pause)\n\n" + diff)
    path.write_text(new)


if __name__ == "__main__":
    main()
