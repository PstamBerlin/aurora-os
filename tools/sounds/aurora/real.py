"""Real instruments for Starlight's sounds: single recorded notes of the Versilian Community Sample Library (VCSL, CC0,
github.com/sgossner/VCSL), put together into songs and short sounds. recordings.json has each one's true pitch.
The recordings are not in this repository; fetch.py gets them. VCSL=folder says where they are."""
import functools, glob, json, os, re, subprocess
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt

SR = 48000
HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER = os.environ.get('VCSL', os.path.expanduser('~/tools/starlight-sounds/vcsl'))
NOTE = {n: i for i, n in enumerate('C Db D Eb E F Gb G Ab A Bb B'.split())}
NOTE.update({'C#': 1, 'D#': 3, 'F#': 6, 'G#': 8, 'A#': 10})
# instrument: the folder, the lowest and highest recording used (true pitch), how loud beside the others, high-pass
KINDS = {
    'vibes': ('Vibraphone/Soft Mallets', 50, 90, 1.0, 110), 'glock': ('Glockenspiel', 79, 108, .5, 500),
    'marimba': ('Marimba', 41, 96, 1.0, 40), 'kalimba': ('Kalimba, Tanzania', 67, 83, .9, 180),
    'ocarina': ('Ocarina, Small/Sustain', 82, 96, .55, 350), 'harp': ('Folk Harp', 48, 98, 1.0, 60),
    'chimes': ('Hand Chimes', 60, 96, .85, 160), 'balafon': ('Balafon/Soft Mallet', 61, 89, .9, 120),
}


def m(n):    # 'Bb5' to its number
    return 12 * (int(n[-1]) + 1) + NOTE[n[:-1]]


def lp(x, f, o=2): return sosfilt(butter(o, f, 'low', fs=SR, output='sos'), x, axis=0)
def hp(x, f, o=2): return sosfilt(butter(o, f, 'high', fs=SR, output='sos'), x, axis=0)


@functools.lru_cache(None)
def recording(path):    # stereo, 48 kHz, from its first sound on, its loudest moment 1
    sr, x = wavfile.read(os.path.join(FOLDER, path))
    x = x.astype(np.float64)
    if x.ndim == 1: x = np.stack([x, x], 1)
    x = x[:, :2] / np.abs(x).max()
    if sr != SR: x = resample_poly(x, 160, 147, axis=0)
    a = max(0, int(np.argmax(np.abs(x).max(1) > .02)) - int(.002 * SR))
    x = x[a:a + 9 * SR]
    x[:48] *= np.linspace(0, 1, 48)[:, None]
    return x / np.abs(x).max()


@functools.lru_cache(None)
def keys(kind):
    folder, lo, hi, _, _ = KINDS[kind]
    known = json.load(open(os.path.join(HERE, 'recordings.json')))
    out = [(k + c / 100, f) for f, (k, c, *_) in known.items() if f.startswith(folder + '/') and lo <= k <= hi and abs(c) < 65]
    if kind == 'harp': out = [o for o in out if '_v2_' in o[1]] or out
    if kind == 'balafon': out = [o for o in out if '_vl2_' in o[1]]
    return out


@functools.lru_cache(4000)
def _note(kind, k, d, release):
    pitch, f = min(keys(kind), key=lambda o: abs(o[0] - k))
    x = recording(f)
    r = 2 ** ((k - pitch) / 12)
    n = min(int(len(x) / r) - 2, int((d + release) * SR))
    at = np.arange(n) * r
    i = at.astype(int)[:, None]; w = (at - at.astype(int))[:, None]
    p = np.vstack([np.zeros((1, 2)), x, np.zeros((3, 2))])
    a, b, c, e = p[i[:, 0]], p[i[:, 0] + 1], p[i[:, 0] + 2], p[i[:, 0] + 3]    # (a smooth curve through four samples)
    y = b + .5 * w * (c - a + w * (2 * a - 5 * b + 4 * c - e + w * (3 * (b - c) + e - a)))
    # equally loud in every register: by the first 0.4 s
    y = hp(y, KINDS[kind][4]); q = y[:int(.4 * SR)]
    y = y / (np.sqrt((q ** 2).mean()) + 1e-9) * .1 * KINDS[kind][3]
    q = min(n, int(release * SR)); y[-q:] *= (np.cos(np.linspace(0, np.pi, q)) * .5 + .5)[:, None]
    return y


def note(kind, k, d=1., v=1., release=.5):    # v: softer notes are also darker, as on the real thing
    y = _note(kind, k, round(d, 3), release)
    return (lp(y, 1500 + 9000 * v ** 1.5, 1) if v < .95 else y) * v


@functools.lru_cache(None)
def hit(pattern, low=60):    # a drum: the first recording whose path fits
    f = sorted(glob.glob(os.path.join(FOLDER, pattern)))
    x = hp(recording(os.path.relpath(f[0], FOLDER))[:int(1.5 * SR)], low)
    return x / (np.sqrt((x[:int(.12 * SR)] ** 2).mean()) + 1e-9) * .1


