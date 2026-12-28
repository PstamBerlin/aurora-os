#!/usr/bin/env python3
"""More songs for Starlight's home screen, each a circle that loops without a gap: Bubbles (light and bouncy, bossa bass),
Moonrise (slow, an ocarina over bells) and Weekend (the happy one, swinging). Warm seventh and ninth chords, soft round
sounds, and one borrowed minor chord in each, which is what makes it a little wistful. Our own melodies.
usage: menus.py OUTDIR bubbles|moonrise|weekend (make.py does it)"""
import os, sys
WHICH = sys.argv[2]
os.environ['SONG_BPM'], os.environ['SONG_BARS'] = {'bubbles': ('96', '16'), 'moonrise': ('80', '16'), 'weekend': ('112', '24')}[WHICH]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instruments import *

s = E8 / SR    # an eighth note, in seconds


def drop(k):    # rises quickly to its note, like a real drop of water
    f0 = hz(k); t = T(.5); f = f0 * (1 - .36 * np.exp(-t * 85)); ph = 2 * np.pi * np.cumsum(f) / SR
    return ends((np.sin(ph) + .1 * np.sin(2 * ph)) * np.exp(-t * (8 + f0 / 500)) * np.clip(t / .004, 0, 1), .003, .1)


def mallet(k, v=1):    # a wooden bar with a soft head
    f = hz(k); t = T(1.3)
    return ends((np.sin(2 * np.pi * f * t) + .22 * v * np.sin(2 * np.pi * f * 3.93 * t) * np.exp(-t * 16) + .05 * np.sin(2 * np.pi * f * 9.2 * t) * np.exp(-t * 40)) * np.exp(-t * 4.2), .002, .2)


def bell(k):
    f = hz(k); t = T(2.4)
    return ends((np.sin(2 * np.pi * f * t) + .22 * np.sin(2 * np.pi * f * 2.003 * t) * np.exp(-t * 2) + .06 * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t * 14)) * np.exp(-t * 2) * np.clip(t / .006, 0, 1), .003, .4)


def chip(k, d):    # a small rounded square wave, as from an old handheld with a blanket over it
    f = hz(k); t = T(d + .1); w = f * (1 + .004 * np.sin(2 * np.pi * 5.5 * t) * np.clip((t - .15) / .2, 0, 1)); ph = 2 * np.pi * np.cumsum(w) / SR
    x = sum(np.sin(h * ph) / h ** 1.5 for h in (1, 3, 5, 7)) + .3 * np.sin(2 * ph)
    return ends(lp(x, 3200) * np.clip(t / .008, 0, 1) * (.45 + .55 * np.exp(-t * 5)) * np.clip((d + .1 - t) / .08, 0, 1), .004, .03)


N = ('pads', 'keys', 'lead', 'second', 'drops', 'bass', 'drums')
tr = {n: Track() for n in N}


def sing(tune, play, track, vol, pan=0, echoes=0, gap=3, keep=.35):
    for bar, line in enumerate(tune.strip().split('\n')):
        for w in line.split():
            if w == '-': continue
            e, n, d = w.split(':')
            for i in range(echoes + 1):
                tr[track].add(play(m(n), int(d) * s), at(bar, 0) + at(0, int(e)) + int(i * gap * E8), vol * keep ** i * (1.08 if int(e) % 4 == 0 else .95), pan if not i else .6 * (-1) ** i)


def chords(text):    # a bar each: the bass note, then the chord
    return [[m(x) for x in c.split()] for c in text.strip().split('|')]


def pads(ch, vol, bars=1):
    for b, c in enumerate(ch):
        x = pad(c[1:], s * 8); i = (at(b, 0) - int(.35 * SR) + np.arange(len(x[0]))) % L
        for q in (0, 1): np.add.at(tr['pads'].b[:, q], i, x[q] * vol)


def comp(ch, hits, vol, short):    # the keys: which eighths of a bar are played, in turn
    for b, c in enumerate(ch):
        for e in hits[b % len(hits)]:
            for j, k in enumerate(c[1:]): tr['keys'].add(epiano(k, s * short, .55), at(b, e) + int(j * .006 * SR), vol * rng.uniform(.85, 1.05), -.25 + j * .15)


def splash(ch, places, vol):    # drops where the tune leaves room, from the chord's own notes
    for b, c in enumerate(ch):
        for j, e in enumerate(places[b % len(places)]):
            k = c[1 + (b + j * 2) % (len(c) - 1)] + (24 if (b + j) % 3 else 12)
            for i in range(3): tr['drops'].add(drop(k), at(b, e) + int(i * 1.5 * E8), vol * .45 ** i, .7 * (-1) ** (b + j + i))


