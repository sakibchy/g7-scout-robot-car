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

Board facts (pins, onboard parts, quirks): [`../hardware/tsimcam-board.md`](../hardware/tsimcam-board.md).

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
- **USB cables:** many only charge. A data-less cable shows `error -71` / "device not accepting address"
  in `journalctl -k` and no serial port, while the board still runs (WiFi and video work). The USB-C to USB-C cable works.

### Wireless (OTA) updates

Once a firmware with OTA is on the board (from 2026-12-14 on), no cable is needed:

```bash
pio run -e ota -t upload                                # finds the board as g7-scout.local
pio run -e ota -t upload --upload-port 192.168.4.1      # laptop joined to the car's own AP
pio run -e ota -t upload --upload-port 192.168.0.200    # board's IP on the home WiFi
```

The laptop must be on the same network as the board, and its firewall must let the board connect back
to TCP port **38866** (fixed in `platformio.ini`). With ufw, once:
`sudo ufw allow from 192.168.0.0/24 to any port 38866 proto tcp` (and the same for `192.168.4.0/24`).
Without it espota fails with "No response from device" right after "Authenticating...OK". Password: `OTA_PASS` in `src/config.h` (defaults to the AP password),
matching `upload_flags` in `platformio.ini`. During an update the camera pauses and the car stops following.

## Use it

1. Join WiFi **`G7-Scout`** (password `cse331g7`).
2. Open **http://192.168.4.1/**.
3. You get the live video, mode buttons, a drive pad (or W/A/S/D, space = E-STOP), and colour tuning sliders.

To also join a home network, set `STA_SSID`/`STA_PASS` in `src/config.h`. It must be a 2.4 GHz network. The page is then at `http://g7-scout.local/` or the IP printed on serial.

| Endpoint | What |
|---|---|
| `/` | control page |
| `/cmd?t=-100..100&s=-100..100&e=0/1&m=1..5` | app heartbeat + drive; returns status JSON. The future mobile app should call this every ~100 ms |
| `/status` | status JSON |
| `/config?hmin=&hmax=&smin=&vmin=&minpx=&ir=&vflip=&hmirror=&save=1` | tracker settings (`save=1` persists to flash) |
| `:81/stream` | MJPEG video |
| `/capture.jpg` | single frame |
| `/mask.bmp` | what the tracker sees (white = matches band colour) |

### Page themes

The control page has four looks, switched live from the menu in its header (or the **T** key) and remembered per phone/laptop:
**Graphite** (default, dark cards), **Cockpit** (full-screen video, floating mode rail, joystick, round STOP),
**Swiss** (light, big numbers) and **Console** (monospace, plus a sonar sweep and line-sensor panel fed by STM32 telemetry).
Drive control is a 3x3 pad or a joystick (**Pad / Stick** in the Drive card). All themes use fonts already on the device,
because the car's WiFi has no internet.

### Remote agent driving (let Claude drive)

A program on the laptop can drive in short timed pulses: `tools/agent_drive.py`
(`status`, `snap`, `go T S MS`, `mode N`, `stop`), which calls `/agent?t=&s=&ms=`.
Safety is enforced on the board, not in the script:
- each pulse is capped at 40 % (`AGENT_MAX_PCT`) and 1 s (`AGENT_MAX_MS`), then the car stops by itself;
- refused while the page's E-STOP is on, or while a human is pressing the pad/stick;
- a human pressing the pad/stick, or E-STOP, cancels a running pulse immediately;
- the page shows a "Claude driving" alert while a pulse is active.

Priority sent to the STM32: E-STOP > human > agent pulse > stop. Keep someone at the page with E-STOP while an agent drives.

### Sound meter and guard mode

The onboard microphone (I2S, left slot) is measured every 50 ms. It only counts while the car is **parked**:
no drive command from the page/agent, and the STM32 reports Idle (or no STM32 is connected). The motors drown
everything out, so while they run the meter shows "paused". After they stop, it waits 2 s, then relearns the
room's background level.

**Guard:** arm it on the Sound card. While parked, a sound more than *Trigger* dB (default 20) above the
background, and louder than −60 dBFS, takes a photo and logs an event (5 s cooldown; the last 6 are kept in
PSRAM, lost on restart). The page shows an alert, buzzes the phone and lists the photos. While guard is armed,
the ESP sets flag bit3 so the STM32 keeps the servo still (no radar sweep noise).

