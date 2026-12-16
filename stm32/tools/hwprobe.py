#!/usr/bin/env python3
"""Deep live probe of the Blue Pill and everything wired to it, over the ST-LINK (plus the T-SIMCam over WiFi).
Nothing moves: motors are only read. The car should be in Idle.

    cd stm32 && python3 tools/hwprobe.py [--host 192.168.0.200] [--secs 10]

Checks: clock tree and crystal accuracy, reset cause, backup register, every pin's configuration against the pin map,
USART1 / TIM1 / SysTick setup, the real 3.3 V supply and chip temperature (internal ADC, borrowed for a moment and
switched off again), flash contents against the build, then live statistics: ultrasonic, line sensor, UART link from
both ends, LED, motor pins. Writes hardware/probes/hwprobe-<date>.json and prints a summary.
The ADC is not used by the firmware (battery voltage is not wired yet), so borrowing it is safe; RCC_CFGR's ADC
prescaler and the ADC clock enable are restored afterwards.
"""
import argparse, json, os, sys, time, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import systest as T

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
BIN = os.path.join(HERE, "..", ".pio", "build", "bluepill", "firmware.bin")

RCC, RCC_CR, RCC_CFGR, RCC_APB2ENR, RCC_APB1ENR, RCC_CSR = 0x40021000, 0x40021000, 0x40021004, 0x40021018, 0x4002101C, 0x40021024
GPIO = {"A": 0x40010800, "B": 0x40010C00, "C": 0x40011000}
USART1, TIM1, TIM2, ADC1, BKP_DR1 = 0x40013800, 0x40012C00, 0x40000000, 0x40012400, 0x40006C04

# pin -> (function, allowed CNF/MODE nibbles). 0x2 output 2 MHz, 0x1/0x3 output 10/50 MHz, 0xB AF push-pull 50 MHz,
# 0x4 floating input, 0x8 input with pull-up/down, 0x0 analog.
EXPECT = {
    "A8": ("ultrasonic Echo (TIM1 CH1 input)", {0x4, 0x8}),
    "A9": ("UART TX to T-SIMCam IO46", {0xB, 0x9, 0xA}),
    "A10": ("UART RX from T-SIMCam IO45", {0x4}),
    "A11": ("ultrasonic Trig (output)", {0x1, 0x2, 0x3}),
    "A13": ("SWDIO", {0x8}), "A14": ("SWCLK", {0x8}),
    "A15": ("line S1", {0x4, 0x8}), "B3": ("line S2", {0x4, 0x8}), "B4": ("line S3", {0x4, 0x8}),
    "B5": ("line S4", {0x4, 0x8}), "B8": ("line S5", {0x4, 0x8}),
    "B12": ("L298N IN1", {0x1, 0x2, 0x3}), "B13": ("L298N IN2", {0x1, 0x2, 0x3}),
    "B14": ("L298N IN3", {0x1, 0x2, 0x3}), "B15": ("L298N IN4", {0x1, 0x2, 0x3}),
    "C13": ("onboard LED", {0x1, 0x2, 0x3}),
}
SPARE = ["A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A12", "B0", "B1", "B6", "B7", "B9", "B10", "B11"]
NIB = {0x0: "analog", 0x4: "input floating", 0x8: "input pull", 0x1: "output 10 MHz", 0x2: "output 2 MHz",
       0x3: "output 50 MHz", 0x9: "AF out 10 MHz", 0xA: "AF out 2 MHz", 0xB: "AF out 50 MHz", 0x5: "open-drain 10 MHz",
       0x6: "open-drain 2 MHz", 0x7: "open-drain 50 MHz", 0xD: "AF open-drain 10 MHz", 0xE: "AF open-drain 2 MHz",
       0xF: "AF open-drain 50 MHz"}


def say(*a): print(*a, flush=True)


def pin_cfg(o, name):
    port, n = name[0], int(name[1:])
    reg = GPIO[port] + (0 if n < 8 else 4)
    return (o.rd(reg)[0] >> ((n % 8) * 4)) & 0xF


