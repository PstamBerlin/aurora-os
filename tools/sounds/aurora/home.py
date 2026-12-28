#!/usr/bin/env python3
"""The song of the home screen, "Drops", and its evening: a light that floats, and single notes that fall into it here and
there, each with its ripples. Something to be in, not something to hum: no drums, no tune that asks to be listened to.
Real instruments (real.py), a circle without a gap, all in F so the tiles' short tunes fit. usage: home.py OUTDIR [evening]"""
import sys
from real import *

out, evening = sys.argv[1], sys.argv[2:] == ['evening']
C = lambda text: [[m(x) for x in c.split()] for c in text.strip().split('|')]


def breath(k, seconds, v):    # an ocarina far below its place, blown very softly: a warm choir when three play
    y = lp(note('ocarina', k, seconds, v, 2.6), 1300, 2).copy(); a = int(2.2 * SR)
    y[:a] *= (np.sin(np.linspace(0, np.pi / 2, a)) ** 2)[:, None]
    return y


def even(y, top=.22):    # a short wooden note is mostly its knock: no knock may stand out from the rest
    return y * min(1, top / (np.abs(y).max() + 1e-9))


# (the evening is as long, so one can go over into the other: fewer drops, lower ones, and nothing glitters)
s = Song(72, 20, 4, seed=12)
ch = C('F3 C4 G4 A4 E5 | D3 C4 F4 A4 E5 | Bb2 D4 F4 A4 C5 | C3 F4 G4 D5 E5 | F3 A4 C5 G5 | A2 G4 C5 E5 | Bb2 F4 A4 D5 | G2 F4 Bb4 D5 | Bb2 F4 G4 Db5 | C3 F4 G4 Bb4 D5')
fall = ['F G A C D'.split()] * 10; fall[8] = 'F G Bb Db'.split(); fall[9] = 'F G C D'.split()
for i in (0, 1, 3, 5): fall[i] = 'C G A C D'.split()    # (no F into a chord with an E on top)
where = [(0, 1.5, 3, 5.5), (.5, 2.5, 6), (1, 3.5, 4.5, 6.5), (0, 2, 5), (.5, 3, 3.5, 6), (1.5, 4, 5.5), (0, 2.5, 4.5, 6.5), (1, 3, 6), (.5, 3.5, 5), (1.5, 2, 5.5)]
for i, k in enumerate(ch):
    b = i * 2
    for j, x in enumerate(k[1:]):
        s.add('light', note('chimes', x, 6.2, .3, 2.4), s.at(b, 0) + int(j * .11 * SR), 1, -.6 + 1.2 * j / 3)
        s.add('air', breath(x + 12 if x < 64 else x, 7 * s.beat, .6), s.at(b, 0) - int(.9 * SR), 1, .5 - j * .33)
    s.add('bass', note('harp', k[0] + (12 if k[0] < 45 else 0), 5, .4, 1.5), s.at(b, 0)); s.add('keys', note('vibes', k[2], 1.8, .3, 1.2), s.at(b + 1, 1.5), 1, .3); s.add('keys', note('vibes', k[3], 1., .26, 1.), s.at(b + 1, 2.5), 1, -.2)
    for j, t in enumerate(where[i][::2] if evening else where[i]):
        n = fall[i][(i * 2 + j * 3) % len(fall[i])]; high = 5 if (i + j) % 3 else 6
        kind = ('kalimba', 'marimba', 'kalimba', 'glock')[(i + j) % 4]
        if kind == 'glock' and evening: kind = 'vibes'
        if kind == 'marimba' and evening: high -= 1
        if kind == 'glock': high = 6
        if kind == 'kalimba': high = 5
        for e in range(5): s.add('drops', even(note(kind, m(f'{n}{high}'), .8, .5 if kind != 'glock' else .3, .5)), s.at(b, 0) + int((t + e * .5) * s.beat * SR), .47 ** e, (-1) ** (j + e) * (.25 + .12 * e))
# five notes that come back once a round, very quietly, are all there is of a tune
for b, t in ((8, 'r:1 C5:1 F5:1 A5:1'), (9, 'G5:4'), (18, 'r:1 C5:1 F5:1 G5:1'), (19, 'D5:4')): s.play('tune', 'vibes', t, b, .5, 0, 0, 1.4, 1.4)
if evening:
    for x in s.tracks.values(): x[:] = lp(np.vstack([x[-SR:], x]), 2600, 1)[SR:]
s.mix(dict(light=.7, air=.14, bass=.5, keys=.6, drops=1.15, tune=.75), dict(light=.6, air=.7, bass=.15, keys=.5, drops=.5, tune=.5), out + ('/evening.wav' if evening else '/home.wav'), -25 if evening else -23)
