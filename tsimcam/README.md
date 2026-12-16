# T-SIMCam firmware

The firmware for the car's camera and WiFi board: a LilyGO T-SIMCam V1.3 (ESP32-S3).


## What it does

- Streams video and serves the phone control page over WiFi.
- Tracks the coloured target (now a red key fob): finds the pixels of that colour, then its centre, size and outline.
- Sends the band's position and the phone's commands to the STM32 over UART, 20 times a second.

**It never drives the motors.** The STM32 decides everything, including the safety stops.

Board facts (pins, onboard parts, quirks): [tsimcam-board.md](../hardware/tsimcam-board.md).


## Cameras

The firmware works with either camera and detects which one is fitted at startup.

| Camera | Tracking | Video | HD (640x480) |
|---|---|---|---|
| OV2640 (hardware JPEG) | about 16 fps | about 16.6 fps | yes |
| GC2145 (fitted since 2026-12-13) | 34.5 fps | about 20 to 27 fps, compressed in software | no |

The old OV2640-only firmware is kept as git tag `ov2640-firmware`.
GC2145 measurements: [tsimcam-gc2145.md](../hardware/tsimcam-gc2145.md).


## Build and flash over USB

```bash
cd tsimcam
pio run                                                            build
pio run -t upload --upload-port /dev/serial/by-id/usb-Espressif*   flash
picocom -b 115200 /dev/serial/by-id/usb-Espressif*                 logs (Ctrl-A Ctrl-X to quit)
```

- **If the upload can't connect** (for example the board shows up as `303a:8000` or has no serial port):
  hold **BOOT**, tap **RESET**, release BOOT, and upload again.
- **After uploading, press RESET.** The automatic reset over USB doesn't reliably start the new firmware.
- **Use the `/dev/serial/by-id/...` path.** The port can change from `ttyACM0` to `ttyACM1` after a reset.
- **A good start** ends the log with `[boot] ready`, then prints a `[stat] ...` line every 2 seconds.
- **USB cables:** many only charge. A charge-only cable shows `error -71` or "device not accepting address"
  in `journalctl -k`, and no serial port, while the board still runs. The USB-C to USB-C cable works.


## Flash over WiFi (OTA)

No cable needed (any firmware from 2026-12-14 on supports it).

```bash
pio run -e ota -t upload                                  finds the board as g7-scout.local
pio run -e ota -t upload --upload-port 192.168.4.1        laptop joined to the car's own WiFi
pio run -e ota -t upload --upload-port 192.168.0.200      the board's address on the home WiFi
```

Requirements:
- The laptop must be on the same network as the board.
- The laptop's firewall must let the board connect back on TCP port **38866** (set in `platformio.ini`).
  With ufw, run once:
  `sudo ufw allow from 192.168.0.0/24 to any port 38866 proto tcp`, and the same for `192.168.4.0/24`.
  Without this, the upload fails with "No response from device" right after "Authenticating...OK".
- The password is `OTA_PASS` in `src/config.h` (the WiFi password by default). It must match `upload_flags` in `platformio.ini`.

During an update the camera pauses and the car stops following.

**"Listen Failed"** right after a previous upload means the laptop's port 38866 is still closing from the last run.
Wait about a minute and try again.


## Using it

1. Join the WiFi **`G7-Scout`** (password `cse331g7`).
2. Open **http://192.168.4.1/**.
3. You get the live video, mode buttons, a drive pad and colour tuning sliders.
   On a keyboard: W, A, S, D to drive (the pad buttons light up), 1 to 5 for modes, and space for E-STOP.
4. **Warnings** (Manual, Avoid, Follow): amber banner from 50 cm, flashing red under 20 cm, "BRAKE" when about to hit
   within 1 s; parking-sensor beeps, a two-tone alarm, and spoken warnings. Switches under the Speed slider: *Sounds*
   (everything), *Voice warnings*, and *Brake assist* (stop forward driving under 20 cm in Manual; off by default).
   Tap the page once so the browser allows sound.

