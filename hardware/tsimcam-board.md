# LilyGO T-SIMCam V1.3: board probe results

Probed 2026-12-14 with `tsimcam/tools/probe.sh` (raw dump: `probes/tsimcam-20261214-0149.txt`).
Camera details are in `tsimcam-gc2145.md`. Pin facts below come from the V1.3 schematic and an earlier live probe of this board.

## Chip

| Item | Value |
|---|---|
| SoC | **ESP32-S3** (QFN56), revision **v0.2** (wafer major 0, minor 2), package version 0 |
| Features | WiFi, Bluetooth 5 LE, dual core + LP core, 240 MHz |
| PSRAM | **8 MB embedded in the package** (AP Memory, 3.3 V, rated to 85 °C), i.e. an ESP32-S3R8-class part |
| Crystal | 40 MHz |
| USB | native USB-Serial/JTAG, `303a:1001` |
| MAC (WiFi STA) | `e4:b0:63:8a:ee:5c` (no custom MAC burned) |
| Optional unique ID | `66 23 83 11 81 ca ea 3f ea a7 06 72 dd 50 8c a1` |
| Flash | Winbond `0xEF`/`0x4018` = **W25Q128, 16 MB**, quad, 3.3 V |

## Security / eFuses: all factory defaults

Secure boot **off**, flash encryption **off** (SPI_BOOT_CRYPT_CNT 0), no keys burned (all key blocks USER/EMPTY),
JTAG and USB-JTAG **not** disabled, download mode **enabled**, USB pins not swapped. Only the factory ADC,
temperature and LDO calibration fuses are set. Nothing irreversible has been done to this chip.

## Flash layout (partition table at 0x8000)

| Name | Type | Offset | Size |
|---|---|---|---|
| nvs | data/nvs | 0x9000 | 20 KB |
| otadata | data/ota | 0xE000 | 8 KB |
| app0 | app/ota_0 | 0x10000 | 6400 KB |
| app1 | app/ota_1 | 0x650000 | 6400 KB |
| spiffs | data/spiffs | 0xC90000 | 3456 KB |
| coredump | data/coredump | 0xFF0000 | 64 KB |

This is the `default_16MB.csv` layout. Two app slots make OTA possible; the firmware is ~0.9 MB of 6.25 MB.

## Runtime (from /status and /mem)

- Internal heap total ~339 KB. Per-part use (camera, WiFi, encoders…) is measured live at `http://<board>/mem`.
- PSRAM 8 MB, ~1 MB used.

## Pins and onboard parts (V1.3)

```
GPIO0   BOOT button (active low)        GPIO38  SD MOSI/CMD
GPIO1   PWR_ON (must be HIGH)           GPIO39  SD SCK
GPIO2   mic I2S DATA                    GPIO40  SD MISO/DATA0
GPIO3   battery voltage (ADC, gated)    GPIO41  mic I2S BCLK
GPIO4   camera SDA                      GPIO42  mic I2S WS
GPIO5   camera SCL                      GPIO43  P1 header TX  -> STM32 PA10
GPIO6–17 camera DVP data/VSYNC/HREF/PCLK/XCLK   GPIO44  P1 header RX  <- STM32 PA9
GPIO18  IR-cut filter                   GPIO45/46  Mini PCIe modem UART
GPIO19/20 native USB                    GPIO47  SD CS
GPIO21  Mini PCIe status LED (input)    GPIO48  Mini PCIe reset
```

| Part | Notes |
|---|---|
| Microphone | MEMS **MSM261S4030H0R**, I2S, talks in the **left** slot. Used by the sound meter / guard mode |
| Speaker | **none** (no DAC or amplifier) |
| Mini PCIe + nano-SIM | socket only, **no modem fitted** (a probe got no reply to `AT`) |
| microSD | SPI mode, CS 47 (unused by our firmware) |
| Power | USB-C 5 V only (no 5 V pin), regulated to 3.3 V; also a 1-cell Li-Po connector with charger |
| Free GPIO | effectively none besides GPIO0 (BOOT); P1 (43/44) is our STM32 link |

WiFi is **2.4 GHz only**. On Arch-based Linux, serial ports belong to the `uucp` group (not `dialout`).

## Quirks

- **esptool's own hard reset can leave the board in download mode** (no app, no WiFi). Pulse RTS from the host
  (DTR low, RTS high 100 ms, RTS low) or press RESET. The probe script does this.
- Opening the USB serial port from Python with default DTR/RTS can also reset the board.
- **USB cables:** the USB-B-to-C cable in the kit is effectively charge-only (`error -71` / "device not accepting address").
  Use the USB-C to USB-C cable, or flash over WiFi (OTA).
