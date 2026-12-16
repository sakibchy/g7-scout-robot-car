#!/usr/bin/env python3
"""Whole-car live test: reads the Blue Pill over the ST-LINK (one OpenOCD session, TCL port 6666) while driving it
over WiFi through the T-SIMCam. WHEELS LIFTED. ST-LINK wired SWDIO/SWCLK/GND (no 3.3V on battery).

    cd stm32 && python3 tools/systest.py [--host 192.168.0.200] [--skip-motors]

Writes hardware/probes/system-<date>.json. Steps: snapshot, link rate, sensors, motor sweep with measured PWM duty
(IN-pin sampling), Manual mode over WiFi, E-STOP and page-closed stops with latency, Obstacle mode, back to Idle.
"""
import argparse, glob, json, os, socket, subprocess, sys, time, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
ELF = os.path.join(HERE, "..", ".pio", "build", "bluepill", "firmware.elf")
GPIOB_IDR = 0x40010C08
MODES = {0: "none", 1: "Idle", 2: "Manual", 3: "Line", 4: "Obstacle", 5: "Follow"}
REASONS = ["ok", "link lost", "page closed", "E-STOP", "forward blocked", "Obstacle gave up", "ultrasonic silent", "Follow: band lost"]


def nm():
    tool = glob.glob(os.path.expanduser("~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"))[0]
    out = subprocess.run([tool, ELF], capture_output=True, text=True).stdout
    return {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}


