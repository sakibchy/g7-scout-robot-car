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
