#!/usr/bin/env python3
"""The songs of Starlight's own apps: each has a room of its own to be in, all of them quieter company than a game's music.
Real instruments (real.py), our own melodies, circles without a gap, mostly around F like the home song (home.py).
usage: apps.py OUTDIR settings|files|mail|buddies|consoles|badges|media|friends"""
import sys
from real import *

out, which = sys.argv[1], sys.argv[2]
C = lambda text: [[m(x) for x in c.split()] for c in text.strip().split('|')]
SHAKER = 'Shaker, Small/Mid_ShakerHighFaster_%s_rr1.wav'


def breath(k, seconds, v):    # an ocarina far below its place, blown very softly: a warm choir when three play
    y = lp(note('ocarina', k, seconds, v, 2.6), 1300, 2).copy(); a = int(2.2 * SR)
    y[:a] *= (np.sin(np.linspace(0, np.pi / 2, a)) ** 2)[:, None]
    return y


def low(s, k, at, v, long=1.):    # a soft bass: a marimba's body with a harp's string
    s.add('bass', lp(note('marimba', k, long, v), 480, 1), at); s.add('bass', note('harp', k, long * 1.2, v * .7, .4), at, .7)


if which == 'settings':    # climbs one step of the scale after the other, a gear more each time round, then lets go again
    s = Song(92, 16, 4, seed=21)
    ch = C('F3 A3 C4 E4 | G3 Bb3 D4 F4 | A3 C4 E4 G4 | Bb3 D4 F4 A4 | C4 E4 G4 Bb4 | Bb3 D4 F4 A4 | A3 C4 E4 G4 | G3 C4 D4 F4') * 2
    for b, k in enumerate(ch):
        more = b // 4
        low(s, k[0] - 12 if k[0] - 12 >= 41 else k[0], s.at(b, 0), .55, 1.6)
        for j, x in enumerate(k): s.add('keys', note('vibes', x, 2.4, .4, .9), s.at(b, 0) + int(j * .03 * SR), 1, -.3 + j * .2)
        # the gears: a pattern of three against the four, so it turns without marching
        for e in range(8):
            if more: s.add('gears', note('marimba', k[(e * 2 + b) % 3 + 1] + 12, .35, .5 if e % 3 == 0 else .26, .15), s.at(b, e / 2), 1, -.35 + .1 * (e % 3))
            if more in (2, 3) and e % 3 == 1: s.add('gears', note('kalimba', k[(e + b) % 3 + 1] + 12, .4, .3, .2), s.at(b, e / 2 + .25), .8, .4)
        if more: s.add('tick', hit('Woodblock/wood_click_pp_rr%d.wav' % (1 + b % 3), 500), s.at(b, 1), .35, -.4); s.add('tick', hit('Woodblock/wood_click_pp_rr1.wav', 500), s.at(b, 3), .25, .4)
        if b % 8 == 4: s.add('far', note('chimes', k[3] + 12, 3, .4, 1.6), s.at(b, 0), 1, .3)
    s.mix(dict(bass=.7, keys=.75, gears=.75, tick=.4, far=.5), dict(bass=.05, keys=.4, gears=.25, tick=.3, far=.8), out + '/settings.wav', -23)

