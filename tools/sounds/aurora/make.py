#!/usr/bin/env python3
"""Aurora's music and sounds, made and put into the theme: system/rootfs/usr/share/banana/themes/aurora/music.
Needs numpy, scipy, ffmpeg and a C++ compiler. usage: make.py [WORKDIR]"""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '../../../system/rootfs/usr/share/banana/themes/aurora/music')
BUDDIES = os.path.join(HERE, '../make-buddies-music.py')
work = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
os.makedirs(work, exist_ok=True)


def pack(pairs):
    for _, dst in pairs: os.makedirs(os.path.dirname(dst), exist_ok=True)
    subprocess.run([f'{work}/pack', *[f for p in pairs for f in p]], check=True)


subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-o', f'{work}/pack', os.path.join(HERE, 'pack.cpp')], check=True)
run = [subprocess.Popen([sys.executable, os.path.join(HERE, f), work], stdout=subprocess.DEVNULL) for f in ('water.py', 'plaza.py')]
for s in ('bubbles', 'moonrise', 'weekend'):
    run.append(subprocess.Popen([sys.executable, os.path.join(HERE, 'menus.py'), work, s], stdout=subprocess.DEVNULL))
subprocess.run([sys.executable, os.path.join(HERE, 'tunes.py'), work], check=True)
subprocess.run([sys.executable, BUDDIES, f'{work}/buddies.wav'], check=True)
if any(p.wait() for p in run): sys.exit('a song failed')
# (Aurora Buddies' tune is made at 24 kHz, and louder than the others)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{work}/buddies.wav', '-af', 'volume=-3dB', '-ar', '48000', f'{work}/buddies48.wav'], check=True)
shutil.rmtree(OUT, ignore_errors=True)
songs = [(f'{work}/{src}.wav', f'{OUT}/{name}.wav') for src, name in
         (('Aurora home', 'home'), ('Aurora home evening', 'evening'), ('Aurora menu', 'plaza'), ('bubbles', 'bubbles'),
          ('moonrise', 'moonrise'), ('weekend', 'weekend'), ('buddies48', 'buddies'))]
short = [(f'{work}/{d}/{f}', f'{OUT}/{d}/{f}') for d in ('tunes', 'clicks') for f in sorted(os.listdir(f'{work}/{d}'))]
pack(songs)
pack(short)
# the menu inside a game (ui/pause) reads plain WAVs, under the names the emulators have
for src, name in (('move2', 'scroll'), ('open', 'select'), ('back', 'back')):
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', f'{work}/clicks/{src}.wav', '-ac', '1', '-c:a', 'pcm_s16le', f'{OUT}/../pause/{name}.wav'], check=True)
