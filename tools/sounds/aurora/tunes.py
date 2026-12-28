#!/usr/bin/env python3
"""The short sounds of Aurora's menu: a tune for each game and the clicks. All notes are of the home songs' key
(F G A C D), so they fit whatever the music is doing. Everything is synthesised; no samples.
usage: tunes.py OUTDIR (make.py does it)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instruments import SR, T, ends, hz, lp, hp, m, np, wavfile, OUT, sosfilt, butter

noise = np.random.default_rng(11)


def mallet(k, d=.5):
    f = hz(k); t = T(.75)
    return ends((np.sin(2*np.pi*f*t)*np.exp(-t*7) + .28*np.sin(2*np.pi*f*3.93*t)*np.exp(-t*24)
                 + lp(noise.normal(0, 1, len(t)), 1500)*np.exp(-t*160)*.12), .0015, .1)


def celesta(k, d=.5):
    f = hz(k); t = T(1.1)
    return ends((np.sin(2*np.pi*f*t) + .34*np.sin(4*np.pi*f*t)*np.exp(-t*3) + .1*np.sin(2*np.pi*f*5.4*t)*np.exp(-t*20))*np.exp(-t*4.2), .002, .2)


def ocarina(k, d=.2):
    d = max(d, .09); t = T(d + .09); f = hz(k)*(1 - .03*np.exp(-t*60))*(1 + .004*np.sin(2*np.pi*5.2*t)*np.clip((t - .18)/.25, 0, 1))
    ph = 2*np.pi*np.cumsum(f)/SR
    air = sosfilt(butter(2, [hz(k), min(hz(k)*3, 14000)], 'band', fs=SR, output='sos'), noise.normal(0, 1, len(t)))*.05
    return ends((np.sin(ph) + .2*np.sin(2*ph) + .08*np.sin(3*ph) + air)*np.clip(t/.02, 0, 1)*np.clip((d + .09 - t)/.09, 0, 1))


def pluck(k, d=.3):
    f = hz(k); t = T(.6)
    return ends(sum(np.sin(2*np.pi*f*h*t)/h**1.2*np.exp(-t*(5 + h*5)) for h in range(1, 9))*.8, .003, .08)


def chip(k, d=.1):                                      # a pulse wave, made of its harmonics: nothing folds back
    f = hz(k); d = max(d, .06); t = T(d + .05); x = np.zeros_like(t)
    for h in range(1, int(9000/f) + 1):
        x += np.sin(np.pi*h*.25)/h*np.cos(2*np.pi*f*h*t)
    return ends(x*.55*np.exp(-t*2.2)*np.clip((d + .05 - t)/.05, 0, 1), .002, .02)


def drop(k, d=.3):
    f0 = hz(k); t = T(.5); f = f0*(1 - .38*np.exp(-t*85)); ph = 2*np.pi*np.cumsum(f)/SR
    return ends((np.sin(ph) + .1*np.sin(2*ph))*np.exp(-t*(7.5 + f0/500))*np.clip(t/.004, 0, 1), .003, .1)


ROOM = {}


def room(x, sec, wet):                                  # a small warm room, so a tune stands in the same place as the music
    n = int(sec*SR)
    if n not in ROOM:
        r = np.random.default_rng(5); t = np.arange(n)/SR
        ir = lp(hp(r.normal(0, 1, n), 300), 4200)*np.exp(-t*7/sec); ir[:int(.012*SR)] = 0
        ROOM[n] = ir/np.sqrt((ir**2).sum())
    size = 1 << (len(x) + n).bit_length()
    return x + np.fft.irfft(np.fft.rfft(x, size)*np.fft.rfft(ROOM[n], size), size)[:len(x)]*wet


def save(name, x, level, tail=.12):                     # level: how loud its loudest quarter of a second is (dB)
    q = int(tail*SR); x = x.copy(); x[-q:] *= np.linspace(1, 0, q)**2
    w = min(len(x), int(.25*SR)); c = np.cumsum(np.r_[0, x**2]); loud = np.sqrt((c[w:] - c[:-w]).max()/w)
    x *= 10**(level/20)/loud
    top = np.abs(x).max()
    if top > .7: x *= .7/top
    path = f'{OUT}/{name}.wav'; os.makedirs(os.path.dirname(path), exist_ok=True)
    wavfile.write(path, SR, (x*32767).round().astype(np.int16))


# A tune's shape: which step of the scale, when (in sixteenths) and how long. Steps count up F G A C D from F5.
SHAPES = [
    "0 0 2,2 2 2,3 4 2,5 6 5",
    "3 0 1,2 1 1,3 2 2,5 4 1,3 5 1,5 6 5",
    "2 0 3,3 3 1,2 4 2,0 6 2,1 8 4",
    "0 0 1,0 2 1,3 3 2,2 5 1,5 6 5",
    "5 0 2,4 2 2,3 4 2,2 6 1,3 7 5",
    "1 0 2,2 2 1,3 3 3,5 6 1,3 7 5",
    "0 0 1,1 1 1,2 2 1,3 3 1,5 4 2,4 6 1,5 7 4",
    "3 0 3,5 3 3,4 6 1,3 7 5",
    "2 0 1,3 1 1,5 2 3,3 5 1,2 6 1,3 7 5",
    "0 0 2,3 2 2,2 4 1,3 5 1,6 6 5",
    "4 0 1,3 1 1,2 2 2,1 4 1,2 5 1,0 6 5",
    "3 0 1,3 1 1,3 2 2,1 4 2,3 6 6",
]
SCALE = [0, 2, 4, 7, 9]
note = lambda i, base: base + 12*(i//5) + SCALE[i % 5]
# what a group of consoles sounds like: instrument, lowest F, sixteenth in seconds, the instrument under it
KINDS = {'chip': (chip, 77, .078, chip), 'mallet': (mallet, 77, .088, pluck), 'celesta': (celesta, 77, .092, mallet),
         'ocarina': (ocarina, 77, .096, celesta), 'pluck': (pluck, 65, .084, mallet)}
EACH = 8


def tune(rows, kind, turn=0, step=None):
    play, base, s, low = KINDS[kind]; s = step or s
    notes = [tuple(int(v) for v in r.split()) for r in rows.split(',')]
    end = max(a + d for _, a, d in notes)
    x = np.zeros(int((end*s + .85)*SR))

    def put(y, at, v):
        i = int(at*s*SR); n = min(len(y), len(x) - i); x[i:i + n] += y[:n]*v
    for j, (k, a, d) in enumerate(notes):
        put(play(note(k, base), d*s), a, 1 if a % 2 == 0 else .82)
    # two low notes carry it, and the last note gets a third or a fifth
    under = base - 24 if base > 70 else base - 12
    put(low(under + (0 if turn % 2 == 0 else 9), 3*s), 0, .55)
    k, a, d = notes[-1]
    put(low(under + 12, d*s), a, .5)
    put(play(note(k, base) - (5 if SCALE[k % 5] == 0 else 3 if SCALE[k % 5] in (7,) else 4 if SCALE[k % 5] == 4 else 5), d*s), a, .38)
    return room(x, .9, .22)


for n, kind in enumerate(KINDS):
    for i in range(EACH):
        save(f'tunes/{kind}-{i}', tune(SHAPES[(n*5 + i) % len(SHAPES)], kind, i), -21 if kind != 'chip' else -23)

# our own games have tunes of their own
OWN = {
    'blocks': ('chip', "8 0 1,7 1 1,5 2 1,3 3 1,5 5 1,7 6 1,10 7 5", None),
    'blocks3d': ('mallet', "5 0 1,3 1 1,5 2 1,8 3 2,7 5 1,8 6 1,10 7 5", None),
    'desk': ('pluck', "5 0 2,7 2 2,5 4 1,8 5 5", None),
    'littleone': ('chip', "3 0 2,5 2 1,3 3 1,5 4 1,7 5 1,8 6 2,5 8 1,8 9 5", None),
    'littleone2': ('chip', "8 0 2,7 2 1,8 3 1,10 4 2,8 6 1,7 7 1,8 8 5", None),
    'moonbloop': ('ocarina', "3 0 2,7 2 2,6 4 2,5 6 2,8 8 5", None),
}
for name, (kind, rows, step) in OWN.items():
    save(f'tunes/{name}', tune(rows, kind, 0, step), -21 if kind != 'chip' else -23)


def little(play, notes, gap, level, name, length=.75, wet=.16):
    x = np.zeros(int((gap*(len(notes) - 1) + length)*SR))
    for i, k in enumerate(notes):
        y = play(m(k)); a = int(i*gap*SR); n = min(len(y), len(x) - a); x[a:a + n] += y[:n]*(.8 if i % 2 else 1)
    save(name, room(x, .6, wet), level, .1)


# Aurora's own tiles: two or three soft notes
for name, notes in {'settings': 'C5 F5', 'files': 'A4 C5 F5', 'mail': 'C6 A5 C6', 'consoles': 'F5 A5 C6', 'buddies': 'F5 A5 G5 C6', 'badges': 'C5 F5 A5 F6', 'media': 'F5 C6 A5 F6'}.items():
    little(celesta, notes.split(), .11, -25, f'tunes/{name}', 1.0)

# the clicks. A step to another tile is a note of the scale, higher to the right
for i, k in enumerate('C5 D5 F5 G5 A5 C6 D6'.split()):
    little(mallet, [k], .1, -27, f'clicks/move{i}', .42, .1)
little(mallet, ['F5'], .1, -31, 'clicks/tick', .3, .08)
little(mallet, ['C6'], .1, -26, 'clicks/pop', .42, .1)
little(mallet, ['F5', 'A5', 'C6', 'F6'], .06, -25, 'clicks/open', .5)
little(mallet, ['A5', 'D5'], .067, -26, 'clicks/back', .45)
little(mallet, ['F5', 'G5', 'A5', 'C6', 'D6', 'F6'], .04, -27, 'clicks/spin', .45)
t = T(.12)
save('clicks/bump', ends(np.sin(2*np.pi*(150*t + 40*(1 - np.exp(-t*50))/50))*np.exp(-t*42), .003, .03), -30, .03)
# the start-up: five drops, then the chord they make, as the picture opens (aurora/start.h)
x = np.zeros(int(3.2*SR))
for k, a, v in (('C5', .0, .8), ('F5', .16, .8), ('G5', .32, .8), ('A5', .48, .9), ('C6', .66, 1)):
    for j in range(3):
        y = drop(m(k)); i = int((a + j*.27)*SR); x[i:i + len(y)] += y*v*.4**j
for k, v in (('F4', .5), ('C5', .4), ('A5', .4), ('F6', .5)):
    y = celesta(m(k)); i = int(1.05*SR); x[i:i + len(y)] += y*v
save('clicks/start', room(x, 1.6, .35), -21, .8)