if which == 'files':    # a quiet room with wooden drawers: a harp thinks aloud, something small is put away now and then
    s = Song(76, 14, 4, seed=22)
    ch = C('D3 A3 C4 F4 | D3 A3 C4 F4 | Bb2 F3 A3 D4 | Bb2 F3 A3 D4 | F3 C4 E4 A4 | C3 G3 Bb3 E4 | A2 G3 C4 E4 | D3 A3 C4 F4 | G2 F3 Bb3 D4 | C3 F3 Bb3 D4 | F3 C4 E4 G4 | Bb2 F3 A3 D4 | G2 F3 Bb3 D4 | A2 G3 Bb3 E4')
    says = {0: 'r:1 A4:.5 C5:.5 D5:2', 2: 'r:1 F4:.5 A4:.5 D5:2', 4: 'r:.5 A4:.5 C5:1 G5:2', 6: 'r:1 E5:1 C5:2', 8: 'r:1 D5:.5 F5:.5 A5:2', 10: 'r:.5 G5:.5 E5:1 C5:2', 12: 'r:1 F5:1 D5:2'}
    for b, k in enumerate(ch):
        low(s, k[0], s.at(b, 0), .5, 2.)
        for j, x in enumerate(k[1:]): s.add('harp', note('harp', x + 12, 2.2, .42, .8), s.at(b, .5 + j * .5), 1, -.3 + .3 * j)
        if b in says: s.play('says', 'vibes', says[b], b, .5, .15, 0, 1.3, 1.2)
        elif b % 4 == 1: s.add('wood', hit('Slit Drum/LogDrumHi_MedM_v1_rr1_Sum.wav'), s.at(b, 2), .5, -.4); s.add('wood', hit('Slit Drum/LogDrumLo_MedM_v1_rr1_Sum.wav'), s.at(b, 2.75), .5, -.3)
        elif b % 4 == 3: s.add('wood', hit('Woodblock/wood_click_pp_rr2.wav', 300), s.at(b, 1.5), .5, .4); s.add('wood', hit('Woodblock/wood_click_pp_rr3.wav', 300), s.at(b, 1.75), .35, .45)
    s.mix(dict(bass=.7, harp=.8, says=.8, wood=.3), dict(bass=.08, harp=.35, says=.5, wood=.5), out + '/files.wav', -23)

if which == 'mail':    # three to a bar, light as a letter: a chime writes a line, a kalimba writes back
    s = Song(126, 32, 3, seed=23)
    ch = C('F3 A3 C4 G4 | F3 A3 C4 G4 | D3 F3 A3 C4 | D3 F3 A3 C4 | Bb2 F3 A3 D4 | Bb2 F3 A3 D4 | C3 G3 Bb3 E4 | C3 F3 Bb3 D4 | F3 A3 C4 G4 | A2 G3 C4 E4 | Bb2 F3 A3 D4 | Bb2 F3 G3 Db4 | F3 A3 C4 G4 | D3 F3 Bb3 D4 | C3 F3 Bb3 D4 | C3 E3 Bb3 D4') * 2
    lines = {0: 'C5:1 F5:1 A5:1', 1: 'G5:3', 4: 'D5:1 F5:1 C6:1', 5: 'A5:3', 8: 'C5:1 F5:1 A5:1', 9: 'E5:3', 10: 'F5:1 A5:1 D6:1', 11: 'Db6:3', 12: 'C6:2 A5:1', 14: 'G5:3'}
    back = {2: 'r:1 A5:1 F5:1', 3: 'C5:3', 6: 'r:1 E5:1 G5:1', 7: 'F5:3', 13: 'r:1 F5:1 D5:1', 15: 'r:1 C5:1 E5:1'}
    for b, k in enumerate(ch):
        low(s, k[0], s.at(b, 0), .5, 1.2)
        for e in (1, 2):
            for j, x in enumerate(k[1:]): s.add('harp', note('harp', x + 12, .7, .36 if e == 1 else .28, .3), s.at(b, e) + int(j * .012 * SR), 1, -.25 + .25 * j)
        half = b % 16
        if half in lines: s.play('says', 'chimes' if b < 16 else 'vibes', lines[half], b, .5, .2, 0, 1.4, 1.2)
        if half in back: s.play('says', 'kalimba', back[half], b, .5, -.3, 0, 1.2, .8)
        if b >= 16 and b % 4 == 3: s.add('far', hit('Triangles/Triangle1_Hit_v1_rr1_Mid.wav', 2500), s.at(b, 0), .25, .4)
    s.mix(dict(bass=.6, harp=.7, says=.9, far=.25), dict(bass=.05, harp=.3, says=.5, far=.7), out + '/mail.wav', -23)

