#!/usr/bin/env python3
"""The short sounds of Starlight, played by real instruments (real.py): a tune for each game, one for every app of the
system when its tile is chosen, another when it opens, and the clicks. All notes are of the home songs' key (F G A C D),
so they fit whatever the music is doing. usage: short.py OUTDIR (make.py does it), or short.py OUTDIR clicks/gate-open ... for only these"""
import sys, zlib
from real import *

OUT, ONLY = sys.argv[1], sys.argv[2:]
done = {}


class Bit:    # a few notes at their own times, in seconds
    def __init__(self, length): self.x = np.zeros((int((length + 3) * SR), 2)); self.length = length

    def put(self, y, at, v=1., p=0.):
        i = int(at * SR); n = min(len(y), len(self.x) - i); self.x[i:i + n] += pan(y[:n], p) * v; return self

    def play(self, kind, text, at=0., gap=.1, v=.8, p=0., d=.6, release=.35, spread=.25):
        names = text.split()
        for i, n in enumerate(names): self.put(note(kind, m(n), d, v * (1 if i % 2 == 0 else .9), release), at + i * gap, 1, p + spread * (i / max(1, len(names) - 1) - .5))
        return self

    def hit(self, path, at=0., v=1., low=80, cut=1.4, p=0.):
        y = hit(path, low)[:int(cut * SR)].copy(); q = min(len(y), int(.12 * SR)); y[-q:] *= np.linspace(1, 0, q)[:, None]; return self.put(y, at, v, p)


def save(name, bit, level, wet=.16, size=.8):    # level: how loud its loudest quarter of a second is (dB)
    if ONLY and name not in ONLY: return
    x = bit.x; r = room(x, size, 5); x = x + r[:len(x)] * wet
    x = x[:int(bit.length * SR)]; q = int(min(.35, bit.length * .5) * SR); x[-q:] *= (np.linspace(1, 0, q) ** 1.6)[:, None]
    w = min(len(x), int(.25 * SR)); c = np.cumsum(np.r_[0, (x ** 2).mean(1)]); loud = np.sqrt((c[w:] - c[:-w]).max() / w)
    x = x * 10 ** (level / 20) / loud; top = np.abs(x).max()
    if top > .7: x = x * .7 / top
    path = f'{OUT}/{name}.wav'; os.makedirs(os.path.dirname(path), exist_ok=True)
    wavfile.write(path, SR, (x.mean(1) if name.startswith(('clicks/move', 'clicks/tick', 'clicks/bump')) else x).__mul__(32767).round().astype(np.int16))
    done[name] = (round(bit.length, 2), round(20 * np.log10(np.abs(x).max()), 1))


