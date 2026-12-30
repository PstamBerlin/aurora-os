#!/usr/bin/env python3
"""Aurora's music and sounds, made and put into the theme: system/rootfs/usr/share/banana/themes/aurora/music.
Needs numpy, scipy, ffmpeg, a C++ compiler and, for all but the others, the recordings (fetch.py).
usage: make.py [WORKDIR] [home] [short] [apps] [others]: the home screen's song, the clicks and little tunes, the apps'
songs, the other songs for the home screen; without a word all four."""
import concurrent.futures, os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '../../../system/rootfs/usr/share/banana/themes/aurora/music')
work = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
what = sys.argv[2:] or ['home', 'short', 'apps', 'others']
os.makedirs(work, exist_ok=True)
pool = concurrent.futures.ThreadPoolExecutor(3)    # (a song needs a few hundred MB while it is made)


def start(tool, *args): return pool.submit(subprocess.run, [sys.executable, os.path.join(HERE, tool), *args], stdout=subprocess.DEVNULL)


def pack(pairs):
    for _, dst in pairs: os.makedirs(os.path.dirname(dst), exist_ok=True)
    subprocess.run([f'{work}/pack', *[f for p in pairs for f in p]], check=True)


def plain(src, dst, *how): subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', src, *how, dst], check=True)


subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-o', f'{work}/pack', os.path.join(HERE, 'pack.cpp')], check=True)
run, songs = [], []
if 'home' in what:
    run += [start('home.py', work), start('home.py', work, 'evening')]
    songs += [('home', 'home'), ('evening', 'evening')]
if 'short' in what: run.append(start('short.py', work))
if 'apps' in what:
    APPS = 'settings', 'files', 'mail', 'buddies', 'consoles', 'badges', 'media', 'friends'
    run += [start('apps.py', work, a) for a in APPS]
    songs += [(a, a) for a in APPS]
if 'others' in what:
    run += [start('plaza.py', work), *[start('menus.py', work, s) for s in ('bubbles', 'moonrise', 'weekend')]]
    if os.path.isdir('/Library/Application Support/GarageBand/Instrument Library/Sampler/Sampler Files/French Horns'):    # (else the one that is there stays)
        run.append(start('knights.py', work)); songs.append(('knights', 'knights'))
    songs += [('Aurora menu', 'plaza'), ('bubbles', 'bubbles'), ('moonrise', 'moonrise'), ('weekend', 'weekend')]
if any([p.result().returncode for p in run]): sys.exit('something could not be made')
if songs: pack([(f'{work}/{src}.wav', f'{OUT}/{name}.wav') for src, name in songs])
if 'short' in what:
    for d in ('tunes', 'clicks'): shutil.rmtree(f'{OUT}/{d}', ignore_errors=True)
    pack([(f'{work}/{d}/{f}', f'{OUT}/{d}/{f}') for d in ('tunes', 'clicks') for f in sorted(os.listdir(f'{work}/{d}'))])
    # the menu inside a game (ui/pause) and BananaUI read plain WAVs with one channel, under the names they have
    for d, rate in (('pause', '48000'), ('sounds', '44100')):
        for f in sorted(os.listdir(f'{work}/{d}')): plain(f'{work}/{d}/{f}', f'{OUT}/../{d}/{f}', '-ac', '1', '-ar', rate, '-c:a', 'pcm_s16le')
