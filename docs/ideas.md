# Ideas for later

Only if time allows. **The core car comes first:** motors, the T-SIMCam link, sensors, modes and follow-me.

These ideas were discussed on 2026-12-14. They are listed roughly from most to least interesting.

| # | Idea | Effort |
|---|---|---|
| 1 | Sign cards recognised by machine learning | about a day |
| 2 | LLM navigator mode | about half a day |
| 3 | Other machine learning on the car | a day or more each |
| 4 | A second camera | needs parts |
| 5 | Small extras | an hour or two each |

**Suggested order:** core car, then target smoothing, then one model for signs and the band, then floor detection by colour.


## 1. Sign cards with machine learning (favourite)

Print cards that say left, right, STOP and U-turn. The T-SIMCam recognises them and the STM32 obeys.
For example: follow the line until a sign, then do what it says.

### Already done (2026-12-14)

- **Photo collection tool:** `tsimcam/tools/collect.py LABEL` saves training photos from the car's camera into `dataset/LABEL/`.
  - 320x240 JPEG, always a fresh frame
  - `--manual` takes one photo per Enter press; `--summary` counts the photos
  - `dataset/` is not committed to git
- **Protocol space:** UART bytes 9 to 11 are reserved for a detection (which sign, where, how big).
  The firmware already sends them (always 0 for now) and shows them in `/status` as `det`.
- **Memory freed:** idle video encoders now close after 10 seconds with no viewer (about 77 KB back),
  and the microphone buffers were halved (about 4 KB back). With nobody watching, about 170 KB of internal RAM is free.

### Training with Edge Impulse (free account, about one day)

1. **Collect photos with the car's own camera**, mounted at its real height (phone photos look different).
   - 60 to 100 photos per card, plus about 50 photos of nothing.
   - Vary distance (0.3 to 2 m), angle, position in the frame, lighting and background. Include partly hidden cards.
   - Run `tsimcam/tools/collect.py stop` (and so on) while moving the card around.
2. **Label:** upload to Edge Impulse and draw a box around each card. Split 80% training, 20% testing.
3. **Train:** 96x96 images with the **FOMO** model (a tiny detector: which sign, and its centre). Training takes minutes on their servers.
4. **Test and improve:** aim for an F1 score above about 0.9. Look at the mistakes, add photos of those cases,
   and retrain (2 or 3 rounds). Then test live on the car.
5. **Put it on the car:** export as an Arduino library and add it to the T-SIMCam firmware.
   Run it a few times per second on 96x96 frames, and fill in the detection. It already goes to the STM32 in the reserved bytes.
   The STM32 decides what to do. Flash over WiFi.

**Without the cloud:** train with TensorFlow or Keras on the laptop, convert to TFLite int8, run with TFLite Micro on the ESP32-S3. More work.

### Where to train (checked 2026-12-14)

| Option | Hardware | Best for |
|---|---|---|
| Edge Impulse | their servers | the sign cards: easiest. The laptop only collects and uploads photos |
| Sakib's laptop | Ryzen 7 7735HS, 16 GB RAM, RTX 4050 laptop GPU with 6 GB (driver 620 working) | your own TensorFlow or PyTorch training. Small models train in minutes |
| Kaggle notebooks | free GPU hours (weekly limit) | bigger or longer runs, or when the laptop is busy |

**Laptop notes:**
- The system Python is 3.14, which ML libraries may not support yet. Make a separate environment with Python 3.11 or 3.12
  (for example `uv venv --python 3.12`), then install `tensorflow[and-cuda]` or PyTorch with CUDA there.
- Close the browser while training, because RAM is tight.
- Watch the disk: 68 GB free, and an ML environment takes 5 to 10 GB.

**Kaggle notes:** upload the photos as a private dataset, and download the finished `.tflite` model.

### Use the same model for follow-me

- Add **"band"** as a fifth class, trained with the same photos. One model then finds both signs and the band.
- A trained model knows the band by its shape and look, not only its colour, so it copes better with dim light and green backgrounds.
- The colour tracker stays as the fast backup.
- Harder follow-up: detect people, and use the band to pick which person. Needs more data, and the best ready-made person models need ESP-IDF 5.

**Worth doing even without ML:** smooth the target position over a few frames, so the car doesn't twitch when one frame misses.

### Camera help for obstacle avoidance