_rooms = {}


def room(x, seconds=1.6, seed=3, bright=5200):    # a room of soft noise that dies away
    if (seconds, seed) not in _rooms:
        r = np.random.default_rng(seed); n = int(seconds * SR); t = np.arange(n) / SR
        ir = lp(hp(r.normal(0, 1, (n, 2)), 240), bright) * np.exp(-t * 6.2 / seconds)[:, None]
        ir[:int(.014 * SR)] = 0
        _rooms[seconds, seed] = ir / np.sqrt((ir ** 2).sum(0))
    ir = _rooms[seconds, seed]
    return np.stack([fftconvolve(x[:, c], ir[:, c]) for c in (0, 1)], 1)


def pan(y, p):
    return y * np.array([np.cos((p + 1) * np.pi / 4), np.sin((p + 1) * np.pi / 4)]) * 1.414


class Song:
    """A circle of bars: what rings past its end is heard at its beginning, so it loops without a gap."""
    def __init__(self, bpm, bars, beats=4, swing=0., seed=1):
        self.beat = 60 / bpm; self.beats = beats; self.bars = bars; self.swing = swing
        self.n = round(bars * beats * self.beat * SR); self.tracks = {}; self.rng = np.random.default_rng(seed)

    def at(self, bar, beat):
        half = beat % 1
        if self.swing and abs(half - .5) < .01: beat += self.swing    # the second half of a beat comes late
        return round((bar * self.beats + beat) * self.beat * SR)

    def add(self, track, y, at, v=1., p=0.):
        b = self.tracks.setdefault(track, np.zeros((self.n, 2)))
        at += int(self.rng.normal(0, .0035) * SR)    # (nobody plays exactly on the grid)
        y = pan(y, p) * v * self.rng.uniform(.9, 1.06)
        i = (at + np.arange(len(y))) % self.n
        np.add.at(b, i, y)

    def play(self, track, kind, text, bar=0, v=1., p=0., up=0, hold=.9, release=.5):
        """text: a line a bar, notes in turn as NAME:beats, r is a rest"""
        for line in text.strip().split('\n'):
            b = 0.
            for w in line.split():
                n, d = w.split(':'); d = float(d)
                if n != 'r':
                    strong = 1.06 if b % 2 == 0 else .92 if b % 1 else 1.
                    self.add(track, note(kind, m(n) + up, d * self.beat * hold, min(1, v * strong), release), self.at(bar, b), 1, p)
                b += d
            assert abs(b - self.beats) < .01, line
            bar += 1

    def mix(self, levels, wet, out, loud):
        total = np.zeros((self.n, 2))
        for i, (name, x) in enumerate(self.tracks.items()):
            y = room(x, 2.2, 3 + i); w = np.zeros((self.n, 2))
            for a in range(0, len(y), self.n): q = y[a:a + self.n]; w[:len(q)] += q
            total += (x + w * wet.get(name, .3)) * levels.get(name, 1)
        finish(total, out, loud, True)


def loudness(x, tmp):
    wavfile.write(tmp, SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    e = subprocess.run(['ffmpeg', '-nostats', '-i', tmp, '-af', 'ebur128', '-f', 'null', '-'], capture_output=True, text=True).stderr
    os.remove(tmp)
    return float(re.findall(r'I:\s+(-?[\d.]+) LUFS', e)[-1])


def finish(x, out, loud, loops=False):
    if loops:    # a gentle hand on the loudest moments, all the way round
        env = np.sqrt(lp(np.r_[x[-SR:], x].__pow__(2).mean(1), 5, 1)[SR:].clip(1e-10))
        x = x * np.minimum(1, (np.percentile(env, 65) / env) ** .4)[:, None]
    x = x / np.abs(x).max() * .5
    x = x * 10 ** ((loud - loudness(x, out + '.tmp.wav')) / 20)
    top = np.abs(x).max()
    if top > .85: x = np.tanh(x / .85) * .85
    os.makedirs(os.path.dirname(out), exist_ok=True)
    wavfile.write(out, SR, (x * 32767).round().astype(np.int16))
    f = np.abs(np.fft.rfft(x.mean(1))) ** 2; fr = np.fft.rfftfreq(len(x), 1 / SR)
    band = lambda a, b: round(10 * np.log10(f[(fr >= a) & (fr < b)].sum() / f.sum() + 1e-9))
    print(os.path.basename(out), f'{len(x) / SR:.1f} s, peak {top:.2f}, dB low {band(20, 150)} lowmid {band(150, 500)} mid {band(500, 2000)} high {band(2000, 6000)} air {band(6000, 16000)}'
          + (f', seam {np.abs(x[0] - x[-1]).max():.4f}' if loops else ''))