# ---- a game's tune. Its shape: which step of the scale, when (in sixteenths) and how long
SHAPES = [
    "0 0 2,2 2 2,3 4 2,5 6 5", "3 0 1,2 1 1,3 2 2,5 4 1,3 5 1,5 6 5", "2 0 3,3 3 1,2 4 2,0 6 2,1 8 4", "0 0 1,0 2 1,3 3 2,2 5 1,5 6 5",
    "5 0 2,4 2 2,3 4 2,2 6 1,3 7 5", "1 0 2,2 2 1,3 3 3,5 6 1,3 7 5", "0 0 1,1 1 1,2 2 1,3 3 1,5 4 2,4 6 1,5 7 4", "3 0 3,5 3 3,4 6 1,3 7 5",
    "2 0 1,3 1 1,5 2 3,3 5 1,2 6 1,3 7 5", "0 0 2,3 2 2,2 4 1,3 5 1,6 6 5", "4 0 1,3 1 1,2 2 2,1 4 1,2 5 1,0 6 5", "3 0 1,3 1 1,3 2 2,1 4 2,3 6 6",
]
SCALE = [0, 2, 4, 7, 9]
step = lambda i, base: base + 12 * (i // 5) + SCALE[i % 5]
# what a group of consoles sounds like: the instrument, its lowest F, a sixteenth in seconds, the instrument under it, a small beat
KINDS_OF_GAME = {'chip': ('kalimba', 65, .08, 'marimba', 'Woodblock/wood_click_mp.wav'), 'mallet': ('marimba', 77, .088, 'harp', 'Claves/Claves1_Hit_v1_rr1_Mid.wav'),
                 'celesta': ('glock', 89, .092, 'vibes', None), 'ocarina': ('ocarina', 77, .1, 'chimes', None), 'pluck': ('harp', 65, .084, 'marimba', None)}


def tune(name, rows, kind, turn=0, level=-21):
    play, base, s, low, beat = KINDS_OF_GAME[kind]
    notes = [tuple(int(v) for v in r.split()) for r in rows.split(',')]
    end = max(a + d for _, a, d in notes); b = Bit(end * s + .8); hold = .5 if kind == 'ocarina' else .0
    for j, (k, a, d) in enumerate(notes): b.put(note(play, step(k, base), d * s * .9 if kind == 'ocarina' else .8, .85 if a % 2 == 0 else .7, .12 if kind == 'ocarina' and j < len(notes) - 1 else .4), a * s, 1, -.2 + .4 * j / len(notes))
    root = 53 if kind != 'ocarina' else 65
    b.put(note(low, root + (0 if turn % 2 == 0 else 9), .8, .7), 0, .7); k, a, d = notes[-1]
    b.put(note(low, root + 12, .9, .65), a * s, .6, .3)
    b.put(note(low, root + 12 + {0: 7, 2: 5, 4: 3, 7: 5, 9: 3}[SCALE[k % 5]] + (0 if SCALE[k % 5] != 2 else 0), .9, .5), a * s + .02, .5, -.3)
    if beat: b.hit(beat, 0, .5, 300, .3); b.hit(beat, a * s, .4, 300, .3)
    save(name, b, level)


for n, kind in enumerate(KINDS_OF_GAME):
    for i in range(8): tune(f'tunes/{kind}-{i}', SHAPES[(n * 5 + i) % len(SHAPES)], kind, i)
for name, (kind, rows) in {    # our own games have tunes of their own
    'blocks': ('chip', "8 0 1,7 1 1,5 2 1,3 3 1,5 5 1,7 6 1,10 7 5"), 'blocks3d': ('mallet', "5 0 1,3 1 1,5 2 1,8 3 2,7 5 1,8 6 1,10 7 5"),
    'desk': ('pluck', "5 0 2,7 2 2,5 4 1,8 5 5"), 'littleone': ('chip', "3 0 2,5 2 1,3 3 1,5 4 1,7 5 1,8 6 2,5 8 1,8 9 5"),
    'littleone2': ('chip', "8 0 2,7 2 1,8 3 1,10 4 2,8 6 1,7 7 1,8 8 5"), 'moonbloop': ('ocarina', "3 0 2,7 2 2,6 4 2,5 6 2,8 8 5")}.items(): tune(f'tunes/{name}', rows, kind)

# ---- the system's own apps. First: its tile is chosen. Second: it opens
WOOD, CLAVE, SHAKE = 'Woodblock/wood_click_mp.wav', 'Claves/Claves1_Hit_v1_rr1_Mid.wav', 'Shaker, Small/Mid_Shaker_Slap_rr1.wav'
RUB, TRI, LOG, LOG2 = 'Cabasa/Cabasa1_Rub_v1_rr1_Mid.wav', 'Triangles/Triangle1_Hit_v1_rr1_Mid.wav', 'Slit Drum/LogDrumHi_MedM_v1_rr1_Sum.wav', 'Slit Drum/LogDrumLo_MedM_v1_rr1_Sum.wav'
APPS = {
    # a row of consoles, one after the other: a marimba going up, and a cartridge that clicks in
    'consoles': (Bit(1.1).play('marimba', 'F4 A4 C5 F5', 0, .09), Bit(1.3).hit(WOOD, 0, .8, 300, .3).play('marimba', 'F4 C5 F5 A5 C6', .06, .06).hit(CLAVE, .36, .5, 300, .3)),
    # somebody whistles "hello!"
    'buddies': (Bit(1.2).play('ocarina', 'A5 C6', 0, .16, .7, 0, .1, .1).play('ocarina', 'F6', .34, .1, .7, 0, .3, .2), Bit(1.4).play('ocarina', 'F5 A5 C6', 0, .11, .7, 0, .08, .08).play('ocarina', 'D6', .34, .1, .75, 0, .16, .1).play('ocarina', 'C6', .52, .1, .7, 0, .3, .2).hit('Bongos/BongoH_Hit1_v1_rr1_Mid.wav', 0, .5).hit('Bongos/BongoL_Hit1_v1_rr1_Mid.wav', .34, .5)),
    # a drawer that slides, and falls shut
    'files': (Bit(1.).play('kalimba', 'A4 C5 F5', 0, .11), Bit(1.1).hit(RUB, 0, .7, 1200, .35).hit(LOG, .2, .5).play('kalimba', 'F5 C5 A5', .22, .08)),
    # little wheels that turn: tick, tick, and a clear note
    'settings': (Bit(1.).hit(CLAVE, 0, .35, 300, .2).hit(CLAVE, .09, .3, 300, .2).play('vibes', 'C5 F5', .16, .12), Bit(1.2).hit(CLAVE, 0, .4, 300, .2).hit(CLAVE, .07, .35, 300, .2).hit(CLAVE, .14, .4, 300, .2).play('vibes', 'F5 G5 C6', .2, .08)),
    # a doorbell
    'mail': (Bit(1.5).play('chimes', 'C6 A5', 0, .2, .8, 0, 1.), Bit(1.7).play('chimes', 'A5 C6', 0, .14, .8, 0, 1.).play('glock', 'F7', .3, .1, .5)),
    # a curtain of harp strings that opens
    'media': (Bit(1.3).play('harp', 'F4 A4 C5 F5 A5', 0, .05, .8, 0, 1.), Bit(1.8).play('harp', 'F3 C4 F4 A4 C5 D5 F5 A5 C6 F6', 0, .038, .8, 0, 1.2, .5, 1.).play('vibes', 'F5', .4, .1, .6)),
    # one says hello, the other says it back
    'friends': (Bit(1.2).play('kalimba', 'C5 F5', 0, .12, .8, -.4).play('ocarina', 'F5 A5', .28, .12, .55, .4, .1, .15), Bit(1.5).play('kalimba', 'C5 F5 A5', 0, .09, .85, -.5).play('ocarina', 'A5 C6', .34, .12, .6, .5, .12, .2).play('vibes', 'F5 A5', .6, .01, .5, 0, .8)),
    # water that falls from bowl to bowl, and somebody waves from the other side
    'plaza': (Bit(1.3).play('harp', 'C6 A5 F5 C5', 0, .06, .7, 0, .9).play('ocarina', 'F5 A5', .34, .12, .5, 0, .1, .2),
        Bit(1.7).play('harp', 'F6 D6 C6 A5 G5 F5 C5', 0, .05, .75, 0, 1.1, .4, .8).play('ocarina', 'F5 A5 C6', .42, .12, .6, -.2, .1, .2).play('glock', 'F6 C7', .8, .08, .4)),
    # looking on both sides, and there it is
    'find': (Bit(1.1).play('balafon', 'C5 A4', 0, .13, .75, 0, .4, .2, 1.2).play('vibes', 'F5 A5', .3, .07, .6), Bit(1.4).play('balafon', 'C5 A4 D5', 0, .1, .75, 0, .4, .2, 1.4).play('vibes', 'F5 C6', .34, .07, .7, 0, .8).play('glock', 'F6', .48, .1, .4)),
    # won!
    'badges': (Bit(1.3).play('glock', 'C6 F6 A6', 0, .1, .7), Bit(1.7).play('glock', 'C6 F6 A6 C7', 0, .085, .75).play('chimes', 'F5 A5 C6', .27, .02, .7, 0, 1.).hit(TRI, .27, .25, 1500, 1.2)),
    # a call goes out, farther and farther
    'network': (Bit(1.3).play('vibes', 'F5 C6', 0, .12), Bit(1.7).play('vibes', 'F5 C6 F6', 0, .1, .85).play('vibes', 'F5 C6 F6', .36, .1, .5, .5).play('vibes', 'C6 F6', .74, .1, .28, -.5)),
    # two that find each other: one left, one right, then both
    'devices': (Bit(1.).play('balafon', 'C5 F5', 0, .13, .8, 0, .6, .3, 1.4), Bit(1.3).play('balafon', 'C5', 0, .1, .8, -.7).play('balafon', 'F5', .14, .1, .8, .7).play('balafon', 'C5 F5 A5', .32, .012, .85, 0, .8)),
    # the evening: three steps down
    'power': (Bit(1.3).play('vibes', 'A5 F5', 0, .16, .6), Bit(1.6).play('vibes', 'C6 A5 F5', 0, .13, .65, 0, 1.).play('chimes', 'F4', .28, .1, .5, 0, 1.)),
    # building bricks being put down, each a little higher
    'widgets': (Bit(1.).play('balafon', 'F5 A5 G5', 0, .1), Bit(1.3).hit(LOG, 0, .5).play('balafon', 'F4 A4', 0, .1).hit(WOOD, .2, .4, 300, .2).play('balafon', 'C5 F5', .2, .1).play('glock', 'A6', .42, .1, .5)),
}
for name, (chosen, opens) in APPS.items(): save(f'tunes/{name}', chosen, -24); save(f'clicks/app-{name}', opens, -23)

# ---- the clicks. A step to another tile is a note of the scale, higher to the right
for i, k in enumerate('C5 D5 F5 G5 A5 C6 D6'.split()): save(f'clicks/move{i}', Bit(.4).play('kalimba', k, 0, .1, .7, 0, .2, .2).hit(WOOD, 0, .14, 600, .08), -27, .08)
save('clicks/tick', Bit(.22).hit('Woodblock/wood_click_pp_rr1.wav', 0, .7, 300, .2).play('marimba', 'F5', 0, .1, .4, 0, .1, .1), -31, .06)
save('clicks/pop', Bit(.42).play('marimba', 'C6', 0, .1, .8, 0, .25, .15).hit(LOG, 0, .3, 200, .2), -26, .1)
save('clicks/open', Bit(.75).play('marimba', 'F5 A5 C6 F6', 0, .055, .8, 0, .4), -25)
save('clicks/back', Bit(.55).play('marimba', 'A5 D5', 0, .067, .7, 0, .3), -26, .12)
save('clicks/spin', Bit(.7).play('harp', 'F5 G5 A5 C6 D6 F6', 0, .036, .75, 0, .4, .3, .8), -26)
# friends: somebody calls (it comes again until it is answered), somebody wrote, and what you wrote is on its way
save('clicks/ring', Bit(1.9).play('marimba', 'F5 C6 A5 C6', 0, .13, .9).play('glock', 'F6 A6', .06, .26, .5).play('marimba', 'F5 C6 A5 C6', .72, .13, .9).play('glock', 'F6 C7', .78, .26, .5), -20)
save('clicks/note', Bit(.9).play('kalimba', 'A5 F6', 0, .1, .85, 0, .6).play('vibes', 'C6', .1, .1, .4), -24)
save('clicks/sent', Bit(.6).play('harp', 'F5 A5 C6 F6', 0, .04, .7, 0, .35, .3, .8).hit(SHAKE, 0, .15, 2500, .15), -26)
save('clicks/bump', Bit(.2).hit('Bongos/BongoL_HitMuted2_v1_rr1_Mid.wav', 0, 1, 70, .18), -30, .03)
# the start-up: a harp runs up out of the dark, then the chord it makes rings, as the picture opens (aurora/start.h)
start = Bit(3.4).play('harp', 'F3 C4 F4 G4 A4 C5 F5 G5 A5 C6', 0, .1, .75, 0, 1.6, .6, 1.2).play('chimes', 'F4 C5 A5', 1.05, .015, .8, 0, 2., .8).play('vibes', 'F4 A4 C5 F5', 1.05, .02, .6, 0, 2., .8).play('glock', 'F7 C7 F7', 1.3, .19, .45, 0, 1., .5, 1.4)
start.put(recording('Mark Trees/Legacy/windchimes_slowAsc1.wav')[:int(2.4 * SR)] * .05, .5, .8)
save('clicks/start', start, -21, .3, 1.6)

# ---- the menu in a game (ui/pause) and the older front end's sounds, under the names those have
save('pause/scroll', Bit(.3).play('kalimba', 'F5', 0, .1, .7, 0, .15, .12).hit(WOOD, 0, .15, 600, .08), -27, .06)
save('pause/select', Bit(.65).play('marimba', 'F5 A5 C6', 0, .055, .8, 0, .35), -25)
save('pause/back', Bit(.5).play('marimba', 'A5 D5', 0, .067, .7, 0, .25), -26)
save('sounds/tick', Bit(.12).hit('Woodblock/wood_click_pp_rr1.wav', 0, 1, 300, .12), -22, .03)
save('sounds/pop', Bit(.38).play('marimba', 'C6', 0, .1, .8, 0, .2, .15), -14, .06)
save('sounds/back', Bit(.4).play('marimba', 'A5 D5', 0, .067, .7, 0, .2, .15), -14, .06)
save('sounds/ready', Bit(.6).play('vibes', 'F5 C6', 0, .08, .8, 0, .3), -17, .1)
save('sounds/star', Bit(.93).play('glock', 'C7 F7 A7', 0, .07, .7, 0, .5), -17, .15)
save('sounds/insert', Bit(1.2).hit(LOG2, 0, .7).hit(WOOD, .09, .6, 300, .2).play('marimba', 'F4 C5 F5 A5', .14, .07, .8).play('glock', 'F6', .4, .1, .5), -14)
# ---- the Plaza's gate (menu/gate.cpp): light that gathers, the doors, whoever comes next, a drum before a rare move, the present
# from hand to hand, shaken and opened, its piece in its place, and a feast
BELLS = recording('Mark Trees/Legacy/windchimes_slowAsc1.wav')
gather = Bit(1.1).play('harp', 'F4 A4 C5 D5 F5 A5 C6', 0, .1, .5, 0, .5, .4, .8); gather.put(BELLS[:int(.95 * SR)] * .06, .1, .8)
save('clicks/gate-light', gather, -27, .25, 1.2)
save('clicks/gate-open', Bit(2.1).hit(LOG2, 0, .7).play('chimes', 'F4 C5 F5 A5', 0, .02, .8, 0, 1.3, .8).play('harp', 'C5 F5 A5 C6 F6 A6', .03, .05, .7, 0, 1., .4, 1.).play('glock', 'C7 F7', .34, .1, .5, 0, .8), -21, .3, 1.4)
save('clicks/gate-next', Bit(1.2).play('kalimba', 'C5 F5 A5', 0, .08, .8, -.3).play('glock', 'F6', .26, .1, .4), -25)
drum = Bit(2.4)
for i in range(12): drum.hit('Bongos/BongoH_Hit1_v1_rr1_Mid.wav' if i % 2 else 'Bongos/BongoL_Hit1_v1_rr1_Mid.wav', i * .055, .2 + .05 * i, 80, .3, -.2 + .4 * (i % 2))
save('clicks/gate-rare', drum.hit(LOG2, .7, .8).play('vibes', 'F4 A4 C5 E5 G5', .7, .03, .75, 0, 1.4, .6, 1.).play('glock', 'C6 F6 A6 C7 F7', .78, .07, .6, 0, .9), -21, .3, 1.4)
save('clicks/gate-hand', Bit(.8).hit(RUB, 0, .4, 1200, .3).play('marimba', 'C5 F5', .08, .12, .8), -26)
save('clicks/gate-shake', Bit(.9).hit(SHAKE, 0, .35, 900, .2).hit(SHAKE, .2, .4, 900, .2).hit(SHAKE, .4, .45, 900, .2).hit(SHAKE, .56, .5, 900, .2).play('balafon', 'C5 D5 F5', .15, .2, .4), -27, .1)
save('clicks/gate-gift', Bit(1.8).hit(WOOD, 0, .7, 300, .2).play('harp', 'F5 A5 C6 F6 A6 C7', .02, .035, .7, 0, .9, .4, .9).play('glock', 'A6 C7 F7', .22, .08, .6, 0, 1.).hit(TRI, .05, .2, 1500, 1.2), -22, .25, 1.2)
save('clicks/gate-fit', Bit(1.3).hit(CLAVE, 0, .6, 300, .2).play('marimba', 'F5 C6', 0, .07, .9).play('glock', 'F6 C7', .14, .08, .5, 0, .8), -23)
save('clicks/gate-cheer', Bit(2.6).hit(LOG, 0, .5).play('marimba', 'F4 A4 C5 F5', 0, .1, .85).play('chimes', 'F5 A5 C6', .4, .015, .8, 0, 1.4, .8).play('glock', 'F6 A6 C7 F7 C7 F7', .42, .09, .55, 0, 1., .5, 1.2).hit('Bongos/BongoH_Hit1_v1_rr1_Mid.wav', .2, .4).hit('Bongos/BongoL_Hit1_v1_rr1_Mid.wav', .4, .5), -20, .3, 1.2)
# ---- Lamp Lighters (menu/lamps.cpp): a light that is thrown, a lamp that takes it, one that has the colour it wished for, a
# light taken back, a night that is lit, and the last one of a part (all in G, as the song there is)
save('clicks/lamps-throw', Bit(.7).play('kalimba', 'D5 G5', 0, .06, .7, 0, .4).play('glock', 'D7', .13, .1, .25, 0, .5), -27, .05)
save('clicks/lamps-on', Bit(1.).play('vibes', 'G5', 0, .1, .8, 0, .7, .4), -26, .12)
save('clicks/lamps-right', Bit(1.4).play('vibes', 'G5 D6', 0, .07, .8, 0, .9, .4).play('glock', 'G6 B6', .1, .08, .45, 0, .9), -24, .15)
save('clicks/lamps-back', Bit(.7).play('kalimba', 'A5 D5', 0, .08, .7, 0, .4), -27, .05)
win = lambda n: Bit(n).play('harp', 'G4 B4 D5 G5 B5 D6', 0, .06, .7, 0, 1.4, .5, .9).play('chimes', 'G5 D6', .4, .02, .7, 0, 1.4, .6).play('glock', 'D7 G7', .5, .1, .45, 0, 1., .5, 1.1)
save('clicks/lamps-win', win(2.4), -22, .3, 1.2)
save('clicks/lamps-cheer', win(3.2).play('marimba', 'G4 D5 G5 B5 D6 G6', .75, .1, .85).play('chimes', 'G4 B4 D5 G5', 1.35, .012, .9, 0, 1.6, .8).play('glock', 'B6 D7 G7 D7 G7', 1.4, .09, .5, 0, 1., .5, 1.2), -20, .3, 1.3)
# ---- the Big Treehouse (menu/treehouse.cpp): a room taken in the hand, turned, put down on wood, one whose wish has come
# true, a branch begun, one that is full, and the last one of a part (in the key of the song there)
save('clicks/tree-lift', Bit(.6).play('kalimba', 'A5', 0, .1, .6, 0, .4), -28, .04)
save('clicks/tree-turn', Bit(.6).play('marimba', 'D5 F#5', 0, .05, .7, 0, .4), -27, .04)
save('clicks/tree-put', Bit(.8).hit(LOG, 0, .55).play('marimba', 'D4 A4', .01, .05, .8, 0, .5), -25, .08)
save('clicks/tree-wish', Bit(1.4).hit(LOG, 0, .45).play('marimba', 'D4 A4', .01, .05, .7, 0, .5).play('vibes', 'F#5 A5 D6', .08, .07, .7, 0, .9, .4), -24, .14)
save('clicks/tree-start', Bit(1.4).play('kalimba', 'D5 F#5 A5', 0, .08, .75, -.2).play('ocarina', 'D6', .26, .1, .4, .2, .12, .2), -25, .12)
tree = lambda n: Bit(n).hit(LOG, 0, .4).play('marimba', 'D4 F#4 A4 D5', 0, .08, .85).play('vibes', 'F#5 A5 D6', .34, .02, .7, 0, 1.3, .5).play('glock', 'A6 D7', .5, .1, .4, 0, 1., .5, 1.1)
save('clicks/tree-win', tree(2.4), -22, .3, 1.2)
save('clicks/tree-cheer', tree(3.2).play('kalimba', 'D5 F#5 A5 D6 F#6 A6', .8, .1, .8).play('chimes', 'D5 F#5 A5 D6', 1.4, .012, .85, 0, 1.6, .8).play('glock', 'F#6 A6 D7 A6 D7', 1.45, .09, .5, 0, 1., .5, 1.2), -20, .3, 1.3)
# ---- the Marble Race (menu/marbles.cpp): a part put into the track and taken out, a race looked at, three lamps and off,
# a push, a loop or arrows, falling in, the end of the track, first, champion of a part, and not first (all in F)
save('clicks/marble-put', Bit(.7).hit(WOOD, 0, .6, 300, .2).play('marimba', 'F5 C6', .02, .05, .7, 0, .4), -26, .05)
save('clicks/marble-out', Bit(.6).play('marimba', 'C5 F4', 0, .06, .7, 0, .4), -28, .04)
save('clicks/marble-start', Bit(1.3).play('marimba', 'F4 A4 C5 F5', 0, .07, .8).hit(CLAVE, .3, .4, 300, .2), -25, .1)
save('clicks/marble-ready', Bit(2.4).play('vibes', 'F4', 0, .1, .9, 0, .5, .2).play('vibes', 'F4', .8, .1, .9, 0, .5, .2).play('vibes', 'F4', 1.6, .1, .9, 0, .5, .2), -25, .06)
save('clicks/marble-go', Bit(1.2).play('vibes', 'F5 A5', 0, .01, .9, 0, .9, .3).hit(LOG, 0, .6).hit(SHAKE, .05, .3, 900, .3), -23, .1)
save('clicks/marble-push', Bit(.8).hit(RUB, 0, .5, 1200, .3).play('kalimba', 'C5 F5 A5', .02, .04, .8, 0, .4), -25, .06)
save('clicks/marble-whoosh', Bit(.8).play('harp', 'F5 A5 C6 F6', 0, .035, .5, 0, .5, .4, .8), -28, .1)
save('clicks/marble-slip', Bit(.9).play('balafon', 'A4 F4 D4', 0, .1, .8, 0, .5).hit(LOG2, .28, .4), -26, .08)
save('clicks/marble-flag', Bit(1.4).play('chimes', 'F5 C6', 0, .06, .8, 0, 1., .5).hit(WOOD, 0, .5, 300, .2), -24, .14)
first = lambda n: Bit(n).play('marimba', 'F4 A4 C5 F5', 0, .08, .9).play('vibes', 'A5 C6 F6', .34, .02, .7, 0, 1.3, .5).play('glock', 'C7 F7', .5, .1, .4, 0, 1., .5, 1.1).hit(LOG, .34, .5)
save('clicks/marble-win', first(2.4), -22, .3, 1.2)
save('clicks/marble-cheer', first(3.2).play('kalimba', 'F5 A5 C6 F6 A6 C7', .8, .1, .8).play('chimes', 'F5 A5 C6 F6', 1.4, .012, .85, 0, 1.6, .8).play('glock', 'A6 C7 F7 C7 F7', 1.45, .09, .5, 0, 1., .5, 1.2), -20, .3, 1.3)
save('clicks/marble-end', Bit(1.6).play('vibes', 'C5 F5 A5', 0, .1, .8, 0, 1., .4), -25, .15)
# ---- the Wooden Knights (menu/knights.cpp): a fight begins, a hit and a perfect one, the lid of a pot,
# past him, all together, the giant gets ready, yawns or eats, a sword held up, ouch, he is happy, champions, and he is not
wood = lambda n: Bit(n).hit(LOG, 0, .7).hit(WOOD, .01, .6, 300, .3)
save('clicks/knight-start', Bit(1.8).hit(LOG2, 0, .6).hit(LOG2, .18, .6).hit(LOG, .36, .7).play('marimba', 'F4 C5 F5', .36, .09, .85).play('vibes', 'A5 C6', .62, .02, .6, 0, .9, .4), -24, .16)
save('clicks/knight-hit', wood(.9).play('marimba', 'F4 C5', .02, .04, .7, 0, .4), -23, .08)
save('clicks/knight-perfect', wood(1.4).play('marimba', 'F4 C5 F5', .02, .04, .7, 0, .4).play('glock', 'A6 C7 F7', .08, .06, .5, 0, .9), -22, .14)
save('clicks/knight-clonk', Bit(1.1).hit(TRI, 0, .5, 700, .5).hit(CLAVE, 0, .6, 300, .2).play('chimes', 'F4', 0, .1, .5, 0, .4), -25, .1)
save('clicks/knight-miss', Bit(.8).hit(RUB, 0, .5, 1200, .3).play('balafon', 'D4 C4', .1, .1, .6, 0, .4), -28, .05)
save('clicks/knight-all', wood(1.9).hit(LOG2, .09, .6).hit(LOG, .18, .7).play('marimba', 'F4 A4 C5 F5', .18, .05, .85).play('chimes', 'F5 A5 C6 F6', .4, .012, .8, 0, 1.2, .6), -21, .2, 1.1)
save('clicks/knight-wind', Bit(.9).hit(LOG2, 0, .5).hit(LOG2, .22, .6).play('marimba', 'F3 G3', 0, .22, .7, 0, .4), -26, .08)
save('clicks/knight-yawn', Bit(1.2).play('ocarina', 'A4 F4 D4', 0, .22, .4, 0, .3, .3), -29, .16)
save('clicks/knight-snack', Bit(1.2).hit(SHAKE, .1, .5, 900, .15).hit(SHAKE, .35, .5, 900, .15).hit(SHAKE, .6, .5, 900, .15).play('balafon', 'F4 A4 F4', .1, .25, .4, 0, .3), -28, .05)
save('clicks/knight-block', Bit(.8).hit(WOOD, 0, .7, 300, .25).play('marimba', 'A4 F5', .02, .05, .7, 0, .4), -25, .08)
# (a sword through the air, a jump, a roll over the floor, a block just in time, something heavy comes down, a throw, the cheer is full)
save('clicks/knight-swing', Bit(.35).hit(RUB, 0, .5, 1800, .12), -31, .03)
save('clicks/knight-jump', Bit(.5).play('marimba', 'C5 G5', 0, .06, .5, 0, .2), -30, .05)
save('clicks/knight-roll', Bit(.6).hit(RUB, 0, .5, 900, .2).hit(LOG, .08, .3).hit(LOG, .2, .2), -28, .05)
save('clicks/knight-parry', Bit(1.6).hit(WOOD, 0, .7, 300, .25).hit(TRI, .01, .5, 700, .8).play('chimes', 'C6 F6', .02, .03, .7, 0, 1.).play('glock', 'C7 F7 A7', .06, .05, .5, 0, .9), -22, .15)
save('clicks/knight-slam', Bit(1.1).hit(LOG2, 0, .9).hit('Cajon/Cajon_hit1_fff_rr1.wav', 0, .9, 40, .6).play('balafon', 'F3', 0, .1, .6, 0, .4), -22, .12)
save('clicks/knight-throw', Bit(.6).play('balafon', 'C5 A4 F4', 0, .05, .5, 0, .2).hit(RUB, 0, .4, 1500, .1), -28, .05)
save('clicks/knight-full', Bit(1.6).play('kalimba', 'F5 A5 C6 F6', 0, .07, .8).play('glock', 'F7', .3, .1, .5, 0, 1.), -25, .15)
save('clicks/knight-ouch', Bit(1.).hit(LOG2, 0, .8).play('balafon', 'F4 D4 C4', .05, .09, .7, 0, .4), -24, .08)
brave = lambda n: Bit(n).hit(LOG, 0, .5).hit(LOG, .16, .5).play('marimba', 'F4 C5 F5 A5 C6', 0, .08, .9).play('vibes', 'F5 A5 C6 F6', .42, .02, .7, 0, 1.3, .5).play('glock', 'C7 F7', .58, .1, .4, 0, 1., .5, 1.1)
save('clicks/knight-win', brave(2.4), -22, .3, 1.2)
save('clicks/knight-cheer', brave(3.2).hit(LOG2, .8, .5).play('kalimba', 'C5 F5 A5 C6 F6 A6', .8, .1, .8).play('chimes', 'F5 A5 C6 F6', 1.4, .012, .85, 0, 1.6, .8).play('glock', 'C7 A6 F7 C7 F7', 1.45, .09, .5, 0, 1., .5, 1.2), -20, .3, 1.3)
save('clicks/knight-end', Bit(1.6).play('vibes', 'C5 A4 F4', 0, .16, .8, 0, 1., .4), -25, .15)
print(len(done), 'sounds;', 'loudest peak', max(v[1] for v in done.values()), 'dB')