def adc_read(o, ch, n=64):
    o.wr(ADC1 + 0x34, ch)                                    # SQR3: one conversion of this channel
    vals = []
    for _ in range(n):
        o.wr(ADC1 + 0x08, 0x00DE0001 | (1 << 22))            # ADON|EXTSEL=SWSTART|EXTTRIG|TSVREFE + SWSTART
        for _ in range(50):
            if o.rd(ADC1)[0] & 0x2: break                    # EOC
        vals.append(o.rd(ADC1 + 0x4C)[0] & 0xFFF)
    return sorted(vals)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.0.200")
    ap.add_argument("--secs", type=float, default=10)
    a = ap.parse_args()
    R = {"date": time.strftime("%Y-%m-%d %H:%M:%S")}
    sym = T.nm()
    o = T.OCD()
    car = T.Car(o, sym, a.host)
    try:
        # ---- clocks
        cr, cfgr = o.rd(RCC_CR, 2)
        hse, pll = bool(cr & (1 << 17)), bool(cr & (1 << 25))
        sws = (cfgr >> 2) & 3; mul = ((cfgr >> 18) & 0xF) + 2; src = "HSE (8 MHz crystal)" if cfgr & (1 << 16) else "HSI/2"
        ppre1 = [1, 1, 1, 1, 2, 4, 8, 16][(cfgr >> 8) & 7]; ppre2 = [1, 1, 1, 1, 2, 4, 8, 16][(cfgr >> 11) & 7]
        sysclk = 8 * mul if (cfgr & (1 << 16)) and sws == 2 else None
        R["clock"] = {"RCC_CR": hex(cr), "RCC_CFGR": hex(cfgr), "HSE_ready": hse, "PLL_ready": pll,
                      "system_clock_from": ["HSI", "HSE", "PLL", "?"][sws], "PLL_source": src, "PLL_mul": mul,
                      "SYSCLK_MHz": sysclk, "APB1_MHz": sysclk / ppre1 if sysclk else None, "APB2_MHz": sysclk / ppre2 if sysclk else None}
        say("clock:", R["clock"])

        # ---- reset cause, backup register
        csr = o.rd(RCC_CSR)[0]
        flags = [n for b, n in ((31, "low-power"), (30, "window watchdog"), (29, "independent watchdog"), (28, "software"),
                                (27, "power-on"), (26, "reset pin")) if csr & (1 << b)]
        apb1 = o.rd(RCC_APB1ENR)[0]
        o.wr(RCC_APB1ENR, apb1 | (1 << 27) | (1 << 28)); dr1 = o.rd(BKP_DR1)[0] & 0xFFFF; o.wr(RCC_APB1ENR, apb1)
        R["reset"] = {"RCC_CSR": hex(csr), "flags_since_power_on": flags, "BKP_DR1": hex(dr1),
                      "note": "flags add up until cleared (the firmware never clears them)"}
        say("reset flags:", flags, "| BKP_DR1", hex(dr1), "(0xB007 would mean a WiFi flash is pending)")

        # ---- pins
        pins, bad = {}, []
        for p, (fn, ok) in EXPECT.items():
            v = pin_cfg(o, p); good = v in ok
            pins[p] = {"function": fn, "config": NIB.get(v, hex(v)), "ok": good}
            if not good: bad.append(p)
        idr = {k: o.rd(GPIO[k] + 8)[0] for k in "ABC"}
        odr = {k: o.rd(GPIO[k] + 12)[0] for k in "ABC"}
        spare = {p: NIB.get(pin_cfg(o, p), "?") for p in SPARE}
        R["pins"] = {"used": pins, "mismatches": bad, "spare": spare,
                     "levels": {"A": f"{idr['A']:016b}", "B": f"{idr['B']:016b}", "C13": (idr['C'] >> 13) & 1}}
        say(f"pins: {len(pins) - len(bad)}/{len(pins)} configured as the pin map says", ("MISMATCH: " + ", ".join(bad)) if bad else "")
        say("   spare pins:", ", ".join(f"{p} {c}" for p, c in spare.items()))
        motor = [(odr["B"] >> b) & 1 for b in (12, 13, 14, 15)]
        say("   motor IN1..IN4 output levels:", motor, "(all 0 = stopped)")

        # ---- peripherals
        sr, dr, brr, cr1, cr2, cr3 = o.rd(USART1, 6)
        t1 = o.rd(TIM1, 12)       # CR1 CR2 SMCR DIER SR EGR CCMR1 CCMR2 CCER CNT PSC ARR
        t2cr1 = o.rd(TIM2)[0]
        stc, stl = o.rd(0xE000E010, 2)
        iser = o.rd(0xE000E100, 2)
        R["peripherals"] = {
            "USART1": {"BRR": hex(brr), "baud": round(72e6 / brr) if brr else None, "CR1": hex(cr1),
                       "enabled": bool(cr1 & (1 << 13)), "tx": bool(cr1 & 8), "rx": bool(cr1 & 4), "rx_irq": bool(cr1 & 32), "CR2": hex(cr2), "CR3": hex(cr3)},
            "TIM1_sonar": {"CR1": hex(t1[0]), "running": bool(t1[0] & 1), "SMCR": hex(t1[2]), "CCMR1": hex(t1[6]), "CCER": hex(t1[8]),
                           "PSC": t1[10], "tick_us": (t1[10] + 1) / 72, "ARR": hex(t1[11])},
            "TIM2": {"CR1": hex(t2cr1), "running": bool(t2cr1 & 1), "note": "hardware PWM for ENA/ENB, unused while SOFT_PWM 1"},
            "SysTick": {"CTRL": hex(stc), "LOAD": stl, "period_ms": (stl + 1) / 72000},
            "NVIC_enabled_irqs": [i for i in range(64) if iser[i // 32] & (1 << (i % 32))]}
        say("USART1:", R["peripherals"]["USART1"]["baud"], "baud, enabled", R["peripherals"]["USART1"]["enabled"],
            "| TIM1 tick", R["peripherals"]["TIM1_sonar"]["tick_us"], "us | SysTick", R["peripherals"]["SysTick"]["period_ms"], "ms",
            "| IRQs", R["peripherals"]["NVIC_enabled_irqs"])

        # ---- supply voltage and temperature (internal ADC, restored afterwards)
        apb2 = o.rd(RCC_APB2ENR)[0]
        o.wr(RCC_CFGR, (cfgr & ~(3 << 14)) | (2 << 14))         # ADC clock 72/6 = 12 MHz (max 14)
        o.wr(RCC_APB2ENR, apb2 | (1 << 9))
        o.wr(ADC1 + 0x0C, (7 << 18) | (7 << 21))                # 239.5-cycle sampling for channels 16, 17
        o.wr(ADC1 + 0x2C, 0)
        o.wr(ADC1 + 0x08, 0x00800001); time.sleep(0.01)         # ADON + TSVREFE
        o.wr(ADC1 + 0x08, 0x00800009); time.sleep(0.01)         # reset calibration
        o.wr(ADC1 + 0x08, 0x00800005); time.sleep(0.02)         # calibrate
        vr = adc_read(o, 17)
        ts = adc_read(o, 16)
        o.wr(ADC1 + 0x08, 0); o.wr(RCC_APB2ENR, apb2); o.wr(RCC_CFGR, cfgr)
        med = vr[len(vr) // 2]
        vdd_clean, vdd_med = 1.20 * 4095 / vr[0], 1.20 * 4095 / med
        vs = 1.20 * ts[len(ts) // 2] / med                     # ratio of medians: a shared scale error cancels
        temp = (1.43 - vs) / 0.0043 + 25
        spread = (vr[-1] - vr[0]) / med * 100
        R["power"] = {"VREFINT_raw_quantiles_0_10_50_90_100": [vr[0], vr[6], med, vr[57], vr[-1]],
                      "spread_pct": round(spread, 1),
                      "VDD_V_cleanest_reading": round(vdd_clean, 3), "VDD_V_median": round(vdd_med, 3),
                      "VDD_note": "from the internal 1.20 V reference (typ., 1.16 to 1.24 V). The ADC readings on this "
                                  "board scatter by about 20 % (see stm32-blue-pill.md); the cleanest one matches the ST-LINK",
                      "chip_temp_C": round(temp, 1),
                      "temp_note": "uncalibrated sensor: V25 1.34 to 1.52 V, so +-20 C; good for changes, not absolute"}
        say(f"3.3 V supply: {vdd_clean:.2f} V from the cleanest reading (median gives {vdd_med:.2f} V; readings spread {spread:.0f} %)"
            f" | chip temperature about {temp:.0f} C (rough)")

        # ---- flash vs build
        img = open(BIN, "rb").read(); img += b"\xff" * (-len(img) % 4)
        words = o.rd(0x08000000, len(img) // 4)
        flash = b"".join(w.to_bytes(4, "little") for w in words)
        R["flash"] = {"build_bytes": len(img), "matches_build": flash == img,
                      "first_difference": next((i for i in range(len(img)) if flash[i] != img[i]), None)}
        say("flash matches the current build:", R["flash"]["matches_build"], f"({len(img)} bytes)")

        # ---- live statistics
        s0, l0, n0, k0, t0 = car.sonar(), car.link(), car.line(), car.tick(), time.time()
        g0 = o.rd(sym["g_sonar"] + 24)[0]
        e0 = car.http("/status")
        dists, lines, leds, ages = [], set(), set(), []
        end = t0 + a.secs
        while time.time() < end:
            dists.append(car.sonar()["dist_cm"]); lines.add(car.line()["bits"])
            leds.add((o.rd(GPIO["C"] + 12)[0] >> 13) & 1)
            ages.append(car.tick() - o.rd(sym["g_link"] + 12)[0])
            time.sleep(0.1)
        s1, l1, n1, k1, t1h = car.sonar(), car.link(), car.line(), car.tick(), time.time()
        g1 = o.rd(sym["g_sonar"] + 24)[0]
        e1 = car.http("/status")
        dt = t1h - t0
        v = sorted(x for x in dists if x != 255)
        R["live"] = {
            "seconds": round(dt, 2),
            "mcu_ms_per_host_s": round((k1 - k0) / dt, 1),
            "ultrasonic": {"readings_per_s": round((s1["readings"] - s0["readings"]) / dt, 1),
                           "timeouts": s1["timeouts"] - s0["timeouts"], "glitches_ignored": g1 - g0,
                           "distance_cm": {"min": v[0], "median": v[len(v) // 2], "max": v[-1]} if v else None,
                           "nothing_in_range_samples": dists.count(255)},
            "line_sensor": {"patterns_seen": sorted(lines), "changes": n1["changes"] - n0["changes"], "raw_now": n1["raw"]},
            "link_to_stm32": {"frames_per_s": round((l1["frames"] - l0["frames"]) / dt, 2),
                              "crc": l1["crc"] - l0["crc"], "framing": l1["framing"] - l0["framing"],
                              "noise": l1["noise"] - l0["noise"], "overrun": l1["overrun"] - l0["overrun"],
                              "stray_bytes": (l1["bytes"] - l0["bytes"]) - 13 * (l1["frames"] - l0["frames"]),
                              "longest_gap_ms": max(ages)},
            "link_to_tsimcam": {"frames_per_s": round((e1["stm"]["ok"] - e0["stm"]["ok"]) / dt, 2),
                                "bad": e1["stm"]["bad"] - e0["stm"]["bad"]},
            "led_states_seen": sorted(leds),
            "drive": car.drive_state()}
        L = R["live"]
        say(f"MCU clock: {L['mcu_ms_per_host_s']} ms per second (1000 = exact)")
        say("ultrasonic:", L["ultrasonic"])
        say("line sensor:", L["line_sensor"])
        say("link to STM32:", L["link_to_stm32"], "| to T-SIMCam:", L["link_to_tsimcam"])
        say("LED states seen:", L["led_states_seen"], "| car:", L["drive"])

        # ---- T-SIMCam
        st = e1
        R["tsimcam"] = {"uptime_s": st["res"]["up"], "temp_C": st["res"]["temp"], "camera": st["cam"]["name"],
                        "video_fps": st["fps"], "tracker_fps": st["tfps"], "heap_free": st["res"]["heap"],
                        "heap_min": st["res"]["heapMin"], "psram_free": st["res"]["ps"], "wifi_rssi": st["wifi"]["rssi"],
                        "wifi_clients": st["wifi"]["clients"], "target": st["tgt"], "tracker_cfg": st["cfg"],
                        "sound_db": st.get("snd", {}).get("db")}
        say("T-SIMCam:", R["tsimcam"])
    finally:
        o.close()
        out = os.path.join(ROOT, "hardware", "probes", f"hwprobe-{time.strftime('%Y-%m-%d')}.json")
        json.dump(R, open(out, "w"), indent=1)
        say("saved", out)


if __name__ == "__main__":
    main()
