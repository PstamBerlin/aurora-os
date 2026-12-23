#!/usr/bin/env python3
"""Aurora OS: give the built-in DS games their own icons (32x32, written into each .nds file's banner).

    python3 tools/aurora-game-icons.py <little one atlas.png> <little one 2 atlas.png>
"""
import os, struct, sys, zlib

GAMES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "system", "rootfs", "usr", "share", "aurora", "games")


def png(path):
    """8-bit RGB, RGBA or palette PNG -> (w, h, rows of (r, g, b, a))."""
    d = open(path, "rb").read()
    at, idat, pal, trns = 8, b"", [], b""
    while at < len(d):
        n, kind = struct.unpack(">I4s", d[at:at + 8])
        c = d[at + 8:at + 8 + n]
        at += 12 + n
        if kind == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", c[:10])
            assert depth == 8 and ctype in (2, 3, 6), "unsupported PNG"
        elif kind == b"PLTE":
            pal = [tuple(c[i:i + 3]) for i in range(0, n, 3)]
        elif kind == b"tRNS":
            trns = c
        elif kind == b"IDAT":
            idat += c
    bpp = {2: 3, 3: 1, 6: 4}[ctype]
    raw, prev, rows = zlib.decompress(idat), bytearray(w * bpp), []
    for y in range(h):
        f, line = raw[y * (w * bpp + 1)], bytearray(raw[y * (w * bpp + 1) + 1:(y + 1) * (w * bpp + 1)])
        for i in range(len(line)):
            a, b, c = line[i - bpp] if i >= bpp else 0, prev[i], prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                q = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
                line[i] = (line[i] + q) & 255
        prev = line
        if ctype == 3:
            rows.append([pal[v] + (trns[v] if v < len(trns) else 255,) for v in line])
        else:
            rows.append([tuple(line[i:i + bpp]) + ((255,) if bpp == 3 else ()) for i in range(0, len(line), bpp)])
    return w, h, rows


def canvas(bg):
    img = [[None] * 32 for _ in range(32)]
    for y in range(32):
        for x in range(32):
            if min(x, 31 - x) + min(y, 31 - y) > 2:     # rounded corners
                img[y][x] = bg
    return img


def rect(img, x, y, w, h, c):
    for j in range(max(0, y), min(32, y + h)):
        for i in range(max(0, x), min(32, x + w)):
            img[j][i] = c


def sprite(img, atlas, x, y, w, h):
    """A sprite from a game's own atlas, trimmed, doubled and centred."""
    px = [[atlas[2][y + j][x + i] for i in range(w)] for j in range(h)]
    solid = [(i, j) for j in range(h) for i in range(w) if px[j][i][3] > 127]
    x0, x1 = min(i for i, _ in solid), max(i for i, _ in solid)
    y0, y1 = min(j for _, j in solid), max(j for _, j in solid)
    ox, oy = (32 - 2 * (x1 - x0 + 1)) // 2, (32 - 2 * (y1 - y0 + 1)) // 2
    for i, j in solid:
        rect(img, ox + 2 * (i - x0), oy + 2 * (j - y0), 2, 2, px[j][i][:3])


def cube(img, cx, top, r, faces):
    """An isometric block: faces = (top, left, right) colours, r = half its width."""
    for y in range(32):
        for x in range(32):
            dx, dy = x + .5 - cx, y + .5 - top
            if abs(dx) > r:
                continue
            edge = abs(dx) / 2
            if edge <= dy <= r - edge:
                img[y][x] = faces[0]
            elif r - edge < dy <= 2 * r - edge:
                img[y][x] = faces[1] if dx < 0 else faces[2]


