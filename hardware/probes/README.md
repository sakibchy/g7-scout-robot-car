# Probe dumps

Raw output of the hardware probe scripts, kept as a record. Re-run them whenever a board is connected
(especially a different one), then summarise anything new in the matching `hardware/*.md`.

| Script | Board | Summary |
|---|---|---|
| `stm32/tools/probe.sh` | STM32 behind the ST-LINK | `../stm32-blue-pill.md` |
| `tsimcam/tools/probe.sh [ip]` | T-SIMCam over USB + WiFi | `../tsimcam-board.md` |
