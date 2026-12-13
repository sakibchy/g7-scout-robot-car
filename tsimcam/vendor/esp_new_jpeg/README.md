# esp_new_jpeg 1.0.2 (vendored, prebuilt)

Espressif's SIMD-optimised JPEG encoder/decoder, used to compress GC2145 frames
for the video stream (the GC2145 has no hardware JPEG).

- Source: https://github.com/espressif/esp-adf-libs/tree/master/esp_new_jpeg
  (component registry: `espressif/esp_new_jpeg`, version 1.0.2)
- Files: `include/*.h` and `lib/esp32s3/libesp_new_jpeg.a` only, unchanged. Licence: `LICENSE` (Espressif MIT).
- Linked from `../../platformio.ini` (`-I`, `-L`, `-l`).

Officially documented for ESP-IDF 5.x. We build on ESP-IDF 4.4.4 (espressif32@6.3.0);
it links and works there (tested 2026-12-13 on the T-SIMCam: 320x240 RGB565 frames,
output decodes correctly). Measured on live frames:

| Encoder | ms per 320x240 frame |
|---|---|
| esp32-camera `fmt2jpg` (old) | 67.5 |
| esp_new_jpeg, RGB565_BE, 1 task | 30.6 |
| esp_new_jpeg, RGB565_BE, `task_enable` (2 tasks) | 19.8 |
| esp_new_jpeg, YUV422 (YCbYCr), 1 task | 18.1 |

Input buffers must be 16-byte aligned; esp32-camera frame buffers are.