if which == 'consoles':    # a small parade past the shelf: log drums walk, two bongos skip, an ocarina whistles along
    s = Song(104, 16, 4, .08, seed=24)
    ch = C('F2 A3 C4 D4 | F2 A3 C4 D4 | Bb2 A3 D4 F4 | C3 Bb3 E4 G4 | F2 A3 C4 E4 | D3 A3 C4 F4 | G2 Bb3 D4 F4 | C3 Bb3 D4 F4 | D3 A3 C4 F4 | A2 G3 C4 E4 | Bb2 A3 D4 F4 | F2 A3 C4 E4 | G2 Bb3 D4 F4 | Eb3 G3 Bb3 D4 | C3 Bb3 D4 F4 | C3 Bb3 E4 G4')
    tune = {0: 'C5:.5 F5:1 G5:.5 A5:1 r:1', 1: 'r:.5 A5:.5 G5:.5 F5:.5 D5:2', 2: 'D5:.5 F5:1 A5:.5 G5:1 r:1', 3: 'r:2 E5:1 G5:1', 4: 'C5:.5 F5:1 G5:.5 A5:1 r:1', 5: 'r:.5 C6:.5 A5:.5 G5:.5 F5:2', 6: 'D5:.5 F5:.5 G5:1 A5:1 G5:1', 7: 'F5:3 r:1'}
    middle = {8: 'r:1 F5:1.5 A5:1.5', 9: 'G5:2 r:2', 10: 'r:1 D5:1.5 F5:1.5', 11: 'E5:2 r:2', 12: 'r:1 Bb4:1 D5:1 F5:1', 13: 'G5:1.5 F5:.5 D5:2', 14: 'r:1 F5:1 G5:1 A5:1', 15: 'G5:3 r:1'}
    for b, k in enumerate(ch):
        fifth = k[0] + 7
        for e, x, v in ((0, k[0], .75), (2, fifth, .6), (3.5, k[0] + 12 if k[0] < 45 else fifth, .35)): low(s, x, s.at(b, e), v, .7)
        for e in (1, 3):
            for x in k[1:]: s.add('keys', note('marimba', x + 12 if x < 57 else x, .3, .42, .15), s.at(b, e), 1, -.25)
        for e, w, v in ((0, 'Slit Drum/LogDrumLo_MedM_v1_rr1_Sum.wav', .7), (2, 'Slit Drum/LogDrumHi_MedM_v1_rr1_Sum.wav', .5), (1.5, 'Bongos/BongoH_Hit1_v1_rr1_Mid.wav', .3), (2.5, 'Bongos/BongoH_Hit1_v1_rr2_Mid.wav', .3), (3.5, 'Bongos/BongoL_Hit1_v1_rr1_Mid.wav', .4)): s.add('drums', hit(w), s.at(b, e), v, .2)
        for e in range(8): s.add('air', hit(SHAKER % ('Down', 'Up')[e % 2], 3500), s.at(b, e / 2), (.3, .12, .4, .14)[e % 4], .35)
        if b in tune: s.play('tune', 'ocarina', tune[b], b, .55, .05, 0, .85, .15)
        if b in middle: s.play('tune', 'vibes', middle[b], b, .7, .1, 0, 1.1, .6)
    s.mix(dict(bass=.65, keys=.45, drums=.3, air=.13, tune=.6), dict(bass=.05, keys=.2, drums=.2, air=.1, tune=.35), out + '/consoles.wav', -23)

