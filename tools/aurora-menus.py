#!/usr/bin/env python3
# Aurora OS: the emulators' in-game menus (BananaDS's, BananaFront's and SuperDrastic's src/menu.c, copies of one
# design) in Aurora's look: Aurora's colours, Manrope instead of the pixel font, and the small icons drawn smooth.
# Used to write buildroot/patches/{bananads,bananafront,superdrastic}/*aurora*.patch:
#   python3 -I tools/aurora-menus.py <menu.c> <bananads|bananafront|superdrastic>     (edits the file in place)
import re, sys

AURORA = {   # BananaOS's banana palette -> Aurora's (violet glass, butter yellow for the picked tile)
    "0x191820": "0x120c28", "0x25232b": "0x1a1236", "0x211f26": "0x1c1338", "0x4a443f": "0x5b4d86",
    "0xf1ede2": "0xf3efff", "0xa39d8e": "0xb9b0d9", "0xf0b429": "0xffd86b", "0xffe68a": "0xffe9a6",
    "0x17161c": "0x1a1236", "0x1f4645": "0x2a1f55", "0x27524f": "0x32266a", "0xa9c3c2": "0xc4bbe4",
    "0x4c6a69": "0x5b4d86", "0x3a3540": "0x3a2f60", "0x2e2b33": "0x2a2148", "0xd5cfc2": "0xe3dcf7",
    "0x6b6559": "0x7d72a6", "0x1a191f": "0x16102c", "0x24222a": "0x1e1640", "0x38333b": "0x3a2f60",
    "0xc9921f": "0xe0b84f",
}

SMOOTH = '''/* Aurora OS: the small shapes (rows of '#') drawn smooth, not as squares: each pixel of the result samples the shape
 * between its cells (bilinear) and a soft edge a little below half way rounds the steps off, antialiased (one-cell
 * lines and diagonals stay joined) */
static float bm_cell(const char *const *rows, int n, int cols, int r, int col) {
    return (r < 0 || r >= n || col < 0 || col >= cols) ? 0.0f : rows[r][col] == '#' ? 1.0f : 0.0f;
}
static void bitmap(canvas *c, const char *const *rows, int n, int x, int y, int k, uint32_t rgb) {
    int cols = (int)strlen(rows[0]);
    if (k < 2) {   /* too small to smooth: as squares */
        for (int r = 0; r < n; r++) for (int col = 0; rows[r][col]; col++)
            if (rows[r][col] == '#') fill(c, x + col * k, y + r * k, x + (col + 1) * k, y + (r + 1) * k, rgb, 1.0f);
        return;
    }
    float w = 0.08f + 0.6f / k;   /* the soft edge's half width, in cells: about one result pixel */
    for (int py = 0; py < n * k; py++) for (int px = 0; px < cols * k; px++) {
        float u = (px + 0.5f) / k - 0.5f, v = (py + 0.5f) / k - 0.5f;
        int c0 = (int)floorf(u), r0 = (int)floorf(v);
        float fu = u - c0, fv = v - r0;
        float a = bm_cell(rows, n, cols, r0, c0), b = bm_cell(rows, n, cols, r0, c0 + 1);
        float d = bm_cell(rows, n, cols, r0 + 1, c0), e = bm_cell(rows, n, cols, r0 + 1, c0 + 1);
        float val = (a + (b - a) * fu) * (1 - fv) + (d + (e - d) * fu) * fv;
        float t = (val - (0.36f - w)) / (2 * w);
        if (t <= 0) continue;
        if (t > 1) t = 1;
        blendpx(c, x + px, y + py, rgb, t * t * (3 - 2 * t));
    }
}'''
OLD_BITMAP = re.compile(r"/\* pixel art: rows of '#' scaled by an integer factor \*/\nstatic void bitmap\(canvas \*c, const char \*const \*rows, int n, int x, int y, int k, uint32_t rgb\) \{\n.*?\n\}", re.S)

MED = "/usr/share/banana/themes/aurora/fonts/Manrope-ExtraBold.ttf"
REG = "/usr/share/banana/themes/aurora/fonts/Manrope-Bold.ttf"


def main(path, which):
    s = open(path).read()
    if "Aurora OS" in s:
        raise SystemExit("already done")
    # the colours (the banana palette's values; SuperDrastic sets them in its BananaOS block)
    if which == "superdrastic":
        a, b = s.index("C_BG = 0x191820;"), s.index("C_BAROFFSEL = 0xc9921f;") + len("C_BAROFFSEL = 0xc9921f;")
        block = s[a:b]
        for k, v in AURORA.items():
            block = block.replace(k, v)
        s = s[:a] + "/* Aurora OS: Aurora's colours */ " + block + s[b:]
    else:
        n = 0
        for k, v in AURORA.items():
            pat = re.compile(r"(#define C_[A-Z0-9]+\s+)" + k + r"\b")
            s, m = pat.subn(lambda mm: mm.group(1) + v, s)
            n += m
        if n < 15:
            raise SystemExit("colours: only %d replaced" % n)
        s = s.replace("#define C_BG ", "/* Aurora OS: the menu in Aurora's colours (violet glass, butter yellow for the picked tile) */\n#define C_BG ", 1)
    # smooth icons
    s, m = OLD_BITMAP.subn(lambda _: SMOOTH, s)
    if m != 1:
        raise SystemExit("bitmap: %d" % m)
    # the fonts: Manrope first, the pixel font after it
    s, m1 = re.subn(r'(const char \*const med\[\] = \{ getenv\("[A-Z_]+"\), )', r'\g<1>"%s",   /* Aurora OS */\n        ' % MED, s)
    s, m2 = re.subn(r'(const char \*const reg\[\] = \{ )', r'\g<1>"%s",   /* Aurora OS */\n        ' % REG, s)
    if m1 != 1 or m2 != 1:
        raise SystemExit("fonts: %d %d" % (m1, m2))
    # the lists' lengths (font_load(&F, list, n))
    s, m3 = re.subn(r"font_load\(&F_MED, med, (\d+)\)", lambda mm: "font_load(&F_MED, med, %d)" % (int(mm.group(1)) + 1), s)
    s, m4 = re.subn(r"font_load\(&F_REG, reg, (\d+)\)", lambda mm: "font_load(&F_REG, reg, %d)" % (int(mm.group(1)) + 1), s)
    if m3 != 1 or m4 != 1:
        raise SystemExit("font_load: %d %d (sizeof?)" % (m3, m4))
    open(path, "w").write(s)
    print("aurora look:", which)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
