# UART link after soldering the T-SIMCam header (2026-12-16): fixed, it was a missing ground

Run with `stm32/tools/probe_link.py`: 10.5 s, both boards powered from the laptop over USB (so ground is shared through the laptop too).
Raw data: [uart-link-2026-12-16-after-solder.json](uart-link-2026-12-16-after-solder.json).

| Measure | 2026-12-15 (header pressed) | 2026-12-16 (soldered) |
|---|---|---|
| T-SIMCam to STM32, valid messages | 20.0 per second | **10.3 per second** |
| Bytes received by the STM32 | 260 per second | 321 per second (extra = garbage) |
| Framing errors | 0 during the test | **about 1,030 per second** |
| Noise errors | 0 during the test | **about 780 per second** |
| CRC errors | 0 | 0 |
| STM32 to T-SIMCam, valid | 10 per second | **0** (4 bad in 10 s) |
| PA10 (RX) sampled low | 6 of 400 | **198 of 400**, in runs of up to 23 samples |

The T-SIMCam itself is fine: sending 19.9 per second, up 90 s, heap 169 KB, on home WiFi at 192.168.0.200.

**Reading:** both directions are broken and PA10 sits low half the time, which looks like a floating or badly connected line,
not a baud or firmware problem (USART1 registers are the same as on 2026-12-15). Suspects: a cold or missing solder joint on
IO45/IO46, wires on the wrong header pins, a loose jumper, or a solder bridge between neighbouring pins.

## Retests the same day (after the user re-did the wires)

| Test | Good messages | Framing errors | A10 read low |
|---|---|---|---|
| 1st retest, A10 floating | 4.6 per second | about 1,440 per second | 192 of 400 |
| same, A10 pull-up on (5 s) | 0.2 per second | about 1,220 per second | |
| 2nd retest, A10 floating | 4.0 per second | about 93 per second | 197 of 400 (108 of 200 in a quick check) |
| same, A10 pull-up on (5 s) | 11.8 per second | about 74 per second | 57 of 200 |

The T-SIMCam still received nothing valid from the STM32 (0 good, about 0.7 bad per second).

A healthy UART line idles high (6 of 400 low on 2026-12-15). Reading low 28 to 50% of the time, and doing better with a pull-up,
looks like IO45 is being dragged towards ground: a solder bridge, flux residue or a touching jumper between IO45 and a neighbouring
pin (most likely GND), rather than a wire that is simply off. The pull-up was switched back off after each test.

## Cause and fix: the GND wire was not connected

The T-SIMCam was not powered from the laptop (it never showed up on USB), so without the GND wire the two boards had no common ground.
Everything above is what a UART does with no shared ground. Once GND was connected
([raw data](uart-link-2026-12-16-fixed.json)):

| Measure | Result | Expected |
|---|---|---|
| T-SIMCam to STM32 | 20.0 messages, 260 bytes per second | 20, 260 |
| STM32 to T-SIMCam | 10.0 valid per second, 0 bad | 10 |
| Framing, noise, CRC, overrun errors | 0 | 0 |
| A10 read low | 8 of 400 | about 1% |
| 60 s soak, nobody touching the header | 1,206 messages, 15,678 bytes, **0 errors**; T-SIMCam got 603 good, 0 bad | |

**The soldered header works.** The 2026-12-15 dropouts are gone.