if which == 'badges':    # proud, but quietly: a rising call, answered higher each time, over a warm floor
    s = Song(88, 16, 4, seed=25)
    ch = C('Bb2 F3 D4 F4 | C3 G3 E4 G4 | A2 E3 C4 G4 | D3 A3 C4 F4 | Bb2 F3 D4 A4 | C3 G3 Bb3 E4 | F3 C4 E4 A4 | F3 C4 Eb4 A4') * 2
    call = {0: 'F4:.5 Bb4:.5 D5:.5 F5:2.5', 1: 'r:2 G5:1 E5:1', 2: 'E4:.5 A4:.5 C5:.5 G5:2.5', 3: 'r:2 F5:1 A5:1', 4: 'F5:.5 A5:.5 D6:3', 5: 'C6:1.5 Bb5:.5 G5:2', 6: 'A5:4'}
    for b, k in enumerate(ch):
        low(s, k[0], s.at(b, 0), .6, 1.8)
        for j, x in enumerate(k[1:]):
            s.add('warm', breath(x + 12 if x < 64 else x, 3.6 * s.beat, .6), s.at(b, 0) - int(.3 * SR), 1, -.3 + .3 * j)
            for e in (0, 2): s.add('harp', note('harp', x + (12 if e else 0), 1.4, .4, .6), s.at(b, e) + int(j * .07 * SR), 1, .3 - .3 * j)
        if b % 8 in call: s.play('call', 'vibes' if b < 8 else 'chimes', call[b % 8], b, .6, 0, 0, 1.3, 1.)
        if b % 8 == 6: s.play('glitter', 'glock', 'r:1 A6:.25 C7:.25 F7:.5 r:2', b, .4, .3, 0, 1.5, .8)
    s.mix(dict(bass=.65, warm=.14, harp=.6, call=.9, glitter=.4), dict(bass=.06, warm=.6, harp=.35, call=.45, glitter=.7), out + '/badges.wav', -23)

if which == 'friends':    # two who know each other well: an ocarina says something, a kalimba has an answer, and now and then both at once
    s = Song(96, 16, 4, .06, seed=27)
    ch = C('F2 A3 C4 E4 | D3 A3 C4 F4 | Bb2 F3 A3 D4 | C3 G3 Bb3 E4 | F2 A3 C4 G4 | A2 G3 C4 E4 | Bb2 F3 A3 D4 | C3 F3 Bb3 D4 | D3 F3 A3 C4 | A2 G3 C4 E4 | Bb2 F3 A3 D4 | F2 A3 C4 E4 | G2 F3 Bb3 D4 | Bb2 F3 G3 Db4 | F2 A3 C4 G4 | C3 F3 Bb3 D4')
    one = {0: 'r:.5 C5:.5 F5:1 A5:2', 2: 'r:.5 D5:.5 F5:1 G5:2', 4: 'r:.5 C5:.5 F5:1 A5:.5 C6:1.5', 6: 'A5:1 F5:.5 G5:2.5', 9: 'r:1 E5:.5 G5:.5 C6:2', 11: 'r:1 A5:.5 G5:.5 E5:2', 14: 'r:.5 C5:.5 F5:1 G5:2'}
    two = {1: 'r:1 A5:.5 F5:.5 D5:2', 3: 'r:1 G5:.5 E5:.5 C5:2', 5: 'r:1 E5:.5 G5:.5 A5:2', 7: 'r:1.5 D5:.5 F5:2', 8: 'r:.5 F5:.5 A5:1 C6:2', 10: 'r:.5 D5:.5 F5:1 A5:2', 12: 'r:.5 D5:.5 F5:.5 Bb5:2.5', 13: 'r:1 G5:.5 F5:.5 Db5:2', 15: 'r:1 G5:.5 F5:2.5'}
    both = {12: 'r:.5 Bb4:.5 D5:.5 F5:2.5', 14: 'r:.5 A4:.5 C5:1 E5:2'}
    for b, k in enumerate(ch):
        for e, x, v in ((0, k[0], .7), (2.5, k[0] + 7 if k[0] < 48 else k[0] - 5, .45)): low(s, x, s.at(b, e), v, 1.3)
        for e, v in ((1, .42), (2, .3), (3.5, .32)):
            for j, x in enumerate(k[1:]): s.add('pluck', note('harp', x + 12, .8, v, .3), s.at(b, e) + int(j * .012 * SR), 1, -.3 + .3 * j)
        for e in range(8): s.add('air', hit(SHAKER % ('Down', 'Up')[e % 2], 3500), s.at(b, e / 2), (.25, .1, .34, .12)[e % 4], .35)
        if b in one: s.play('one', 'ocarina', one[b], b, .5, -.4, 0, .9, .2)
        if b in two: s.play('two', 'kalimba', two[b], b, .6, .4, 0, 1.2, .8)
        if b in both: s.play('one', 'vibes', both[b], b, .5, 0, 0, 1.2, .9)
    s.mix(dict(bass=.6, pluck=.6, air=.12, one=.5, two=.85), dict(bass=.05, pluck=.25, air=.1, one=.4, two=.4), out + '/friends.wav', -23)

