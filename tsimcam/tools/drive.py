#!/usr/bin/env python3
# Drive G7 Scout from the laptop over WiFi, like the phone page (/cmd heartbeat at 10 Hz, Manual mode).
#   python3 tsimcam/tools/drive.py [http://192.168.0.200]   (G7-Scout AP: http://192.168.4.1)
# Runs: forward, back, spin left/right, E-STOP test, back to Idle. WHEELS UP: no speed pins yet = full speed.
# The first 0.5 s sends t=1 to take the drive slot from any open phone page (a short twitch).
import json, sys, time, urllib.request
BASE = sys.argv[1] if len(sys.argv) > 1 else "http://192.168.0.200"
CID = 7331

def cmd(t=0, s=0, m=None, e=0, r=0):
    q = f"/cmd?t={t}&s={s}&c={CID}" + (f"&m={m}" if m else "") + ("&e=1" if e else "") + ("&r=1" if r else "")
    return json.load(urllib.request.urlopen(BASE + q, timeout=1))

def hold(name, secs, t=0, s=0, m=2, e=0):
    end = time.time() + secs; last = None
    while time.time() < end:
        try: last = cmd(t, s, m, e)
        except Exception as ex: print("  err", ex); last = None
        time.sleep(0.1)
    st = last["stm"] if last else {}
    print(f"{name:14} t={t:4} s={s:4}  car mode {st.get('mode')}  drv {last['app'].get('drv') if last else '?'}  estop {last['app'].get('e') if last else '?'}")

cmd(r=1)
hold("grab slot", 0.5, t=1)            # tiny input to take the drive slot
hold("manual", 1.5, m=2)
hold("forward", 2.0, t=60)
hold("stop", 1.0)
hold("backward", 2.0, t=-60)
hold("stop", 1.0)
hold("spin left", 1.5, s=-60)
hold("spin right", 1.5, s=60)
hold("stop", 1.0)
hold("fwd then ESTOP", 1.0, t=60)
hold("ESTOP held", 1.5, t=60, e=1)
cmd(r=1)
hold("released", 1.0)
hold("idle", 1.5, m=1)
print("done")