if WHICH == 'bubbles':
    CH = chords('''D3 F#3 A3 C#4 E4 | B2 F#3 A3 D4 | G2 F#3 A3 B3 D4 | A2 G3 B3 D4 F#4 | D3 F#3 A3 C#4 E4 | F#2 E3 A3 C#4 | G2 F#3 A3 B3 D4 | G2 E3 Bb3 D4 |
      E3 G3 B3 D4 | A2 G3 C#4 F#4 | F#2 E3 A3 C#4 | B2 F#3 A3 D4 | E3 G3 B3 D4 F#4 | G2 F3 Bb3 D4 | D3 F#3 A3 C#4 E4 | A2 G3 B3 E4''')
    TUNE = '''0:F#5:2 2:A5:1 3:B5:2 6:A5:2
1:F#5:1 2:E5:1 3:D5:3
0:B4:2 2:D5:1 3:F#5:2 6:E5:2
1:D5:1 2:E5:4
0:F#5:2 2:A5:1 3:C#6:2 6:B5:2
1:A5:1 2:E5:1 3:A5:3
0:B5:1 1:A5:1 2:F#5:1 3:D5:2 6:E5:1 7:F#5:1
0:D5:2 3:Bb4:3
0:G5:3 3:F#5:1 4:E5:2 7:D5:1
0:C#5:2 2:E5:1 3:B5:3
0:A5:3 3:F#5:1 4:E5:2 7:F#5:1
0:D5:2 2:F#5:1 3:A5:3
0:G5:1 1:A5:1 2:B5:2 5:D6:2
0:Bb5:3 3:A5:1 4:F5:2
0:E5:2 2:F#5:1 3:A5:4
2:B4:1 3:D5:1 4:E5:3'''
    sing(TUNE, lambda k, d: mallet(k), 'lead', .30, .1, 2); sing(TUNE, lambda k, d: bell(k + 12), 'second', .045, -.3)
    pads(CH, .22); comp(CH, ((1, 4, 6), (2, 5), (1, 4), (0, 3, 6)), .055, 1.4); splash(CH, ((5,), (6, 7), (5,), (0, 7), (5,), (7,), (5,), (6, 7)), .11)
    for b, c in enumerate(CH):
        fifth = c[0] + (7 if c[0] < 43 else -5)
        for e, k, d in ((0, c[0], 2.6), (3, fifth, .9), (4, fifth, 2.4), (7, c[0], .8)): tr['bass'].add(bass(k, d * s), at(b, e), .30 if e % 4 == 0 else .20)
        for e in range(8): tr['drums'].add(shaker(), at(b, e), (.035, .018, .028, .02)[e % 4], .35)
        for e in ((0, 3, 6), (2, 4))[b % 2]: tr['drums'].add(rim(), at(b, e), .035, -.35)
        for e in (0, 4): tr['drums'].add(kick(), at(b, e), .16)
elif WHICH == 'moonrise':
    CH = chords('''G2 D3 A3 B3 D4 | F#2 F#3 A3 D4 E4 | E3 G3 B3 D4 | C3 E3 G3 B3 D4 | G2 D3 A3 B3 D4 | B2 F#3 A3 D4 | C3 E3 G3 B3 D4 | C3 Eb3 G3 A3 C4 |
      A2 G3 C4 E4 | D3 G3 A3 C4 E4 | B2 F#3 A3 D4 | E3 G3 B3 D4 | A2 G3 C4 E4 | C3 Eb3 G3 A3 C4 | G2 D3 A3 B3 D4 | D3 G3 A3 C4 E4''')
    TUNE = '''0:D5:3 3:G5:3 6:A5:2
0:F#5:4 5:E5:1 6:D5:2
0:B4:3 3:D5:3 6:G5:2
0:E5:6
0:D5:3 3:G5:3 6:B5:2
0:A5:4 5:F#5:1 6:D5:2
0:E5:3 3:G5:3 6:D5:2
0:Eb5:5
0:C5:2 2:E5:2 4:G5:2 6:B5:2
0:A5:5 6:G5:2
0:F#5:3 3:A5:3 6:D6:2
0:B5:5 6:G5:2
0:E5:3 3:G5:3 6:C6:2
0:A5:4 5:G5:1 6:Eb5:2
0:D5:7
-'''
    sing(TUNE, lambda k, d: whistle(k, d * .96), 'lead', .15, 0, 1, 4, .16)
    for b, c in enumerate(CH):    # bells going up and down through the chord
        up = c[1:] + [c[2] + 12, c[1] + 12]
        for e, j in enumerate((0, 2, 3, 4, len(up) - 1, 4, 3, 2)): tr['second'].add(bell(up[j % len(up)] + 12), at(b, e), .06 * (1.15 if e % 4 == 0 else .8), .45 * (-1) ** e)
        tr['bass'].add(bass(c[0], 5.5 * s), at(b, 0), .28); tr['bass'].add(bass(c[0] + (7 if c[0] < 43 else -5), 1.8 * s), at(b, 6), .16)
    pads(CH, .42); comp(CH, ((0,), (0, 5)), .05, 6); splash(CH, ((7,), (3, 4), (7,), (6, 7)), .06)
