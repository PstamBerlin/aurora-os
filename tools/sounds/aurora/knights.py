#!/usr/bin/env python3
"""The battle song of the Wooden Knights: our own march for a real orchestra. Horns call, trumpets answer, strings run
underneath, with field drum, taiko and cymbals.
The players are the orchestra recordings that come with Apple's GarageBand (its licence allows them in music of one's own,
not to pass the single recordings on: they are not in this repository, and only the finished song is). So this needs a Mac
with GarageBand's sound library, unlike the other songs (real.py), and make.py passes over it where there is none.
usage: knights.py OUTDIR"""
import functools, glob, os, sys
import numpy as np
from scipy.io import wavfile
from real import SR, NOTE, Song, hp, lp, m

ORCHESTRA = '/Library/Application Support/GarageBand/Instrument Library/Sampler/Sampler Files'
# instrument: its recordings, how loud beside the others, high-pass
PLAYERS = {
    'horns': ('French Horns/French Horns_nA_sus_f/*.wav', 1., 70), 'horns short': ('French Horns/French Horns_stac_f1/*.wav', 1., 70),
    'trumpets': ('Trumpets/Trumpets_nA_sus_f/*.wav', .9, 140), 'trumpets short': ('Trumpets/Trumpets_stac_f1/*.wav', .9, 140),
    'trombones': ('Trombones/Trombones_nA_sus_mf/*.wav', 1., 50), 'trombones short': ('Trombones/Trombones_stac_ff1/*.wav', 1., 50),
    'tuba': ('Tuba Solo/Tuba_stac_mf1/*.wav', 1., 35), 'strings': ('String Ensemble/*[nm][27]a*.wav', .9, 60), 'strings loud': ('String Ensemble/*f[27]a*.wav', .9, 60),
}
KIT = 'Orchestral Kit/'


@functools.lru_cache(None)
def recording(path):
    sr, x = wavfile.read(path)
    x = x.astype(np.float64)
    if x.ndim == 1: x = np.stack([x, x], 1)
    x = x[:7 * sr, :2]; x /= np.abs(x).max()
    a = max(0, int(np.argmax(np.abs(x).max(1) > .03)) - int(.003 * sr)); x = x[a:].copy()
    x[:64] *= np.linspace(0, 1, 64)[:, None]
    return sr, x


def named(path):    # "HO-4_A#3.wav", "05n7aE2.wav": the middle C is C4
    n = os.path.basename(path)[:-4].replace(' M', '').split('_')[-1]
    n = n[-3:] if n[-2] == '#' else n[-2:]
    return 12 * (int(n[-1]) + 1) + NOTE[n[:-1]]


@functools.lru_cache(None)
def keys(who): return sorted((named(f), f) for f in glob.glob(f'{ORCHESTRA}/{PLAYERS[who][0]}'))


@functools.lru_cache(3000)
def tone(who, k, d, release):
    pitch, f = min(keys(who), key=lambda o: (abs(o[0] - k), o[0]))
    sr, x = recording(f)
    r = 2 ** ((k - pitch) / 12) * sr / SR
    n = min(int(len(x) / r) - 3, int((d + release) * SR))
    at = np.arange(n) * r; i = at.astype(int); w = (at - i)[:, None]
    y = x[i] * (1 - w) + x[i + 1] * w
    y = hp(y, PLAYERS[who][2]); q = y[:int(.35 * SR)]
    y = y / (np.sqrt((q ** 2).mean()) + 1e-9) * .1 * PLAYERS[who][1]
    q = min(n, int(release * SR)); y[-q:] *= (np.cos(np.linspace(0, np.pi, q)) * .5 + .5)[:, None]
    return y


@functools.lru_cache(None)
def drum(path, cut=2.5):
    sr, x = recording(f'{ORCHESTRA}/{KIT}{path}')
    n = min(int(len(x) * SR / sr) - 2, int(cut * SR)); at = np.arange(n) * sr / SR; i = at.astype(int); w = (at - i)[:, None]
    y = x[i] * (1 - w) + x[i + 1] * w; q = min(n, int(.3 * SR)); y[-q:] *= np.linspace(1, 0, q)[:, None]
    return y / (np.sqrt((y[:int(.12 * SR)] ** 2).mean()) + 1e-9) * .1


