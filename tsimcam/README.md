# T-SIMCam firmware — vision + WiFi co-processor

Runs on the LilyGO T-SIMCam V1.3 (ESP32-S3) with either camera, picked automatically at boot:

| Camera | Tracking | Video | HD (640x480) |
|---|---|---|---|
| OV2640 (hardware JPEG) | ~16 fps | ~16.6 fps | yes |
| GC2145 (raw, fitted since 2026-12-13) | 34.5 fps | ~20-27 fps, software JPEG (esp_new_jpeg) | no |

The OV2640-only firmware is archived as git tag `ov2640-firmware`. GC2145 measurements: `hardware/tsimcam-gc2145.md`.

It:

- streams video and serves the phone control page over WiFi
- tracks the coloured band (HSV threshold → centroid, size, bounding box)
- sends target + app commands to the STM32 over UART at 20 Hz

It **never drives motors**. The STM32 decides everything, including safety stops.

Board facts and Linux quirks come from `~/Development/personal/GodCalc/NOTES.md`.

## Build & flash

```bash
cd tsimcam
pio run                                                    # build
~/.local/bin/pio run -t upload --upload-port /dev/serial/by-id/usb-Espressif*
picocom -b 115200 /dev/serial/by-id/usb-Espressif*   # logs (Ctrl-A Ctrl-X to quit)
```

- If upload can't connect (e.g. the board shows as `303a:8000` UVC or has no serial port): hold **BOOT**, tap **RESET**, release BOOT, upload again.
- **After uploading, press RESET.** The automatic reset over USB does not reliably start the new firmware.
- Use the `/dev/serial/by-id/...` path, because the port can move from `ttyACM0` to `ttyACM1` after a reset.
- Boot log ends with `[boot] ready`, then prints a `[stat] ...` line every 2 s.

## Use it

1. Join WiFi **`G7-RoboCar`** (password `cse331g7`).
2. Open **http://192.168.4.1/**.
3. You get the live video, mode buttons, a drive pad (or W/A/S/D, space = E-STOP), and colour tuning sliders.

To also join a home network, set `STA_SSID`/`STA_PASS` in `src/config.h`. It must be a 2.4 GHz network. The page is then at `http://robocar.local/` or the IP printed on serial.

| Endpoint | What |
|---|---|
| `/` | control page |
| `/cmd?t=-100..100&s=-100..100&e=0/1&m=1..5` | app heartbeat + drive; returns status JSON. The future mobile app should call this every ~100 ms |
| `/status` | status JSON |
| `/config?hmin=&hmax=&smin=&vmin=&minpx=&ir=&vflip=&hmirror=&save=1` | tracker settings (`save=1` persists to flash) |
| `:81/stream` | MJPEG video |
| `/capture.jpg` | single frame |
| `/mask.bmp` | what the tracker sees (white = matches band colour) |

## First test checklist (no STM32 needed)

1. **Camera:** the video shows on the page and the serial log shows `fps` of about 15–25.
2. **IR-cut:** if colours look pink or washed out, toggle *IR-cut* and press Save. Nobody has verified which level is "day" on this board yet.
3. **Orientation:** set *V-flip*/*Mirror* so that when the band is on the **car's right**, `x` is **positive**.
4. **Colour tuning:** hold the band up, press *Show mask*, and adjust hue, sat and val until only the band is white. Then press Save.
   - Defaults suit a bright green band (H 35–85).
   - Pick a band colour that doesn't appear in the room.
   - Neon green, pink or orange work best.
5. **Link:** with nothing connected, the log shows `stm --`, which is expected. To loop-test, briefly jumper header P1's TX↔RX. `rx_bad` should stay 0 and `ok` stays 0, because those are ESP→STM frames (`AA 55`), not telemetry (`AA 56`). The test just proves the UART pins work without crashing.

## Wiring to the STM32 Blue Pill

| T-SIMCam | Blue Pill | Note |
|---|---|---|
| P1 TX (GPIO43) | USART RX (e.g. PA10 = USART1_RX) | 3.3 V ↔ 3.3 V, no level shifter |
| P1 RX (GPIO44) | USART TX (e.g. PA9 = USART1_TX) | |
| GND | GND | **required** |
| 5 V / USB-C | 5 V rail from buck converter | see power note |

**Power:** WiFi and the camera together cause current spikes, so feed the T-SIMCam from a 5 V rail that can supply ≥1 A, with ~470 µF nearby. Don't power it from the Blue Pill's 3.3 V pin.

At reset, the ESP32 ROM prints a short boot banner on TX. The STM32 parser must resync on `AA 55` and check the CRC, which drops the banner.

## UART protocol

See [`../docs/protocol.md`](../docs/protocol.md).

## Files

| File | |
|---|---|
| `src/config.h` | WiFi names, pins, timing |
| `src/vision.cpp` | camera (OV2640 or GC2145), JPEG decode / software encode, HSV tracker |
| `src/link.cpp` | STM32 UART protocol |
| `src/web.cpp`, `src/page.h` | HTTP server, control page |
| `src/main.cpp` | setup, WiFi, settings |
