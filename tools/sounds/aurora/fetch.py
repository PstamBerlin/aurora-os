#!/usr/bin/env python3
"""Gets the recordings that real.py plays with: single notes of the Versilian Community Sample Library (CC0,
github.com/sgossner/VCSL), 274 MB, each checked against the list in fetch.json. usage: fetch.py [FOLDER]"""
import concurrent.futures, hashlib, json, os, sys, urllib.parse, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/tools/starlight-sounds/vcsl')
WHERE = 'https://raw.githubusercontent.com/sgossner/VCSL/master/'


def right(data, size, sha):    # (GitHub's own sum of a file)
    return len(data) == size and hashlib.sha1(b'blob %d\0' % size + data).hexdigest() == sha


def get(path, size, sha):    # (kept without VCSL's two upper folders)
    to = os.path.join(FOLDER, '/'.join(path.split('/')[2:]))
    if os.path.exists(to) and right(open(to, 'rb').read(), size, sha): return 0
    data = urllib.request.urlopen(WHERE + urllib.parse.quote(path), timeout=60).read()
    if not right(data, size, sha): raise SystemExit(f'{path} is not the file on the list')
    os.makedirs(os.path.dirname(to), exist_ok=True)
    open(to, 'wb').write(data)
    return 1


with concurrent.futures.ThreadPoolExecutor(6) as pool:
    new = sum(pool.map(lambda f: get(*f), json.load(open(os.path.join(HERE, 'fetch.json')))))
print(f'all there, {new} of them new')