Ultrasonic sensors miss soft things (cushions, curtains), thin things (chair legs) and walls at an angle.
The camera can warn earlier by looking for **clear floor**, instead of trying to recognise every kind of object.

- **First, without ML:** the floor is mostly one colour. If the bottom middle of the picture stops looking like floor,
  something is in the way. The camera sits at a fixed height, so lower in the picture means closer.
- **Later, with ML, only if needed:** a classifier trained on "clear", "blocked left" and "blocked right" photos taken while driving.
  Better on patterned floors, but more data work.

The STM32's own sensors always have the final word. The camera only adds hints.


## Live feed and remote driving on sakibchy.pages.dev (parked 2026-12-15)

A hidden page on Sakib's site showing the car's status while it's online, and later password-protected remote driving
through a Cloudflare Durable Object. Plan discussed 2026-12-15; parked until the core car works.

What exists:
- Firmware sender `tsimcam/src/feed.cpp`, switched **off** (`FEED_ENABLED 0` in `config.h`). Device key in `secrets.h`.
  Trusted roots for the site in `feed_ca.h` (Google Trust Services, Let's Encrypt, SSL.com).
- Measured: HTTPS with certificate checking works. The open connection holds about **40 KB** of internal RAM
  (peak about 60 KB during the handshake). Each update after the first takes about 27 ms.
- **Problem found:** with the feed connected, opening the video ran internal RAM down to 3.7 KB and froze the board.
  A fix is written but untested: the feed closes its connection whenever a video viewer or a photo request starts,
  and waits 5 s after the last viewer before reconnecting.
- Not built yet: the site side (`functions/api/g7scout`, the page, `docs/feed-api.md` contract).
- Free Cloudflare plan is enough: about 3% of the daily request allowance per hour of remote driving.

Before switching it on: test the pause-for-video fix with video opened and closed repeatedly, and watch `heapMin`.

## 2. LLM navigator mode

A laptop script runs in a loop:
1. Take a photo (`/capture.jpg`) and read the sensors (`/status`).
2. Send them to Claude with a goal, such as "find the red ball" or "explore and describe the room".
3. Claude replies with a command like `drive(action, ms)`.
4. The script sends it to `/agent` as a short drive pulse. Pulses are already limited to 40% speed and 1 second.

The STM32 safety stops and the page's E-STOP always override it.

- Speed: about 2 seconds per step.
- Cost: roughly 1 US cent per step with Claude Opus 5.5. Haiku 5.5 is far cheaper but less capable.
- When: after the STM32 safety stop and the radar work. About half a day.


## 3. Other machine learning on the car

- **Person detection** for follow-me, best combined with the band so it follows the right person.
  Espressif's newest models need ESP-IDF 5. Our firmware uses Arduino on IDF 4.4, and moving over takes about a day.
- **Offline voice commands** with ESP-SR ("stop", "follow me"), in Idle where it is quiet.
- **Sound classification** for guard mode (knock, voice, clap, crash), trained on short recordings.


## 4. A second camera

- An ESP32-CAM with a new OV2640 camera. The OV2640 has hardware JPEG, which suits that board's slower chip.
  The GC2145 stays on the T-SIMCam.
- It would talk to the T-SIMCam over ESP-NOW (wireless), because no board has free pins left.
- Best use: a rear camera and rear guard.
- Needs: an OV2640 (RBD-1976) and an ESP32-CAM-MB programmer board.


## 5. Small extras

- **Clap commands:** two claps means stop. Uses the existing sound meter.
- **Sound direction with two microphones:** a second INMP441 microphone on the right channel of the onboard microphone's lines.
  It would mark where a sound came from on the video. Needs soldering onto the T-SIMCam. Skipped for now.
- **Sounds from the car itself** (agreed 2026-12-17, needs an active buzzer module on PB10): parking-sensor beeps that
  work without a phone; Avoid mode chirps when it turns and a sad tone when it gives up; Follow chirps when the fob is
  lost or found; 1 to 5 beeps on a mode change; E-STOP and link-lost alarms; a power-up tune; low-battery beeps.
  The page's Sounds switch should mute it too (a flag in the link frame).
- **Later, with more sensors:** warning sound from the left or right phone speaker (servo sweep); reversing beeps
  (rear ultrasonic); a red LED on the front that blinks with the beeps.