if which == 'buddies':    # Starfolks: low-key and a little latin, by a very small band. A vibraphone says a few notes, waits,
    # and somebody answers. The same few words come back again and again, which is what stays
    s = Song(98, 24, 4, seed=8)
    A = C('F2 A3 C4 E4 G4 | F2 A3 C4 E4 G4 | G2 Bb3 D4 F4 A4 | C3 Bb3 D4 F4 A4 | F2 A3 C4 E4 G4 | D3 F3 A3 C4 D4 | G2 Bb3 D4 F4 A4 | C3 Bb3 D4 E4 A4')
    B = C('Bb2 A3 C4 D4 F4 | Bb2 A3 C4 D4 F4 | A2 G3 C4 E4 | D3 F3 A3 C4 D4 | G2 Bb3 D4 F4 A4 | Bb2 G3 Db4 F4 | F2 A3 C4 E4 G4 | C3 Bb3 D4 F4 G4')
    for b, k in enumerate(A + B + A):
        part = b // 8; fifth = k[0] + 7 if k[0] + 7 < 57 else k[0] - 5
        for e, x, v in ((0, k[0], .75), (1.5, fifth, .4), (2, fifth, .6), (3.5, k[0], .4)): s.add('bass', lp(note('marimba', x, .9, v), 420, 1), s.at(b, e)); s.add('bass', lp(note('harp', x, .9, v * .8, .25), 900, 1), s.at(b, e), .8)
        # the plucked chord on the soft beats, two bars to a pattern
        for e, v in (((.5, .5), (1.5, .42), (3, .5)) if b % 2 == 0 else ((0, .42), (1, .5), (2.5, .5))):
            for j, x in enumerate(k[1:]): s.add('pluck', note('harp', x + 12 if x < 58 else x, .55, v, .22), s.at(b, e) + int(j * .008 * SR), 1, -.35 + j * .05)
        for e in range(8): s.add('air', hit('Shaker, Small/Mid_ShakerHighFaster_%s_rr%d.wav' % (('Down', 'Up')[e % 2], 1 + b % 2), 4000), s.at(b, e / 2), (.35, .14, .3, .2)[e % 4], .35)
        for e in ((0, 1.5, 3) if b % 2 == 0 else (1, 2)): s.add('air', lp(hit('Claves/Claves1_Hit_v1_rr1_Mid.wav', 600), 4500, 1), s.at(b, e), .13 if part else 0, -.4)
        if part == 1:
            for j, x in enumerate(k[1:]): s.add('warm', breath(x + 12 if x < 58 else x, 3.8 * s.beat, .6), s.at(b, 0) - int(.3 * SR), 1, -.3 + .2 * j)
    says = {0: 'r:.5 C5:.5 E5:.5 G5:1 r:1.5', 1: 'r:4', 2: 'r:.5 D5:.5 F5:.5 A5:1 r:1.5', 3: 'r:4', 4: 'r:.5 C5:.5 E5:.5 G5:1 r:.5 A5:1', 5: 'C6:2 r:2', 6: 'r:.5 A5:.5 F5:.5 D5:1 r:1.5', 7: 'E5:1.5 D5:.5 r:2'}
    answers = {1: 'r:1.5 A5:.5 G5:2', 3: 'r:1.5 G5:.5 F5:2', 5: 'r:2.5 E5:.5 G5:1', 7: 'r:2.5 C5:.5 D5:1'}
    middle = {0: 'r:.5 F5:.5 A5:.5 C6:2.5', 2: 'r:.5 E5:.5 G5:.5 C6:1.5 A5:1', 4: 'r:.5 D5:.5 F5:.5 A5:2.5', 5: 'Bb5:1.5 G5:.5 F5:2', 6: 'r:.5 E5:.5 G5:1 A5:2'}
    for part, d in ((0, says), (1, middle), (2, says)):
        for b, t in d.items(): s.play('says', 'vibes', t, part * 8 + b, .62, .1, 0, 1.15, .7)
    for part, kind, up in ((0, 'kalimba', 12), (2, 'chimes', 0)):
        for b, t in answers.items(): s.play('answers', kind, t, part * 8 + b, .5, -.3, up, 1.1, .8)
    s.mix(dict(bass=.6, pluck=.5, air=.17, warm=.12, says=1.0, answers=.62), dict(bass=.04, pluck=.18, air=.08, warm=.5, says=.3, answers=.45), out + '/buddies.wav', -22)