def icons(atlas1, atlas2):
    navy, ink = (22, 18, 48), (243, 239, 255)
    one = canvas(navy)
    sprite(one, atlas1, 114, 49, 15, 17)
    two = canvas((44, 26, 88))
    sprite(two, atlas2, 208, 0, 14, 16)
    rect(two, 22, 20, 9, 11, (255, 216, 107))       # the "2"
    for x, y, w, h in ((24, 22, 5, 1), (28, 23, 1, 2), (24, 25, 5, 1), (24, 26, 1, 2), (24, 28, 5, 1)):
        rect(two, x, y, w, h, navy)
    blocks = canvas(navy)
    cube(blocks, 16, 2, 8, ((232, 212, 138), (176, 156, 88), (138, 122, 62)))         # sand on top of
    cube(blocks, 8, 14, 8, ((107, 208, 74), (138, 90, 52), (109, 70, 39)))            # grass and
    cube(blocks, 24, 14, 8, ((176, 182, 190), (123, 129, 137), (99, 104, 112)))       # stone
    deep = canvas((96, 180, 255))
    cube(deep, 16, 4, 13, ((107, 208, 74), (138, 90, 52), (109, 70, 39)))
    desk = canvas((21, 27, 48))
    rect(desk, 3, 5, 18, 22, ink)                   # a note pad
    rect(desk, 3, 5, 18, 5, (255, 179, 71))
    for y in (13, 17, 21):
        rect(desk, 6, y, 12, 2, (107, 115, 144))
    for y in range(32):                             # and a clock over its corner
        for x in range(32):
            d = (x + .5 - 22) ** 2 + (y + .5 - 21) ** 2
            if d <= 81:
                desk[y][x] = (77, 232, 232) if d > 49 else (31, 39, 69)
    rect(desk, 21, 16, 2, 6, ink)
    rect(desk, 21, 20, 5, 2, ink)
    moon = canvas(navy)
    disc = lambda cx, cy, r, c: [rect(moon, x, y, 1, 1, c) for y in range(32) for x in range(32)
                                 if (x + .5 - cx) ** 2 + (y + .5 - cy) ** 2 <= r * r]
    teal, pink, gold, pale = (104, 232, 200), (255, 120, 180), (255, 216, 107), (214, 210, 255)
    rect(moon, 9, 7, 2, 6, teal)                    # Bloop's antennae
    rect(moon, 17, 7, 2, 6, teal)
    disc(9.5, 6.5, 2, pink)
    disc(18.5, 6.5, 2, gold)
    disc(14, 20, 10, teal)
    for x in (10, 18):                              # eyes shut with laughing
        for dx, dy in ((-2, 1), (-1, 0), (0, 0), (1, 1)):
            rect(moon, x + dx, 17 + dy, 1, 2, navy)
    for x, y, w in ((10, 22, 9), (11, 23, 7), (12, 24, 5), (13, 25, 3)):
        rect(moon, x, y, w, 1, navy)                # a big open smile
    rect(moon, 13, 25, 3, 1, pink)
    for x in (6, 21):
        rect(moon, x, 21, 2, 2, pink)               # cheeks
    disc(26, 8, 5.3, pale)                          # the moon
    disc(24.5, 6.5, 1.1, (150, 140, 210))
    disc(28, 10, 1, (150, 140, 210))
    return {"Moon & Bloop.nds": moon, "Little One.nds": one, "Little One 2.nds": two, "Blocks.nds": blocks, "Blocks 3D.nds": deep, "Desk.nds": desk}


def crc16(data):
    c = 0xffff
    for b in data:
        c ^= b
        for _ in range(8):
            c = c >> 1 ^ 0xa001 if c & 1 else c >> 1
    return c


def write(path, img):
    f = bytearray(open(path, "rb").read())
    at = struct.unpack_from("<I", f, 0x68)[0]
    assert at and crc16(f[at + 0x20:at + 0x840]) == struct.unpack_from("<H", f, at + 2)[0], path + ": no banner as expected"
    rgb = lambda c: (c[0] >> 3) | (c[1] >> 3) << 5 | (c[2] >> 3) << 10
    pal = [0]                                       # colour 0: see through
    for row in img:
        for c in row:
            if c is not None and rgb(c) not in pal[1:]:
                pal.append(rgb(c))
    assert len(pal) <= 16, "%s: %d colours" % (path, len(pal) - 1)
    bits = bytearray(512)
    for y in range(32):
        for x in range(32):
            if img[y][x] is not None:
                i = pal.index(rgb(img[y][x]), 1)
                o = ((y // 8) * 4 + x // 8) * 32 + (y % 8) * 4 + (x % 8) // 2
                bits[o] |= i << 4 if x & 1 else i
    f[at + 0x20:at + 0x220] = bits
    f[at + 0x220:at + 0x240] = struct.pack("<16H", *(pal + [0] * (16 - len(pal))))
    struct.pack_into("<H", f, at + 2, crc16(f[at + 0x20:at + 0x840]))
    open(path, "wb").write(f)


if __name__ == "__main__":
    for name, img in icons(png(sys.argv[1]), png(sys.argv[2])).items():
        write(os.path.join(GAMES, name), img)
        print("icon:", name)
