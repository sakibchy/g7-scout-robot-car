# T-SIMCam with the GC2145 camera

Measured 2026-12-13 with a one-off test program on the board.


## Background

- The original OV2640 camera broke.
- The replacement came from a RoboticsBD ESP32-CAM (RBD-1407), sold as "with OV2640". It turned out to be a **GC2145**.
- The old OV2640 firmware is kept as git tag `ov2640-firmware` (branch `ov2640`).
- The current firmware detects which camera is fitted.


## Summary

- The camera is fast: **34.5 frames per second** at 320x240.
- It has **no hardware JPEG**, so the video stream is compressed in software. That is the slow part.
- Tracking reads the raw pixels directly, so it runs at the full 34.5 fps.
- Video reaches about **20 to 27 fps** using Espressif's fast JPEG encoder on both CPU cores.
- Brightness, contrast, white balance and similar controls **do nothing** in this camera driver.
  They would need raw register writes.


## Board (measured)

| Item | Value |
|---|---|
| Chip | ESP32-S3 revision v0.2, 2 cores at 240 MHz, WiFi and Bluetooth LE |
| Crystal | 40 MHz |
| MAC | e4:b0:63:8a:ee:5c |
| Flash | 16 MB Winbond, quad SPI, 80 MHz |
| PSRAM | 8 MB (8189 KB free at boot) |
| Internal RAM | 347 KB free, largest block 303 KB |
| Software | ESP-IDF 4.4.4, arduino-esp32 2.0.9 (PlatformIO platform espressif32@6.3.0) |
| USB | built-in USB serial/JTAG, `303a:1001`, appears as `/dev/ttyACM0` |

**USB note:** a bad USB-C cable gives `error -71` or "unable to enumerate" in `journalctl -k`.
It looks like a dead board but isn't. The USB-C to USB-C cable works.


## Camera

| Item | Value |
|---|---|
| Sensor | GalaxyCore GC2145 (ID 0x2145, address 0x3C) |
| Largest size | 1600x1200 |
| Hardware JPEG | **no** (asking for JPEG fails with error 0x106, "not supported") |
| Formats that work | RGB565, YUV422, grayscale |
| Controls that work | mirror, flip, frame size, pixel format, colour bar |
| Controls that do nothing | brightness, contrast, saturation, white balance, exposure, gain, effects |
| Pins | same as the OV2640 (see `tsimcam/src/config.h`) |

**Tuning the picture** needs raw register access with `set_reg` and `get_reg`.
Registers are 8-bit; select the register page by writing register 0xFE first.


## Speed

### Capture rate

Settings: camera clock 20 MHz, frame buffers in PSRAM, always grab the latest frame.

| Format | Size | Frames per second | Frame size | Old JPEG encoder time |
|---|---|---|---|---|
| RGB565 | 160x120 | 44.5 | 38 KB | 17 ms |
| RGB565 | 320x240 | **34.5** | 150 KB | 66 ms |
| RGB565 | 320x240, 10 MHz clock | 17.3 | 150 KB | 66 ms |
| RGB565 | 480x320 | 21.5 | 300 KB | 132 ms |
| RGB565 | 640x480 | 12.4 | 600 KB | 268 ms |
| YUV422 | 320x240 | 34.5 | 150 KB | 84 ms |
| Grayscale | 320x240 | 34.5 | 75 KB | 23 ms |

"Old JPEG encoder" is the camera library's `fmt2jpg`, at quality 12.

### JPEG encoders compared

Live GC2145 frames at 320x240. The firmware now uses Espressif's fast encoder `esp_new_jpeg`
(see [the vendor README](../tsimcam/vendor/esp_new_jpeg/README.md)).

| Encoder | Time per frame |
|---|---|
| `fmt2jpg`, quality 50 | 67.5 ms |
| `esp_new_jpeg` RGB565, quality 50 | 30.6 ms |
| `esp_new_jpeg` RGB565, quality 70 | 31.5 ms |
| `esp_new_jpeg` RGB565, quality 50, with its task option | 19.8 ms |
| `esp_new_jpeg` YUV422, quality 50 | 18.1 ms |


## What the firmware does with this

- Captures **RGB565 at 320x240 with a 20 MHz camera clock**.
- The tracker reads pixels straight from the frame, so tracking runs at the capture rate (34.5 fps).
- Video uses two encoder tasks, one per CPU core, sharing the camera's frame buffers (5 buffers).
- Result: video at **about 20 to 27 fps** (it was 7.9 fps with one old encoder, 9.7 with two).
- Under load each encode takes about 50 to 60 ms, because each encoder shares its core with WiFi or tracking.
  Tracking stays at 34.5 fps.
- 640x480 is not worth it: capture itself drops to 12.4 fps, which would slow tracking too.
- Technical notes: RGB565 frames from the driver are big-endian (high byte first) and 16-byte aligned.
- The video server on port 81 serves up to 3 viewers at once, and drops viewers that stop reading.

## Flip bug (found 2026-12-17)

The camera library's `set_vflip()` for the GC2145 does nothing: it calls `set_reg_bits(.., 0x17, offset 0, mask 0x02, 1)`,
which always writes 0. Mirror works. Our firmware now writes page-0 register **0x17** directly (bit0 mirror, bit1 upside down)
in `visionApplySensor()` (`tsimcam/src/vision.cpp`).

The camera is mounted upside down, so the saved setting is **Flip + Mirror** (a 180° turn, left and right stay correct for
follow-me). Checked with a photo: upright, text reads the right way, colours normal.
