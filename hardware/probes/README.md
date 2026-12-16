# Probe records

Raw output from the hardware probe scripts, and short reports from tests, kept as a record.

Run a probe whenever a board is connected, especially a different board.
Then copy anything new into the matching summary file in `hardware/`.


## Scripts

| Script | What it probes | Summary file |
|---|---|---|
| `stm32/tools/probe.sh` | the STM32, through the ST-LINK | [stm32-blue-pill.md](../stm32-blue-pill.md) |
| `tsimcam/tools/probe.sh [ip]` | the T-SIMCam, over USB and WiFi | [tsimcam-board.md](../tsimcam-board.md) |
| `stm32/tools/probe_link.py` | the UART link, from both boards at once | [uart-link-2026-12-15.md](uart-link-2026-12-15.md) |


## Reports

| Date | Report |
|---|---|
| 2026-12-14 | `stm32-20261214-0146.txt`: STM32 raw probe |
| 2026-12-14 | `tsimcam-20261214-0149.txt`: T-SIMCam raw probe |
| 2026-12-15 | [uart-link-2026-12-15.md](uart-link-2026-12-15.md): UART link measured from both ends |
| 2026-12-15 | [line-sensor-2026-12-15.md](line-sensor-2026-12-15.md): 5-channel line sensor |
| 2026-12-16 | [uart-link-2026-12-16-after-solder.md](uart-link-2026-12-16-after-solder.md): link after soldering the T-SIMCam header. Failing at first (missing GND wire), then 0 errors in 60 s |
| 2026-12-17 | ROM loader during WiFi flashing (no file, see [stm32/README.md](../../stm32/README.md)): direct jump locked the loader to ~2,800 baud (BRR 0x218C at 24 MHz); going through a reset fixed it |
| 2026-12-17 | [system-2026-12-17.json](system-2026-12-17.json): whole-car live test (`stm32/tools/systest.py`): link, sensors, speed duty sweep, Manual mixing, E-STOP 19 ms, page closed 0.4 s |
| 2026-12-17 | [obstacle-run-2026-12-17.json](obstacle-run-2026-12-17.json): Obstacle mode, wheels lifted: brake, spin, STUCK after 4 s |
| 2026-12-17 | WiFi-flash byte errors (no file): ROM-loader reads of 16 / 128 / 256 bytes were refused 1 of 200, 2 of 100, 4 of 60 times: about one damaged byte per 4 to 6 KB the Blue Pill sends |