if __name__ == '__main__':
    out = sys.argv[1]
    s = Song(138, 28, 4, seed=31)

    def line(track, who, text, bar, v=1., p=0., up=0, hold=.92):
        for row in text.strip().split('|'):
            b = 0.
            for w in row.split():
                n, d = w.split(':'); d = float(d)
                if n != 'r':
                    short = d <= .5 and who + ' short' in PLAYERS
                    y = tone(who + ' short' if short else who, m(n) + up, .3 if short else round(d * s.beat * hold, 3), .12 if d < 1 else .2)
                    s.add(track, y, s.at(bar, b), v * (1.08 if b % 2 == 0 else .95), p)
                b += d
            assert abs(b - 4) < .01, row
            bar += 1

    A = '''D4:1.5 A4:.5 A4:1 G4:.5 A4:.5 | Bb4:1.5 A4:.5 G4:1 F4:1 | G4:1 A4:.5 Bb4:.5 C5:1.5 Bb4:.5 | A4:3 r:1 |
           D4:1.5 A4:.5 A4:1 C5:1 | D5:1.5 C5:.5 Bb4:1 A4:1 | G4:1 Bb4:1 A4:1 C#5:1 | D5:3 r:1'''
    B = '''F4:1 A4:1 C5:1.5 D5:.5 | C5:1 A4:.5 Bb4:.5 A4:2 | Bb4:1 D5:1 F5:1.5 E5:.5 | E5:1 D5:1 C5:2 |
           D5:1.5 C5:.5 Bb4:1 A4:1 | G4:1 A4:.5 Bb4:.5 C5:2 | Bb4:1 A4:1 G4:1 E4:1 | A4:2 C#5:2'''
    under = 'r:2 F4:.5 F4:.5 F4:1 | r:2 D4:.5 D4:.5 D4:1 | r:2 E4:.5 E4:.5 E4:1 | r:1 F4:.5 G4:.5 A4:1 C5:1 | r:2 F4:.5 F4:.5 F4:1 | r:2 F4:.5 F4:.5 F4:1 | r:4 | r:1 F4:.5 F4:.5 F4:1 A4:1'
    dm, bb, f, c, gm, a = 'D3 F3 A3', 'Bb2 D3 F3', 'F3 A3 C4', 'C3 E3 G3', 'G2 Bb2 D3', 'A2 C#3 E3'
    first, second = [dm, gm, c, f, dm, bb, (gm, a), dm], [f, f, bb, c, bb, c, gm, a]
    chords = [dm, dm, bb, a] + first + second + first

    for bar, ch in enumerate(chords):
        halves = ch if isinstance(ch, tuple) else (ch, ch)
        part = 0 if bar < 4 else 1 if bar < 12 else 2 if bar < 20 else 3
        # the strings run: root, fifth, octave, in eighths, the accents three, three, two
        for e in range(8):
            k = [m(x) for x in halves[e // 4].split()]
            step = [k[0] + 12, k[0] + 12, k[2] + 12, k[0] + 12, k[0] + 12, k[2] + 12, k[1] + 24 if part > 1 else k[1] + 12, k[2] + 12][e]
            loud = e in (0, 3, 6)
            s.add('run', tone('strings loud' if loud else 'strings', step, .13, .09), s.at(bar, e / 2), (.95 if loud else .55) * (.75 + .25 * min(1, bar / 3)), -.35)
            if part in (1, 3): s.add('run', tone('strings', step - 12 if step > 55 else step, .13, .09), s.at(bar, e / 2), .5, .35)
        for h, ch2 in enumerate(halves):
            k = [m(x) for x in ch2.split()]; root = k[0] - 12 if k[0] > 45 else k[0]
            for b in ((0, 1.5) if part == 0 else (0, 1.5) if h == 0 else (0, 1)): s.add('low', tone('tuba', root, .28, .15), s.at(bar, h * 2 + b), .9)
            if part and (h == 0 or isinstance(ch, tuple)):
                long = (2 if isinstance(ch, tuple) else 4) * s.beat * .9
                for j, x in enumerate(k): s.add('chords', tone('trombones', x, round(long, 3), .25), s.at(bar, h * 2), .55 if part < 3 else .7, -.2 + .2 * j)
            if part > 1 and h == 0:
                for j, x in enumerate(k): s.add('high', tone('strings', x + 24, round(4 * s.beat * .95, 3), .3), s.at(bar, 0), .4, .45 - .25 * j)
        # drums: a march with the taiko under it
        for b, v in ((0, 1), (1.5, .7), (2, .5), (3, .85)) if part else ((0, 1), (1.5, .7), (3, .8)): s.add('taiko', drum('Taiko drum/Tai_ES_%s_L1.wav' % ('fff_1' if b == 0 else 'f_3')), s.at(bar, b), v)
        if bar > 1:
            for b, v in ((0, .5), (.5, .3), (1, .85), (1.5, .3), (1.75, .3), (2, .5), (2.5, .4), (3, .9), (3.5, .45), (3.75, .4)): s.add('field', drum('Field drum w/Field-S_ES_%s_L1.wav' % ('f' if v > .7 else 'mf'), 1.), s.at(bar, b), v, .15)
        if bar in (4, 12, 20): s.add('crash', drum('Piatti/BE_a-due_20Is_ff.wav', 4.5), s.at(bar, 0), 1. if bar > 4 else .6, .1)
        if bar in (8, 16, 24): s.add('crash', drum('Piatti/BE_a-due_20Is_mf.wav', 3.5), s.at(bar, 0), .5, .1)
        if part == 3 and bar % 2: s.add('tamb', drum('Tamburin/Tamb_ES_f_1.wav', 1.), s.at(bar, 1), .5, -.4); s.add('tamb', drum('Tamburin/Tamb_ES_f_1.wav', 1.), s.at(bar, 3), .5, -.4)
    for bar in (3, 11, 19, 27):     # a roll that leads on
        for i in range(8): s.add('field', drum('Field drum w/Field-S_ES_%s_L1.wav' % ('mf' if i < 5 else 'f'), 1.), s.at(bar, 3 + i / 8), .25 + .07 * i, .15)
    line('call', 'horns', 'r:4 | r:2 D4:.5 D4:.5 A4:1 | r:2 D4:.5 F4:.5 Bb4:1 | A4:3 r:1', 0, .7, -.25)
    line('tune', 'horns', A, 4, 1., -.2); line('tune', 'horns', A, 4, .6, -.35, -12)
    line('answer', 'trumpets', under, 4, .5, .35)
    line('tune', 'trumpets', B, 12, .85, .2); line('tune', 'horns', B, 12, .7, -.25, -12)
    line('tune', 'trumpets', A, 20, .95, .2); line('tune', 'horns', A, 20, .9, -.25); line('high', 'strings loud', A, 20, .8, -.1, 12)
    line('answer', 'horns', under, 20, .4, -.45)
    s.mix(dict(run=1.7, low=.62, chords=.42, high=.42, taiko=.85, field=1.15, crash=1.1, tamb=1.3, call=1.1, tune=.95, answer=1.2),
          dict(run=.3, low=.15, chords=.4, high=.5, taiko=.3, field=.25, crash=.4, tamb=.3, call=.55, tune=.45, answer=.5), out + '/knights.wav', -22)