else:
    A = 'F2 E3 A3 C4 | D3 F3 A3 C4 E4 | G2 F3 A3 Bb3 D4 | C3 E3 A3 Bb3 D4 | A2 E3 G3 C4 | D3 F#3 A3 C4 E4 | Bb2 F3 A3 C4 D4 | C3 F3 G3 Bb3 D4'
    CH = chords(A + '|' + A + '| Bb2 F3 A3 C4 D4 | A2 E3 G3 C4 | G2 F3 Bb3 D4 | F2 E3 G3 A3 C4 | Bb2 F3 A3 C4 D4 | Bb2 F3 G3 Db4 | A2 E3 G3 C4 | C3 F3 G3 Bb3 D4')
    HEAD = '''0:C5:1 1:F5:1 3:A5:1 4:G5:2 7:F5:1
1:A5:1 3:F5:1 4:D5:2
0:Bb4:1 1:D5:1 3:F5:1 4:A5:2 7:G5:1
1:E5:1 3:D5:1 4:E5:3
0:C5:1 1:E5:1 3:G5:1 4:C6:2 7:A5:1
1:F#5:1 3:A5:1 4:E5:2
'''
    TUNE = HEAD + '''0:D5:1 1:F5:1 3:A5:1 4:C6:1 5:A5:1 6:F5:1
0:G5:2 3:F5:1 4:C5:2
''' + HEAD + '''0:D5:1 1:F5:1 3:A5:1 4:D6:2 7:C6:1
1:A5:1 3:G5:1 4:F5:3
'''
    REST = '''0:D6:3 3:C6:1 4:A5:3
0:C6:3 3:A5:1 4:G5:3
0:Bb5:3 3:A5:1 4:F5:3
0:A5:3 3:G5:1 4:E5:3
0:D5:1 1:F5:1 2:A5:1 3:C6:3
0:Db6:3 3:C6:1 4:G5:3
0:C6:2 2:A5:2 4:E5:2 6:G5:2
0:F5:2 2:G5:2 4:D5:3'''
    sing(TUNE, chip, 'lead', .13, -.05, 1); sing(TUNE, lambda k, d: mallet(k), 'second', .13, .2)
    sing('-\n' * 16 + REST, lambda k, d: vibes(k, d), 'lead', .20, .05, 1)
    pads(CH, .16); comp(CH, ((1, 3, 6), (1, 4, 6)), .06, .9); splash(CH, ((6,), (6, 7), (), (7,)), .09)
    for b, c in enumerate(CH):
        third = c[0] + (3 if (c[0] + 3) % 12 in [k % 12 for k in c] else 4); fifth = c[0] + 7
        nxt = CH[(b + 1) % len(CH)][0]
        for e, k in ((0, c[0]), (2, third), (4, fifth), (6, nxt + (1 if nxt <= c[0] else -1))): tr['bass'].add(bass(k if k < 53 else k - 12, 1.7 * s), at(b, e), .27)
        for e in range(8): tr['drums'].add(shaker(.05), at(b, e), .03 if e % 2 else .018, .3)
        for e in (2, 6): tr['drums'].add(brush(), at(b, e), .11, -.1); tr['drums'].add(rim(), at(b, e), .03, .1)
        for e in ((0, 4), (0, 3, 4))[b % 2]: tr['drums'].add(kick(), at(b, e), .22)

cut = dict(zip(N, (190, 170, 240, 300, 300, 34, 40)))
wet = dict(zip(N, (.35, .35, .45, .55, .6, .02, .12)))
if WHICH == 'moonrise': wet.update(lead=.7, second=.6)
mix = 0
for i, n in enumerate(N):
    x = np.stack([wrap(lambda z: hp(z, cut[n]), tr[n].b[:, c]) for c in (0, 1)], 1)
    mix = mix + x + room(x, 2.4 if WHICH == 'moonrise' else 1.5, i + 5) * wet[n]
finish(mix, WHICH, -21.5)
