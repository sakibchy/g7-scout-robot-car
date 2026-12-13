# Extras for later (only if time allows)

The core car comes first: motors, T-SIMCam link, sensors, modes, follow-me. These are parked ideas, roughly in
order of interest. Discussed 2026-12-14.

## 1. Sign cards with on-board machine learning (favourite)

Print cards (left, right, STOP, U-turn). The T-SIMCam recognises them and the STM32 obeys,
e.g. line-follow until a sign, then act on it.

**Groundwork already done (2026-12-14):**
- `tsimcam/tools/collect.py LABEL` saves training photos from the car's camera into `dataset/LABEL/`
  (320x240 JPEG, always fresh frames; `--manual` for one per Enter, `--summary` to count). `dataset/` is gitignored.
- UART protocol bytes 9–11 are reserved for a detection (class, x, size); the STM32 parser should read them from
  the start. The firmware already sends them (always 0) and shows them in `/status` as `det`.
- Internal RAM headroom: idle video encoders now close after 10 s with no viewer (~77 KB back), and the mic's
  DMA buffers were halved (~4 KB back). With nobody watching, about 170 KB internal RAM is free.

**Training (Edge Impulse, free account, about one day in total):**

1. **Collect** with the car's own camera, mounted at its real height (phone photos look different):
   60–100 photos per card + ~50 "nothing" photos. Vary distance (0.3–2 m), angle, position in frame,
   lighting, background, partly hidden cards. Use `tsimcam/tools/collect.py stop` (etc.) while moving the card around.
2. **Label:** upload to Edge Impulse, draw a box around each card (label assist helps). 80 % train / 20 % test.
3. **Train:** images 96x96, model **FOMO** (tiny object detector: which sign + centre point). Trains on their servers in minutes.
4. **Test and improve:** aim for F1 above ~0.9 on the test set; look at the mistakes, add photos of those
   cases, retrain (2–3 rounds). Then a live test on the car.
5. **Deploy:** export as an Arduino library, add to the T-SIMCam firmware (shrink tracker frames to 96x96,
   run a few times per second), fill `g.det`. It already goes to the STM32 in the reserved protocol bytes.
   The STM32 decides what to do. Flash over WiFi.

Alternative without the cloud: TensorFlow/Keras on the laptop → TFLite int8 → TFLite Micro on the ESP32-S3. More work.

**Where to train (checked 2026-12-14):**

| Option | Hardware | Use it for |
|---|---|---|
| Edge Impulse | their cloud | easiest path for the sign cards: the laptop only collects and uploads photos |
| Sakib's laptop | Ryzen 7 7735HS (8 cores), 16 GB RAM, **RTX 4050 Laptop GPU, 6 GB**, NVIDIA driver 620 working | own TensorFlow/PyTorch training; FOMO-size models (96x96, a few hundred images) train in minutes |
| Kaggle notebooks | free GPU hours (weekly quota) | bigger or longer runs (e.g. fine-tuning a person detector), or when the laptop is busy |

Laptop notes: system Python is 3.14, which ML libraries may not support yet, so make a separate environment with
Python 3.11/3.12 (e.g. `uv venv --python 3.12`) and install `tensorflow[and-cuda]` or PyTorch with CUDA there.
Close the browser while training (RAM is tight), and mind the disk (68 GB free; an ML environment takes 5–10 GB).
On Kaggle, upload the photos as a private dataset and download the finished `.tflite` model.

### Use the same model for follow-me

Add **"band"** as a fifth class (same photos, same training): one model does signs + band. A trained model
recognises the band by shape and look, not only colour, so it copes better with dim light and green backgrounds.
The HSV colour tracker stays as the fast fallback. Harder follow-up: person detection, with the band picking
*which* person (more data; the best ready-made person models need ESP-IDF 5).

Non-ML, worth doing anyway: **smooth the target position** over a few frames so the car doesn't twitch when one
frame misses.

### Camera help for obstacle avoidance

Ultrasonics miss soft things (cushions, curtains), thin things (chair legs) and walls at an angle. The camera can
add an early warning by finding **clear floor**, rather than trying to detect every kind of object:
- **No-ML version first:** the floor is mostly one colour. If the bottom-centre of the image stops looking like
  floor, something is in the way. The camera sits at a fixed height, so lower in the image = closer (rough distance).
- **ML version later, only if needed:** a classifier trained on "clear / blocked left / blocked right" photos
  taken while driving. More robust on patterned floors, more data work.

The STM32's ultrasonic + IR safety stop always has the final word; the camera only adds "obstacle left/right" hints.

**Order:** core car → target smoothing → one model (STOP, left, right, U-turn, band) → floor detection (colour).

## 2. LLM Navigator mode

A laptop script loops: photo (`/capture.jpg`) + sensors (`/status`) → Claude with a goal ("find the red
ball", "explore and describe the room") → a tool call like `drive(action, ms)` → an `/agent` pulse
(already capped at 40 % speed and 1 s). The STM32 safety stop and the page E-STOP override everything.
About 2 s per step, roughly 1 US cent per step on Claude Opus 5.5 (Haiku 5.5 is far cheaper but less capable).
Build after the STM32 safety stop and radar work. About half a day.

## 3. Other on-board ML

- **Person detection** for follow-me (best combined with the band, so it follows the right person).
  Espressif's newest ESP-DL models need ESP-IDF 5 (our firmware is Arduino on IDF 4.4: about a day to migrate).
- **Offline voice commands** with ESP-SR ("stop", "follow me"), in Idle where it's quiet.
- **Sound classification** for guard mode (knock / voice / clap / crash), trained on short recordings.

## 4. Second camera

ESP32-CAM with a new OV2640 (hardware JPEG suits its slower chip; the GC2145 stays on the T-SIMCam).
Talks to the T-SIMCam over ESP-NOW (no free pins anywhere). Best use: rear camera + rear guard.
Needs an OV2640 (RBD-1976) and an ESP32-CAM-MB programmer.

## 5. Small ones

- Clap commands (two claps = stop) using the existing sound meter.
- Two-mic sound direction (a second INMP441 on the onboard mic's I2S lines, right slot): marks where a sound
  came from on the video. Needs soldering onto the T-SIMCam. Skipped for now.
