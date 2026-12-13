#!/usr/bin/env python3
"""Drive the robot car from a program (e.g. Claude on the laptop), in short timed pulses.

The board caps every pulse (AGENT_MAX_PCT / AGENT_MAX_MS in src/config.h) and stops by
itself when it ends. The phone page's E-STOP and any human input on the pad/stick win.

  agent_drive.py status                 what the car senses right now
  agent_drive.py snap [file.jpg]        save a camera frame (default: snap.jpg) + status
  agent_drive.py go T S MS              throttle T, steer S (-40..40), for MS ms (<= 1000)
  agent_drive.py mode N                 request a mode: 1 idle, 2 manual, 3 line, 4 avoid, 5 follow
  agent_drive.py stop                   cancel the current pulse

Options: --host 192.168.0.200 (default; use 192.168.4.1 on the car's own AP)
"""
import argparse
import json
import sys
import time
import urllib.error
import urllib.request

MODES = ['--', 'Idle', 'Manual', 'Line', 'Avoid', 'Follow']


def get(host, path, timeout=3):
    try:
        with urllib.request.urlopen(f'http://{host}{path}', timeout=timeout) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:      # 409 = refused (E-STOP / human driving)
        return e.code, e.read()


def summary(j):
    s, t, a = j['stm'], j['tgt'], j['app']
    stm = (f"mode {MODES[s['mode']] if s['mode'] < len(MODES) else s['mode']}, "
           f"dist {s['dist'] if s['dist'] < 255 else '--'} cm, "
           f"line {s['line']:05b}, batt {s['batt']:.1f} V") if s['v'] else 'STM32 not connected'
    tgt = f"target x {t['x']:+d} size {t['sz']} ({t['px']} px)" if t['v'] else 'no target'
    return (f"{stm} | {tgt} | estop {'ON' if a['e'] else 'off'} | "
            f"agent pulse {a.get('agent', 0)} ms left | video {j['fps']:.0f} fps")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--host', default='192.168.0.200')
    ap.add_argument('cmd', choices=['status', 'snap', 'go', 'mode', 'stop'])
    ap.add_argument('args', nargs='*')
    o = ap.parse_args()

    if o.cmd == 'status':
        print(summary(json.loads(get(o.host, '/status')[1])))
    elif o.cmd == 'snap':
        out = o.args[0] if o.args else 'snap.jpg'
        code, body = get(o.host, '/capture.jpg')
        if code != 200:
            sys.exit(f'snapshot failed: HTTP {code}')
        open(out, 'wb').write(body)
        print(f'saved {out} ({len(body)} B) | ' + summary(json.loads(get(o.host, '/status')[1])))
    elif o.cmd == 'go':
        if len(o.args) != 3:
            sys.exit('usage: go THROTTLE STEER MS')
        t, s, ms = (int(x) for x in o.args)
        code, body = get(o.host, f'/agent?t={t}&s={s}&ms={ms}')
        if code != 200:
            sys.exit(f'refused: {body.decode()}')
        print(f'pulse t={t} s={s} for {ms} ms (board caps apply)')
        time.sleep(ms / 1000 + 0.15)             # let it finish, then report where we are
        print(summary(json.loads(get(o.host, '/status')[1])))
    elif o.cmd == 'mode':
        n = int(o.args[0])
        code, body = get(o.host, f'/agent?m={n}&ms=0')
        print(('requested mode ' + MODES[n]) if code == 200 else f'refused: {body.decode()}')
    elif o.cmd == 'stop':
        get(o.host, '/agent?stop=1')
        print('stopped')


if __name__ == '__main__':
    main()
