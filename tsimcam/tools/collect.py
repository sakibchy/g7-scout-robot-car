#!/usr/bin/env python3
"""Collect training photos for an ML model with the car's own camera (see docs/ideas.md).

Photos come from /capture.jpg (always a fresh frame, 320x240) and are saved as
  <out>/<label>/<label>_<session>_<nnn>.jpg
so each label is a folder, ready to upload to Edge Impulse or to load in TensorFlow.

  collect.py stop                       80 photos, one every 0.5 s (move the card around meanwhile)
  collect.py left -n 120 -e 0.3         120 photos, one every 0.3 s
  collect.py nothing --manual           press Enter for each photo (q + Enter to finish)
  collect.py --summary                  how many photos each label has

Tips: film with the camera mounted on the car, at its real height. Vary distance (0.3-2 m), angle,
position in the frame, lighting and background. Collect a "nothing" label too (floor, walls, furniture).

Options: --host g7-scout.local (default; 192.168.4.1 on the car's own WiFi), --out dataset
"""
import argparse
import hashlib
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path


def grab(host, timeout=4):
    with urllib.request.urlopen(f'http://{host}/capture.jpg', timeout=timeout) as r:
        data = r.read()
    if data[:2] != b'\xff\xd8':
        raise ValueError('not a JPEG')
    return data


def summary(out):
    if not out.is_dir():
        print(f'{out}/ does not exist yet')
        return
    rows = sorted((d.name, len(list(d.glob('*.jpg')))) for d in out.iterdir() if d.is_dir())
    for name, n in rows:
        print(f'{name:>12}  {n:4d}  {"#" * min(n // 5, 40)}')
    print(f'{"total":>12}  {sum(n for _, n in rows):4d}')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('label', nargs='?', help='folder name, e.g. stop, left, right, uturn, nothing')
    ap.add_argument('-n', type=int, default=80, help='photos to take (default 80)')
    ap.add_argument('-e', '--every', type=float, default=0.5, help='seconds between photos (default 0.5)')
    ap.add_argument('--manual', action='store_true', help='take a photo each time Enter is pressed')
    ap.add_argument('--summary', action='store_true', help='count photos per label and exit')
    ap.add_argument('--host', default='g7-scout.local')
    ap.add_argument('--out', default='dataset', type=Path)
    a = ap.parse_args()

    if a.summary:
        summary(a.out)
        return
    if not a.label or not a.label.replace('_', '').replace('-', '').isalnum():
        ap.error('give a label made of letters/digits, e.g. stop')

    folder = a.out / a.label
    folder.mkdir(parents=True, exist_ok=True)
    session = time.strftime('%Y%m%d-%H%M%S')
    print(f'Saving to {folder}/  (Ctrl-C to stop)')
    if not a.manual:
        print('Starting in 3 s...')
        time.sleep(3)

    saved, last_hash, i = 0, None, 0
    try:
        while saved < a.n:
            if a.manual and input(f'[{saved}] Enter = photo, q = quit: ').strip().lower() == 'q':
                break
            t0 = time.time()
            try:
                data = grab(a.host)
            except (urllib.error.URLError, OSError, ValueError) as e:
                print(f'  capture failed: {e}; retrying')
                time.sleep(1)
                continue
            h = hashlib.sha1(data).digest()
            if h == last_hash:                       # identical frame: camera stalled, skip it
                print('  same frame as before, skipped')
            else:
                last_hash = h
                i += 1
                (folder / f'{a.label}_{session}_{i:03d}.jpg').write_bytes(data)
                saved += 1
                print(f'  {saved}/{a.n}  {len(data) // 1024} KB', end='\r' if not a.manual else '\n', flush=True)
            if not a.manual:
                time.sleep(max(0.0, a.every - (time.time() - t0)))
    except KeyboardInterrupt:
        pass
    print(f'\nSaved {saved} photos of "{a.label}".')
    summary(a.out)


if __name__ == '__main__':
    sys.exit(main())