Endpoints: `/mic` (last 3 s of levels), `/guard?arm=0|1&th=dB&clear=1`, `/guard.jpg?id=N`; the level is also in `/status` as `snd`.

## First test checklist (no STM32 needed)

1. **Camera:** the video shows on the page and the serial log shows `fps` of about 15–25.
2. **IR-cut:** if colours look pink or washed out, toggle *IR-cut* and press Save. Nobody has verified which level is "day" on this board yet.
3. **Orientation:** set *V-flip*/*Mirror* so that when the band is on the **car's right**, `x` is **positive**.
4. **Colour tuning:** hold the band up, press *Show mask*, and adjust hue, sat and val until only the band is white. Then press Save.
   - Defaults suit a bright green band (H 35–85).
   - Pick a band colour that doesn't appear in the room.
   - Neon green, pink or orange work best.
5. **Link:** with nothing connected, the log shows `stm --`, which is expected. To loop-test, briefly jumper header P1's TX↔RX. `rx_bad` should stay 0 and `ok` stays 0, because those are ESP→STM frames (`AA 55`, 13 bytes), not telemetry (`AA 56`). The test just proves the UART pins work without crashing.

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
| `src/sound.cpp` | microphone: sound meter, guard mode |
| `tools/agent_drive.py`, `tools/collect.py`, `tools/probe.sh` | remote driving, ML training photos, board probe |
| `src/web.cpp`, `src/page.h` | HTTP server, control page |
| `src/main.cpp` | setup, WiFi, settings |
| `vendor/esp_new_jpeg/` | Espressif SIMD JPEG encoder (prebuilt), used for GC2145 video |

## Known limitations and possible improvements

State as of 2026-12-13, with the GC2145 fitted. Measurements: [`../hardware/tsimcam-gc2145.md`](../hardware/tsimcam-gc2145.md).

**What matters for the car:** the STM32 gets a target frame at 20 Hz (`LINK_PERIOD_MS`), and tracking
already runs at 34.5 fps, faster than that. Video frame rate only affects what people see on the
phone (manual driving, tuning, demos), not follow-me.

### Limitations

| Limitation | Effect | Notes |
|---|---|---|
| Video stream: **up to 3 viewers** (port 81) | a 4th gets HTTP 503 and its page keeps retrying | own accept loop, one task per viewer; a viewer that stops reading is dropped after 3 s. Each viewer gets ~15 fps with 3 watching, ~25 fps alone |
| GC2145 picture controls are stubs | brightness, contrast, saturation, white balance, exposure can't be changed through the driver | only mirror/flip/frame size work; see the hardware notes |
| No HD with the GC2145 | 320x240 only | the sensor captures only 12.4 fps at 640x480, which would also slow tracking |
| Video encoding is CPU-heavy | both cores busy and more battery drawn **while someone watches** | encoding stops 2 s after the last viewer leaves, so follow-me with no viewer is unaffected |
| Internal RAM | ~105 KB free (was ~175 KB) | the two JPEG encoder handles stay allocated; enough for WiFi |
| `esp_new_jpeg` is officially for ESP-IDF 5.x | we run it on IDF 4.4.4 | tested and working; if a platform upgrade breaks it, the code path to restore is `fmt2jpg_cb` (git history, commit 3815840) |

### Possible improvements, most useful for the project first

1. **Picture tuning via raw GC2145 registers** (saturation, brightness, contrast, maybe exposure target).
   *Helps the project:* more saturated colour makes the band easier to separate from the background,
   so follow-me is more reliable in dim or mixed light. *Work:* find the registers by testing on the
   board (driver has no support), then add sliders to the tuning card. Roughly 1–2 hours.
2. **~30 fps video by capturing YUV422** instead of RGB565 (encoder 18 ms vs 31 ms per frame).
   *Helps:* smoother video only; the car doesn't need it. *Work:* tracker must convert YUV to RGB/HSV.
   About 1 hour, low priority.
3. **Swap in an OV2640** (RoboticsBD RBD-1976, ~480 BDT). Detected automatically; no code change.
   Gives hardware JPEG (frees the CPU), HD video and the camera the firmware was first tuned on.
4. **Control over the internet (later).** Simplest and private: Tailscale on an always-on laptop at home
   as a subnet router for the car's network; no firmware change. Alternatives: Cloudflare Tunnel with a login,
   or a 4G modem (e.g. SIM7600) in the T-SIMCam's Mini PCIe slot. Never port-forward the car on the home router.
