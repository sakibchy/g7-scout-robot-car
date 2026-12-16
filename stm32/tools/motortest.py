#!/usr/bin/env python3
"""Motor test with the wheels lifted, over the ST-LINK (car in Idle). Run from stm32/:  python3 tools/motortest.py

1. Each wheel forward and back at full speed: checks the right L298N input pin goes high (left forward = IN2,
   left back = IN1, right forward = IN4, right back = IN3, since LEFT_DIR and RIGHT_DIR are -1 in motor.c).
2. Both wheels forward at 10, 20, ... 100 %: measures the real pin duty (software PWM, 100 Hz).
For every step it also reads the T-SIMCam microphone (/status snd.db), a rough hint of whether the wheels turn:
a turning gearbox is louder than a stalled, humming motor. Watch the wheels too.
Results: hardware/probes/motors-<date>.json.
"""
import json, os, statistics as st, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import systest as T

GPIOB_IDR = 0x40010C08
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def main():
    host = sys.argv[1] if len(sys.argv) > 1 else "192.168.0.200"
    o = T.OCD(); car = T.Car(o, T.nm(), host)
    R = {"date": time.strftime("%Y-%m-%d %H:%M:%S")}

    def mic(n=3):
        v = []
        for _ in range(n):
            try: v.append(car.http("/status")["snd"]["db"])
            except Exception: pass
            time.sleep(0.12)
        return round(st.mean(v), 1) if v else None

    def step(left, right, ms=1500):
        car.pulse(left, right, ms)
        time.sleep(0.3)
        smp = o.sample(GPIOB_IDR, 250)
        db = mic()
        d = [round(T.duty(smp, p), 2) for p in (12, 13, 14, 15)]
        time.sleep(max(0, ms / 1000 - 0.3 - 0.25 - 0.4) + 0.2 + 0.6)   # rest of the pulse, the brake, a gap
        return d, db

    try:
        if car.drive_state()["mode"] != "Idle":
            raise SystemExit("put the car in Idle first")
        R["quiet_db"] = mic(5)
        T.say(f"microphone with motors off: {R['quiet_db']} dB")

        T.say("1. direction: full speed, one wheel at a time")
        want = {"left forward": (2, 1), "left back": (1, 2), "right forward": (4, 3), "right back": (3, 4)}
        rows = []
        for name, (l, r) in (("left forward", (1000, 0)), ("left back", (-1000, 0)),
                             ("right forward", (0, 1000)), ("right back", (0, -1000))):
            d, db = step(l, r)
            on, off = want[name]
            ok = d[on - 1] > 0.95 and all(d[i] < 0.05 for i in range(4) if i != on - 1)
            rows.append({"test": name, "IN1..IN4_duty": d, "expected_high": f"IN{on}", "ok": ok, "mic_db": db})
            T.say(f"   {name:14} IN1..4 {d}  expected IN{on} only: {'OK' if ok else 'WRONG'}   mic {db} dB")
        R["direction"] = rows

        T.say("2. speed sweep: both wheels forward")
        sweep = []
        for pct in range(10, 101, 10):
            d, db = step(pct * 10, pct * 10)
            sweep.append({"cmd_pct": pct, "IN2_duty": d[1], "IN4_duty": d[3], "others": [d[0], d[2]], "mic_db": db})
            T.say(f"   {pct:3} %   IN2 {d[1]:.2f}  IN4 {d[3]:.2f}   (IN1 {d[0]:.2f} IN3 {d[2]:.2f})   mic {db} dB")
        R["sweep"] = sweep
        car.pulse(0, 0, 100); time.sleep(0.4)
        end = o.sample(GPIOB_IDR, 50)
        R["after"] = {"IN1..IN4_duty": [round(T.duty(end, p), 2) for p in (12, 13, 14, 15)], "drive": car.drive_state()}
        T.say("after:", R["after"])
    finally:
        try: car.pulse(0, 0, 100)
        except Exception: pass
        o.close()
        out = os.path.join(ROOT, "hardware", "probes", f"motors-{time.strftime('%Y-%m-%d')}.json")
        json.dump(R, open(out, "w"), indent=1)
        T.say("saved", out)


if __name__ == "__main__":
    main()
