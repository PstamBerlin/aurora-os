#!/usr/bin/env python3
# The music of Aurora Buddies: our own tune, played by a few soft instruments made here, as a loop whose end runs into
# its beginning. Needs numpy.  make-buddies-music.py OUT.wav
import sys, wave
import numpy as np

RATE = 24000		# half of the handheld's 48000: the menu doubles it exactly
BPM = 102
BEAT = 60 / BPM
BARS = 24
N = int(round(BARS * 4 * BEAT * RATE))
mix = np.zeros(N)
rng = np.random.default_rng(7)

def hz(note):	# "F4", "Bb3"
	step = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[note[0]]
	step += note.count("b") * -1 + note.count("#")
	return 440 * 2 ** ((step + 12 * (int(note[-1]) + 1) - 69) / 12)

def put(at, sound, level):	# at: in beats; what runs over the end comes in again at the start
	i = int(round(at * BEAT * RATE)) % N
	idx = (i + np.arange(len(sound))) % N
	np.add.at(mix, idx, sound * level)

def swing(at):		# the second half of each beat a little late
	return at + (.09 if abs(at % 1 - .5) < .01 else 0)

def marimba(f, long=.9):
	t = np.arange(int(long * RATE)) / RATE
	s = np.sin(2 * np.pi * f * t) * np.exp(-t * 6) + .28 * np.sin(2 * np.pi * f * 3.9 * t) * np.exp(-t * 22) + .1 * np.sin(2 * np.pi * f * 9.2 * t) * np.exp(-t * 60)
	return s * np.minimum(1, t / .003) * np.minimum(1, (long - t) / .05)

def bell(f, long=1.8):
	t = np.arange(int(long * RATE)) / RATE
	s = np.sin(2 * np.pi * f * t + 1.1 * np.exp(-t * 5) * np.sin(2 * np.pi * f * 2 * t)) * np.exp(-t * 2.6)
	return s * np.minimum(1, t / .004) * np.minimum(1, (long - t) / .1)

def bass(f, beats):
	n = int(beats * BEAT * RATE)
	t = np.arange(n) / RATE
	s = np.sin(2 * np.pi * f * t) + .35 * np.sin(4 * np.pi * f * t) * np.exp(-t * 5) + .12 * np.sin(6 * np.pi * f * t) * np.exp(-t * 9)
	return s * np.exp(-t * 1.6) * np.minimum(1, t / .006) * np.minimum(1, (n / RATE - t) / .03)

def pad(freqs, beats):
	n = int((beats + .6) * BEAT * RATE)
	t = np.arange(n) / RATE
	s = sum(np.sin(2 * np.pi * f * (1 + d) * t + p) for f in freqs for d, p in ((-.0015, 0), (.0015, 1.3)))
	return s * np.minimum(1, t / .25) * np.minimum(1, (n / RATE - t) / .3)

def hiss(long, decay, soft):
	n = int(long * RATE)
	x = rng.standard_normal(n)
	x = np.diff(x, prepend=0)			# only the high part of it
	x = np.convolve(x, np.ones(soft) / soft, "same")
	t = np.arange(n) / RATE
	return x * np.exp(-t * decay) * np.minimum(1, t / .004)

def drum():
	t = np.arange(int(.22 * RATE)) / RATE
	return np.sin(2 * np.pi * (52 * t + 38 * (1 - np.exp(-t * 30)) / 30)) * np.exp(-t * 17) * np.minimum(1, t / .003)

# a bar each: the bass note, and the chord over it
F, DM, BB, C, GM, AM, BBM, EB = (("F2", ["A3", "C4", "E4"]), ("D2", ["A3", "C4", "F4"]), ("Bb1", ["Bb3", "D4", "A4"]), ("C2", ["Bb3", "D4", "E4"]),
	("G2", ["Bb3", "D4", "F4"]), ("A2", ["G3", "C4", "E4"]), ("Bb1", ["Bb3", "Db4", "G4"]), ("Eb2", ["G3", "Bb3", "D4"]))