if which == 'media':    # the player with nothing playing: a quiet trio in the corner, chords, a strolling bass, a breath of shaker
    s = Song(80, 24, 4, .1, seed=6)
    ch = C('''F2 A3 E4 G4 C5 | F2 A3 E4 G4 C5 | D3 F3 C4 E4 A4 | D3 F3 C4 E4 A4 | Bb2 D4 F4 A4 C5 | Bb2 D4 F4 A4 C5 | G2 F4 Bb4 D5 | C3 F4 G4 D5 |
      A2 G4 C5 E5 | D3 F4 A4 C5 | G2 F4 Bb4 D5 | C3 E4 Bb4 D5 | F2 A3 E4 G4 C5 | F2 A3 E4 G4 C5 | Bb2 F4 A4 D5 | Bb2 F4 G4 Db5 |
      F2 A3 E4 G4 C5 | F2 A3 E4 G4 C5 | D3 F3 C4 E4 A4 | D3 F3 C4 E4 A4 | Bb2 D4 F4 A4 C5 | Bb2 Db4 F4 G4 | C3 F4 G4 Bb4 | C3 F4 G4 Bb4''')
    for b, k in enumerate(ch):
        low = k[0] if k[0] < 48 else k[0]
        for e, x, v in ((0, low, .8), (1.5, low, .45), (2, low + 7, .65), (3.5, low + (12 if b % 2 else 7), .4)): s.add('bass', lp(note('marimba', x, 1., v), 500, 1), s.at(b, e), 1); s.add('bass', note('harp', x, 1.2, v * .7, .4), s.at(b, e), .7)
        for e, v in (((.5, .42), (2.5, .34)) if b % 2 == 0 else ((0, .4), (1.5, .3), (3, .24))):
            for j, x in enumerate(k[1:]): s.add('keys', note('vibes', x if x > 52 else x + 12, 1.6, v, .7), s.at(b, e) + int(j * .012 * SR), 1, -.3 + j * .2)
        for e in range(8): s.add('air', hit('Shaker, Small/Mid_ShakerHighFaster_%s_rr1.wav' % ('Down', 'Up')[e % 2], 3500), s.at(b, e / 2), (.3, .1, .55, .1)[e % 4], .3)
        if b % 2: s.add('wood', lp(hit('Cajon/Cajon_hit1_mp_rr1.wav'), 300, 1), s.at(b, 2.5), .3)
    # a few words now and then, with long silences between
    for b, text in ((2, 'E5:1.5 C5:.5 D5:2'), (6, 'r:1 D5:.5 F5:.5 G5:2'), (10, 'r:.5 A5:1 G5:.5 F5:2'), (14, 'r:1 A5:.5 C6:1 A5:1.5'), (15, 'G5:4'), (19, 'r:.5 E5:.5 G5:1 C5:2'), (22, 'r:1 D5:.5 F5:.5 G5:2')):
        s.play('words', 'kalimba' if b in (6, 14, 15, 22) else 'chimes', text, b, .5, .1, 0, 1.2, 1.)
    s.mix(dict(bass=.6, keys=.9, air=.14, wood=.3, words=1.0), dict(bass=.05, keys=.4, air=.1, words=.55), out + '/media.wav', -23)
