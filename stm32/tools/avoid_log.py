#!/usr/bin/env python3
"""Record an Avoid-mode run over WiFi and say why the car turned.

    python3 tools/avoid_log.py [--host 192.168.0.200] [--secs 90]

Start Avoid on the phone page as usual (the page must stay open: Avoid stops when it closes), then run this.
It only reads /status (10 times a second) and never drives. Each turn is printed with the reason the STM32 gave
(telemetry flags in Avoid mode, docs/protocol.md: bits 5-6 = 1 too close, 2 wedged, 3 no echo; bit 7 = backing off or
turning) and the distances just before it. The whole log is saved to hardware/probes/avoid-run-<time>.json.
"""
import argparse, json, os, time, urllib.request

WHY = {0: "-", 1: "too close", 2: "wedged (distance not changing)", 3: "no echo"}

def status(host):
    with urllib.request.urlopen(f"http://{host}/status", timeout=1) as r:
        return json.load(r)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.0.200")
    ap.add_argument("--secs", type=float, default=90)
    a = ap.parse_args()
    log, t0, last = [], time.time(), None
    turning_since, turns = None, []
    print("recording; press Ctrl+C to stop early")
    try:
        while time.time() - t0 < a.secs:
            t = time.time() - t0
            try:
                s = status(a.host)["stm"]
            except Exception as e:
                print(f"{t:6.1f}  no answer ({e.__class__.__name__})"); time.sleep(0.2); continue
            if not s["v"]:
                print(f"{t:6.1f}  STM32 not reporting (link wire A9/A10/GND?)"); time.sleep(0.5); continue
            fl, mode, d = s["flags"], s["mode"], s["dist"]
            why, turning = (fl >> 5) & 3, bool(fl & 0x80)
            row = {"t": round(t, 2), "mode": mode, "dist": d, "why": why if mode == 4 else 0,
                   "turning": turning and mode == 4, "flags": fl}
            log.append(row)
            if mode == 4:
                if row["turning"] and turning_since is None:
                    turning_since = t
                    before = [r["dist"] for r in log[-11:-1]]
                    print(f"{t:6.1f}  TURN  because {WHY[why]:<31} distances before: {before}")
                elif not row["turning"] and turning_since is not None:
                    turns.append({"t": round(turning_since, 2), "secs": round(t - turning_since, 2), "why": why})
                    print(f"{t:6.1f}  drive on after {t - turning_since:.1f} s turning, distance {d}")
                    turning_since = None
            elif last is None or last["mode"] != mode:
                print(f"{t:6.1f}  mode {mode} (Avoid is 4)")
            last = row
            time.sleep(max(0, 0.1 - (time.time() - t0 - t)))
    except KeyboardInterrupt:
        pass
    av = [r for r in log if r["mode"] == 4]
    if av:
        tt = sum(1 for r in av if r["turning"]) / len(av) * 100
        print(f"\nAvoid for {len(av) / 10:.0f} s: turning {tt:.0f} % of the time, {len(turns)} turns")
        for k in (1, 2, 3):
            n = [x for x in turns if x["why"] == k]
            if n:
                print(f"  {WHY[k]:<31} {len(n):3d} turns, average {sum(x['secs'] for x in n) / len(n):.1f} s")
        print(f"  readings with no echo (255): {sum(1 for r in av if r['dist'] == 255) / len(av) * 100:.0f} %")
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "..", "..", "hardware", "probes", time.strftime("avoid-run-%Y-%m-%d-%H%M.json"))
    with open(out, "w") as f:
        json.dump({"host": a.host, "turns": turns, "log": log}, f, indent=0)
    print("saved", os.path.normpath(out))

if __name__ == "__main__":
    main()