**Joining another network too** (optional): the car's own WiFi `G7-Scout` always works by itself.
It can also join up to two known 2.4 GHz networks, set in `src/secrets.h` (git ignores it):

```c
#define STA_SSID  "home wifi name"       // first network, e.g. home
#define STA_PASS  "..."
#define STA2_SSID "phone hotspot name"   // second network, e.g. a phone hotspot for the demo
#define STA2_PASS "..."
```

- At startup it scans once and joins whichever known network is present (the strongest, if both are).
- If none is found, it runs `G7-Scout` only and **stops trying**, so phones on `G7-Scout` aren't disturbed by background scanning.
- On a joined network the page is at the board's address there (printed in the log, shown in `/status` as `wifi.sta`),
  or at `http://g7-scout.local/` where the phone supports that.

**Phone hotspot tips:** set the hotspot to **2.4 GHz** (on iPhone: turn on "Maximize Compatibility"), then restart the car
so it scans again. To find the car's address, look in the hotspot's list of connected devices.

### Web addresses

| Address | What it is |
|---|---|
| `/` | the control page |
| `/cmd?t=&s=&c=&e=1&r=1&m=` | drive command and "still connected" signal, about every 100 ms. t and s go from -100 to 100; c is the page's own id; e=1 presses E-STOP, r=1 releases it; m is a mode from 1 to 5. Returns the status, with `app.drv`: 0 nobody drives, 1 this page drives, 2 another page drives |
| `/status` | status as JSON |
| `/config?hmin=&hmax=&smin=&vmin=&minpx=&ir=&vflip=&hmirror=&fsz=&save=1` | tracker settings. `fsz` = band size at the follow distance (the page's *Set follow distance* button sets it). `save=1` stores them permanently |
| `:81/stream` | the video stream |
| `/capture.jpg` | a single photo |
| `/mask.bmp` | what the tracker sees: white where the band's colour matches |
| TCP `:2323` | **STM32 flash bridge**: send `B` (or `R`), get `K`, then raw bytes to and from the STM32's ROM loader at 8E1. Used by `stm32/tools/stm32_flash.py`. Link frames pause meanwhile. The UART receive buffer is 4 KB so a loader burst can't overflow it while WiFi is slow |

### Page themes

The control page has four looks. Switch them from the menu at the top (or press **T**). Each phone or laptop remembers its choice.

| Theme | Look |
|---|---|
| Graphite (default) | dark cards |
| Cockpit | full-screen video, floating mode buttons, joystick, round STOP button |
| Swiss | light, with big numbers |
| Console | monospace text, plus a sonar sweep and line sensor panel from the STM32's data |

Driving uses a 3x3 pad or a joystick (switch with **Pad / Stick** in the Drive card).
All themes use fonts already on the board, because the car's WiFi has no internet.


## Several phones at once

- **One driver at a time.** The first page to move the stick gets the drive slot. Other pages can watch;
  their stick input is ignored and they see "another phone is driving".
- **Taking over:** once the driver has let go of the stick, or closed its page, for 1 second (`DRIVER_FREE_MS`),
  another page can take over by moving its stick.
- **E-STOP is latched.** Any page can press it, and it stays on for every page until someone presses Release.
  A page's normal heartbeat never clears it.
- If the driving page disappears mid-drive, "app alive" drops within 0.5 s and the STM32 stops the car.

Tested 2026-12-15 with two simulated pages.

## Letting a program drive (for example Claude)

A laptop program can drive in short, timed pulses: `tools/agent_drive.py`.
Its commands are `status`, `snap`, `go T S MS`, `mode N` and `stop`. It calls `/agent?t=&s=&ms=`.

Safety is enforced on the board, not in the script:
- Each pulse is limited to 40% speed (`AGENT_MAX_PCT`) and 1 second (`AGENT_MAX_MS`). Then the car stops by itself.
- Pulses are refused while the page's E-STOP is on, or while a person is using the pad or joystick.
- A person using the pad or joystick, or pressing E-STOP, cancels a running pulse straight away.
- The page shows a "Claude driving" alert while a pulse is running.

**Priority of what goes to the STM32:** E-STOP first, then a person, then a program pulse, otherwise stop.
Keep someone at the page, ready with E-STOP, while a program drives.


## Sound meter and guard mode

The onboard microphone is measured every 50 ms. It only counts while the car is **parked**:
no drive command from the page or a program, and the STM32 reports Idle (or no STM32 is connected).
The motors drown everything out, so while they run the meter shows "paused".
After they stop, it waits 2 seconds, then learns the room's background level again.

**Guard mode** (arm it on the Sound card): while parked, a sound louder than the background by more than the
*Trigger* level (20 dB by default), and louder than -60 dBFS, takes a photo and logs an event.
- At most one event every 5 seconds. The last 6 are kept until restart.
- The page shows an alert, vibrates the phone, and lists the photos.
- While guard is on, the T-SIMCam tells the STM32 to keep the servo still, so the radar sweep doesn't make noise.

Web addresses: `/mic` (the last 3 seconds of levels), `/guard?arm=0|1&th=dB&clear=1`, `/guard.jpg?id=N`.
The level is also in `/status` as `snd`.


## First test, without the STM32

1. **Camera:** the video shows on the page, and the log shows about 15 to 25 fps.
2. **IR-cut filter:** if colours look pink or washed out, toggle *IR-cut* and press Save.
   Nobody has checked yet which setting is "day" on this board.
3. **Orientation:** set *V-flip* and *Mirror* so that when the band is on the **car's right**, `x` is **positive**.
   Our camera is mounted upside down, so both are on (saved 2026-12-17). The camera library's V-flip does nothing on the
   GC2145; `visionApplySensor()` writes the sensor's register 0x17 itself.
4. **Colour tuning:** hold the object up, press *Show mask*, and adjust hue, saturation and value until only it is white. Then press Save.
   - **Now set for a red key fob** (saved 2026-12-17): hue 172 to 18, saturation 150+, brightness 90+, min size 40.
     Measured from a camera photo: the fob reads red-orange (hue 1 to 15) on this camera; the fingers holding it have a
     similar hue but are darker and less saturated, so saturation and brightness keep them out.
   - The firmware defaults are for a green band (hue 35 to 85). Our yellowish floor reads hue 29 to 37, so avoid yellow.
   - Pick a colour that doesn't appear in the room. Bright, matte, palm-sized or bigger.
   - **Set follow distance** (next to Save): hold the object where the car should stop and press it.
5. **Link:** with nothing connected, the log shows `stm --`. That is expected.


## Wiring to the STM32

Tested 2026-12-15. Full details: [wiring-tested.md](../hardware/wiring-tested.md), section 2.

| T-SIMCam (6-pin header) | Blue Pill | Notes |
|---|---|---|
| IO45 | A10 (USART1 RX) | 3.3 V on both sides, no level shifter needed |
| IO46 | A9 (USART1 TX) | |
| GND | G | **required** |
| USB-C | 5 V from the buck converter | see the power note below |

- The pins are set in `src/config.h` (`LINK_TX_PIN 45`, `LINK_RX_PIN 46`).
  The P1 header (GPIO43/44) was the first plan, but it is a small JST socket that jumpers don't fit.
- **IO45 is a boot strapping pin.** Connect it only to the STM32's receive pin (A10).
- The header is soldered (2026-12-16). If nothing at all arrives, A9/A10 are swapped or a wire is off; if there are
  thousands of errors, GND is missing.

**Power:** WiFi and the camera together draw current in spikes. Feed the T-SIMCam from a 5 V rail that can give at least 1 A,
with a large capacitor (about 470 µF or more) nearby. Never power it from the Blue Pill's 3.3 V pin.

**At startup** the ESP32 may print a short message on its serial pins. The STM32 ignores it,
because it waits for the `AA 55` sync bytes and checks the CRC.

Protocol: [docs/protocol.md](../docs/protocol.md).


## Files

| File | What it does |
|---|---|
| `src/config.h` | WiFi names, pins, timing |
| `src/main.cpp` | startup, WiFi, settings |
| `src/vision.cpp` | camera (OV2640 or GC2145), JPEG handling, colour tracker |
| `src/link.cpp` | the UART link to the STM32, and the STM32 flash bridge (TCP 2323) |
| `src/web.cpp`, `src/page.h` | web server and the control page |
| `src/sound.cpp` | microphone: sound meter and guard mode |
| `tools/test_warnings.js` | tests the page's obstacle warnings (banner, beeps, voice) with a fake page: `node tools/test_warnings.js` |
| `tools/drive.py` | test drive from the laptop: forward, back, spins, E-STOP |
| `tools/agent_drive.py` | driving from a program |
| `tools/collect.py` | taking training photos for machine learning |
| `tools/probe.sh` | board probe |
| `vendor/esp_new_jpeg/` | Espressif's fast JPEG encoder (prebuilt), used for GC2145 video |


## Limits and possible improvements

As of 2026-12-13, with the GC2145 fitted. Measurements: [tsimcam-gc2145.md](../hardware/tsimcam-gc2145.md).

**What matters for the car:** the STM32 gets the band's position 20 times a second (`LINK_PERIOD_MS`),
and tracking already runs faster than that (34.5 fps). Video frame rate only affects what people see on the phone,
not follow-me.

### Limits

| Limit | Effect | Notes |
|---|---|---|
| Up to 3 video viewers | a fourth gets an error, and its page keeps retrying | each viewer gets about 15 fps with 3 watching, about 25 fps alone. A viewer that stops reading is dropped after 3 seconds |
| GC2145 picture controls do nothing | brightness, contrast, saturation, white balance and exposure can't be changed through the driver | only mirror, flip (our register fix) and frame size work. The picture has a yellow-green cast indoors |
| No HD with the GC2145 | 320x240 only | at 640x480 the camera only captures 12.4 fps, which would also slow tracking |
| Video uses a lot of CPU | both cores busy, and more battery used, **while someone watches** | it stops 2 seconds after the last viewer leaves, so follow-me without a viewer is unaffected |
| Internal RAM | about 105 KB free (was about 175 KB) | the two JPEG encoders stay loaded while video runs. Enough for WiFi |
| `esp_new_jpeg` is officially for ESP-IDF 5 | we run it on IDF 4.4.4 | tested and working. If an upgrade breaks it, the old code path is `fmt2jpg_cb` (commit 3815840) |

### Possible improvements, most useful first

1. **Tune the picture through raw GC2145 registers** (saturation, brightness, contrast, maybe exposure).
   - Helps: stronger colour makes the band easier to pick out, so follow-me works better in dim or mixed light.
   - Work: find the registers by testing on the board (the driver has no support), then add sliders. About 1 to 2 hours.
2. **About 30 fps video by capturing YUV422** instead of RGB565 (the encoder takes 18 ms instead of 31 ms).
   - Helps: smoother video only. The car doesn't need it.
   - Work: the tracker would have to convert the colours. About 1 hour, low priority.
3. **Fit an OV2640 camera** (RoboticsBD RBD-1976, about 480 BDT). It is detected automatically, with no code change.
   It gives hardware JPEG (freeing the CPU), HD video, and the camera the firmware was first tuned on.
4. **Control over the internet (later, not needed for the demo).** The demo is shown in person, using the car's own WiFi.
   - Simplest and private: Tailscale on an always-on laptop at home, routing to the car's network. No firmware change.
   - Alternatives: Cloudflare Tunnel with a login, or a 4G modem (for example a SIM7600) in the Mini PCIe slot.
   - Never open a port to the car on the home router.