bars = [F, BB, F, C,  DM, GM, BB, C,  GM, C, AM, DM,  EB, BB, GM, C,  F, BB, AM, DM,  GM, BBM, F, C]
# the melody: bar, beat, note
tune = """
0 0 C5, 0 1.5 A4, 0 2 F4, 0 3 G4, 0 3.5 A4, 1 0.5 D5, 1 2 A4, 1 3 F4,
2 0 C5, 2 1.5 A4, 2 2 F4, 2 3 E4, 2 3.5 F4, 3 0.5 G4, 3 1.5 D4, 3 2.5 E4,
4 0 F4, 4 1 A4, 4 1.5 C5, 4 2.5 F5, 4 3.5 E5, 5 0.5 D5, 5 2 Bb4, 5 3 G4,
6 0 A4, 6 1 Bb4, 6 1.5 D5, 6 3 F5, 7 0 E5, 7 1.5 D5, 7 2 C5,
8 0.5 Bb4, 8 1 D5, 8 2 F5, 8 3.5 D5, 9 0 E5, 9 1.5 C5, 9 2.5 G4,
10 0.5 C5, 10 1 E5, 10 2 G5, 10 3.5 E5, 11 0 F5, 11 1.5 D5, 11 2.5 A4,
12 0 G4, 12 1 Bb4, 12 1.5 D5, 12 3 G5, 13 0.5 F5, 13 1.5 D5, 13 2.5 Bb4,
14 0 D5, 14 1 Bb4, 14 2 G4, 14 3 A4, 15 0 Bb4, 15 1 G4, 15 1.5 E4, 15 3 G4, 15 3.5 A4,
16 0 C5, 16 1.5 A4, 16 2 F4, 16 3 G4, 16 3.5 A4, 17 0.5 D5, 17 2 F5, 17 3 D5,
18 0 E5, 18 1.5 C5, 18 2.5 G4, 19 0 F4, 19 1 A4, 19 1.5 D5, 19 3 C5,
20 0 Bb4, 20 1.5 D5, 20 2.5 F5, 21 0 G5, 21 1.5 F5, 21 2.5 Db5,
22 0 C5, 22 1 A4, 22 1.5 F4, 22 3 C4, 23 0.5 E4, 23 1.5 G4, 23 2.5 Bb4"""
for one in tune.replace("\n", " ").split(","):
	bar, beat, note = one.split()
	at = swing(int(bar) * 4 + float(beat))
	put(at, marimba(hz(note)), .34)
	if 8 <= int(bar) < 16: put(at, bell(hz(note) * 2), .055)	# the middle part shines
for i, (low, chord) in enumerate(bars):
	at = i * 4
	f = hz(low)
	put(at, bass(f, 1.4), .36)
	put(swing(at + 1.5), bass(f * 1.5, .5), .22)
	put(at + 2, bass(f, 1), .3)
	put(swing(at + 3.5), bass(f * 1.5 if i % 2 else f * 2, .45), .2)
	put(at, pad([hz(n) for n in chord], 4), .017)
	for k, off in enumerate((.5, 1.5, 2.5, 3)):	# little answers under the melody
		put(swing(at + off), marimba(hz(chord[k % 3]), .5), .1)
	put(at, drum(), .3); put(swing(at + 2.5), drum(), .2)
	for k in range(8): put(swing(at + k * .5), hiss(.09, 55, 2), (.05 if k % 2 else .028))
	for k in (1, 3): put(at + k, hiss(.16, 28, 4), .1)
for at, note in ((30, "C6"), (31, "E6"), (62, "D6"), (63, "G6"), (94, "Bb5"), (95, "E6")): put(at, bell(hz(note)), .07)

# a small room: the loop's own echoes, so its end rings on into its start
for wait, back in ((.031, .10), (.047, .09), (.083, .07), (.127, .05)): mix += back * np.roll(mix, int(wait * RATE))
mix -= mix.mean()
mix = np.tanh(mix / np.abs(mix).max() * 1.5)
mix *= .5 / np.abs(mix).max()		# it lies under the menu's sounds
with wave.open(sys.argv[1], "wb") as w:
	w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
	w.writeframes((mix * 32767).round().astype("<i2").tobytes())
print("%.1f s, loudest %.2f, average %.3f, step at the seam %.4f (usual step %.4f)" % (N / RATE, np.abs(mix).max(), np.sqrt((mix ** 2).mean()), abs(mix[0] - mix[-1]), np.abs(np.diff(mix)).mean()))
