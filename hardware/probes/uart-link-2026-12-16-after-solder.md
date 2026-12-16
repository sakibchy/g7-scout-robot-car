# UART link after soldering the T-SIMCam header (2026-12-16): FAILING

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
