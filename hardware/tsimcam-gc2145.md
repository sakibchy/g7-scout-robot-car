# T-SIMCam + GC2145: measured hardware info (2026-12-13)

The original OV2640 broke. The replacement camera, taken from a RoboticsBD
ESP32-CAM (RBD-1407, sold as "with OV2640"), turned out to be a **GC2145**.
The firmware for the OV2640 is archived as git tag `ov2640-firmware` (branch `ov2640`).

Measured with a one-off probe sketch on the board itself.

## Board

| Item | Value |
|---|---|
| Chip | ESP32-S3 rev v0.2, 2 cores @ 240 MHz, WiFi + BLE, 40 MHz crystal |
| MAC | e4:b0:63:8a:ee:5c |
| Flash | 16 MB, Winbond (mfr 0xef, dev 0x4018), quad, 80 MHz |
| PSRAM | 8 MB (8189 KB free at boot) |
| Internal RAM | 347 KB free heap, largest block 303 KB |
| SDK | ESP-IDF v4.4.4, arduino-esp32 2.0.9 (platform espressif32@6.3.0) |
| USB | native USB-Serial/JTAG, `303a:1001`, `/dev/ttyACM0` |

USB note: a bad USB-C cable gives `error -71` / "unable to enumerate" in `journalctl -k`.
That looks like a dead board but isn't one. The USB-C to USB-C cable works.

## Camera: GC2145

| Item | Value |
|---|---|
| Sensor | GalaxyCore GC2145, PID 0x2145, SCCB address 0x3C |
| Max resolution | 1600x1200 (UXGA) |
| Hardware JPEG | **no**: `PIXFORMAT_JPEG` fails with 0x106 (ESP_ERR_NOT_SUPPORTED) |
| Formats that work | RGB565, YUV422, grayscale |
| Sensor controls | brightness, contrast, saturation, AWB, AEC, AGC, mirror, flip, effects, WB mode |
| Pins | same as the OV2640 (`tsimcam/src/config.h`); nothing to change |

### Speed (XCLK 20 MHz, frame buffers in PSRAM, grab-latest)

| Format | Size | Capture fps | Frame buffer | Software JPEG (q12) |
|---|---|---|---|---|
| RGB565 | 160x120 | 44.5 | 38 KB | 17 ms |
| RGB565 | 320x240 | **34.5** | 150 KB | **66 ms** |
| RGB565 | 320x240 @ XCLK 10 MHz | 17.3 | 150 KB | 66 ms |
| RGB565 | 480x320 | 21.5 | 300 KB | 132 ms |
| RGB565 | 640x480 | 12.4 | 600 KB | 268 ms |
| YUV422 | 320x240 | 34.5 | 150 KB | 84 ms |
| Grayscale | 320x240 | 34.5 | 75 KB | 23 ms |

What this means for the firmware:
- The camera is fast. The bottleneck is compressing to JPEG on the CPU, for the video stream only.
- Use **RGB565 at 320x240, XCLK 20 MHz**. The tracker reads pixels straight from the frame,
  with no decode step, so tracking can run near the capture rate.
- The stream tops out near 1000/66 ≈ 15 fps at 320x240 if one core does nothing else.
  640x480 streaming would be under 4 fps, so the HD option isn't worth keeping on this sensor.
- RGB565 frames from the driver are big-endian (high byte first).