class OCD:
    def __init__(self):
        d = glob.glob(os.path.expanduser("~/.platformio/packages/tool-openocd*/"))[0]
        self.p = subprocess.Popen([d + "bin/openocd", "-s", d + "scripts", "-f", "interface/stlink.cfg",
                                   "-f", "target/stm32f1x.cfg", "-c", "tcl_port 6666", "-c", "init"],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                self.s = socket.create_connection(("127.0.0.1", 6666), timeout=5); break
            except OSError:
                time.sleep(0.1)
        else:
            raise SystemExit("OpenOCD did not start (ST-LINK stuck? replug it)")

    def tcl(self, cmd):
        self.s.sendall(cmd.encode() + b"\x1a")
        buf = b""
        while not buf.endswith(b"\x1a"):
            buf += self.s.recv(65536)
        return buf[:-1].decode()

    def rd(self, addr, n=1):
        r = self.tcl(f"read_memory 0x{addr:08x} 32 {n}")
        if not r.strip() or "rror" in r:
            raise RuntimeError(f"read 0x{addr:08x}: {r}")
        return [int(x, 0) for x in r.split()]

    def wr(self, addr, v):
        self.tcl(f"mww 0x{addr:08x} 0x{v & 0xffffffff:08x}")

    def sample(self, addr, n):
        # n back-to-back reads on the OpenOCD side (no Python round trips): about 1 ms each
        r = self.tcl(f"set v {{}}; for {{set i 0}} {{$i < {n}}} {{incr i}} {{lappend v [read_memory 0x{addr:08x} 32 1]}}; set v")
        return [int(x, 0) for x in r.split()]

    def close(self):
        try: self.tcl("shutdown")
        except Exception: pass
        self.p.wait(timeout=5)


def s32(v): return v - (1 << 32) if v & 0x80000000 else v


class Car:
    def __init__(self, ocd, sym, host):
        self.o, self.y, self.host, self.cid = ocd, sym, host, 9331

    def drive_state(self):
        m, l, r, why, ob = self.o.rd(self.y["g_drive"], 5)
        return {"mode": MODES.get(m, m), "left": s32(l), "right": s32(r), "reason": REASONS[why] if why < len(REASONS) else why, "obstacle": ob}

    def link(self):
        v = self.o.rd(self.y["g_link"], 11)
        return {"bytes": v[0], "frames": v[1], "crc": v[2], "framing": v[7], "noise": v[8], "overrun": v[9]}

    def sonar(self):
        e, d, rd, to, last, alive = self.o.rd(self.y["g_sonar"], 6)
        return {"echo_us": e, "dist_cm": d, "readings": rd, "timeouts": to, "alive_ms": alive}

    def line(self):
        raw, bits, ch = self.o.rd(self.y["g_line"], 3)
        return {"raw": f"{raw:05b}", "bits": f"{bits:05b}", "changes": ch}

    def obst(self):
        st, d, n, t = self.o.rd(self.y["g_obst"], 4)
        return {"state": ["CRUISE", "BRAKE", "BACK", "TURN", "STUCK"][st] if st < 5 else st, "turn": s32(d), "avoids": n}

    def tick(self): return self.o.rd(self.y["uwTick"])[0]

    def http(self, path):
        return json.load(urllib.request.urlopen(f"http://{self.host}{path}", timeout=2))

    def cmd(self, t=0, s=0, m=None, e=0, r=0):
        q = f"/cmd?t={t}&s={s}&c={self.cid}" + (f"&m={m}" if m else "") + ("&e=1" if e else "") + ("&r=1" if r else "")
        return self.http(q)

    def pulse(self, left, right, ms):            # Idle-only laptop pulse (g_cmd), soft PWM applies
        a = self.y["g_cmd"]
        self.o.wr(a + 4, left); self.o.wr(a + 8, right); self.o.wr(a + 12, ms)
        self.o.wr(a, self.o.rd(a)[0] + 1)


def duty(samples, pin):
    return sum(1 for v in samples if v >> pin & 1) / len(samples)


def say(*a):
    print(*a, flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.0.200")
    ap.add_argument("--skip-motors", action="store_true")
    a = ap.parse_args()
    R = {"date": time.strftime("%Y-%m-%d %H:%M:%S")}
    sym = nm()
    o = OCD()
    car = Car(o, sym, a.host)
    try:
        # ---- 1. snapshot
        st = car.http("/status")
        R["snapshot"] = {"stm32": {"drive": car.drive_state(), "link": car.link(), "sonar": car.sonar(),
                                   "line": car.line(), "tick_ms": car.tick()},
                         "tsimcam": st}
        try: R["snapshot"]["tsimcam_mem"] = car.http("/mem")
        except Exception as ex: R["snapshot"]["tsimcam_mem"] = str(ex)
        say("1 snapshot: STM32", R["snapshot"]["stm32"]["drive"], "| T-SIMCam up", st["res"]["up"], "s, heap",
            st["res"]["heap"], ", temp", st["res"]["temp"], "C, rssi", st["wifi"]["rssi"], ", cam fps", st["fps"], "track fps", st["tfps"])

        # ---- 2. link rate both ways, 5 s
        l0, t0, e0 = car.link(), time.time(), car.http("/status")
        time.sleep(5)
        l1, t1, e1 = car.link(), time.time(), car.http("/status")
        dt = t1 - t0
        R["link"] = {"seconds": round(dt, 2),
                     "to_stm32_frames_per_s": round((l1["frames"] - l0["frames"]) / dt, 2),
                     "to_stm32_bytes_per_s": round((l1["bytes"] - l0["bytes"]) / dt, 1),
                     "to_stm32_errors": {k: l1[k] - l0[k] for k in ("crc", "framing", "noise", "overrun")},
                     "to_tsimcam_ok_per_s": round((e1["stm"]["ok"] - e0["stm"]["ok"]) / dt, 2),
                     "to_tsimcam_bad": e1["stm"]["bad"] - e0["stm"]["bad"]}
        say("2 link:", R["link"])

        # ---- 3. sensors, 5 s
        s0, n0 = car.sonar(), car.line()
        seen = set()
        for _ in range(25):
            seen.add(car.line()["bits"]); time.sleep(0.2)
        s1, n1 = car.sonar(), car.line()
        R["sensors"] = {"sonar": {"readings_in_5s": s1["readings"] - s0["readings"], "timeouts_in_5s": s1["timeouts"] - s0["timeouts"],
                                  "last_dist_cm": s1["dist_cm"], "alive": (car.tick() - s1["alive_ms"]) < 300 if s1["alive_ms"] else False},
                        "line": {"patterns_seen": sorted(seen), "changes_in_5s": n1["changes"] - n0["changes"], "last": n1}}
        say("3 sensors:", R["sensors"])

        # ---- 4. motor sweep with measured duty (Idle pulses), wheels lifted
        if not a.skip_motors:
            say("4 motor sweep: both wheels forward 20,30,...,100 %, 1.5 s each, then 50 % reverse")
            sweep = []
            for pct in list(range(20, 101, 10)) + [-50]:
                car.pulse(pct * 10, pct * 10, 1500)
                time.sleep(0.25)
                smp = o.sample(GPIOB_IDR, 300)
                row = {"cmd_pct": pct, "IN1": round(duty(smp, 12), 2), "IN2": round(duty(smp, 13), 2),
                       "IN3": round(duty(smp, 14), 2), "IN4": round(duty(smp, 15), 2), "samples": len(smp)}
                sweep.append(row)
                say(f"   {pct:4} %  IN1 {row['IN1']:.2f}  IN2 {row['IN2']:.2f}  IN3 {row['IN3']:.2f}  IN4 {row['IN4']:.2f}")
                time.sleep(1.6)
            car.pulse(0, 0, 100)
            R["motor_sweep"] = sweep

        # ---- 5. Manual mode over WiFi
        car.cmd(r=1)
        for _ in range(5): car.cmd(t=1); time.sleep(0.1)                   # take the drive slot
        for _ in range(15): car.cmd(m=2); time.sleep(0.1)
        man = {"mode_after_request": car.drive_state()["mode"]}
        rows = []
        for name, t, s in [("forward 40", 40, 0), ("reverse 40", -40, 0), ("spin right 50", 0, 50), ("curve left", 40, -30)]:
            end = time.time() + 1.5
            while time.time() < end: car.cmd(t=t, s=s, m=2); time.sleep(0.1)
            d = car.drive_state(); smp = o.sample(GPIOB_IDR, 200)
            rows.append({"test": name, "throttle": t, "steer": s, "motor_left": d["left"], "motor_right": d["right"], "reason": d["reason"],
                         "IN1..4 duty": [round(duty(smp, p), 2) for p in (12, 13, 14, 15)]})
            say(f"5 manual {name:14} -> motors L {d['left']:5} R {d['right']:5}  IN duty {rows[-1]['IN1..4 duty']}")
        man["drive"] = rows

        # E-STOP latency: drive, press E-STOP, poll g_drive until stopped
        end = time.time() + 1.0
        while time.time() < end: car.cmd(t=40, m=2); time.sleep(0.1)
        t0 = time.time(); car.cmd(t=40, m=2, e=1)
        while True:
            d = car.drive_state()
            if d["left"] == 0 and d["right"] == 0: break
            if time.time() - t0 > 3: break
            car.cmd(t=40, m=2)
        man["estop"] = {"stop_latency_ms": round((time.time() - t0) * 1000), "reason": car.drive_state()["reason"]}
        car.cmd(r=1)
        say("5 E-STOP:", man["estop"])

        # page closed: drive, then stop sending /cmd
        end = time.time() + 1.0
        while time.time() < end: car.cmd(t=40, m=2); time.sleep(0.1)
        t0 = time.time()
        while True:
            d = car.drive_state()
            if d["left"] == 0 and d["right"] == 0: break
            if time.time() - t0 > 3: break
        man["page_closed"] = {"stop_latency_ms": round((time.time() - t0) * 1000), "reason": car.drive_state()["reason"],
                              "expected": "about 500 ms (T-SIMCam app timeout) + up to 50 ms frame"}
        say("5 page closed:", man["page_closed"])
        R["manual"] = man

        # ---- 6. Obstacle mode
        for _ in range(15): car.cmd(m=4); time.sleep(0.1)
        obs = []
        for _ in range(10):
            car.cmd(m=4); time.sleep(0.2)
            obs.append({**car.drive_state(), **car.obst(), "dist": car.sonar()["dist_cm"]})
        R["obstacle_mode"] = obs
        say("6 obstacle mode:", obs[0], "...", obs[-1])

        # ---- 7. back to Idle
        for _ in range(15): car.cmd(m=1); time.sleep(0.1)
        R["end"] = {"drive": car.drive_state(), "link": car.link()}
        say("7 end:", R["end"]["drive"])
    finally:
        try: car.pulse(0, 0, 100)
        except Exception: pass
        o.close()
        out = os.path.join(ROOT, "hardware", "probes", f"system-{time.strftime('%Y-%m-%d')}.json")
        json.dump(R, open(out, "w"), indent=1)
        say("saved", out)


if __name__ == "__main__":
    main()
