# Pin map

Before wiring anything, update this table. Mark each pin's status as **planned**, **wired** or **tested**.
What has actually been tested, how we checked it, and the gotchas we hit: [`wiring-tested.md`](wiring-tested.md).

## T-SIMCam (ESP32-S3, V1.3)

Nearly every GPIO is wired to something on the board. The only ones we use externally:

| Pin | Use | Status |
|---|---|---|
| IO45 (6-pin header) | UART TX → STM32 PA10 (RX) | **tested** 2026-12-15 (P1 43/44 is a JST socket; Mini PCIe slot empty) |
| IO46 (6-pin header) | UART RX ← STM32 PA9 (TX) | **tested** 2026-12-15 |
| GND | common ground with STM32 (G) | **tested** 2026-12-15 (header not soldered yet: solder IO45/IO46/GND) |
| USB-C | 5 V from the buck (no 5 V pin on this board) | planned |

Internal (fixed by the board): camera GPIO4–17, IR-cut GPIO18, power-enable GPIO1, SD 38–40/47, mic 2/41/42, USB 19/20. For the full verified map, see [`tsimcam-board.md`](tsimcam-board.md).

## STM32 Blue Pill — actually an STM32F103**C6** (read with the ST-LINK on 2026-12-14)

CPUID `0x411FC231` (Cortex-M3 r1p1), device ID `0x412` (low-density), flash-size register 32 KB, 10 KB RAM.
Compared with the usual C8: half the memory, and **no TIM4 and no USART3**. Timers available: TIM1 (advanced), TIM2, TIM3.

Reserved: PA13/PA14 (SWD for the ST-LINK), PB2 (BOOT1), PC13 (onboard LED). PC14/PC15 are wired to the 32 kHz crystal: avoid them.
Only these pins are **not 5 V tolerant**: PA0–PA7, PB0, PB1. Anything that can output 5 V goes elsewhere.
PA15, PB3 and PB4 are JTAG pins by default: the firmware must disable JTAG (keep SWD) to use them.

| Function | Pin(s) | Peripheral | 5 V signal? | Status |
|---|---|---|---|---|
| UART TX → T-SIMCam IO46 | PA9 | USART1 TX | no (3.3 V both sides) | **tested** 2026-12-15 |
| UART RX ← T-SIMCam IO45 | PA10 | USART1 RX | no | **tested** 2026-12-15 |
| OLED SCL / SDA | PB6 / PB7 | I2C1 | pull-ups may be 5 V if OLED is on 5 V; PB6/PB7 are tolerant | planned |
| L298N ENA (left speed) | **PA0** | **TIM2_CH1** PWM ~1 kHz | no (output) | planned |
| L298N ENB (right speed) | **PA1** | **TIM2_CH2** PWM | no (output) | planned |
| L298N IN1 / IN2 (left dir) | PB12 / PB13 | GPIO out | no | **tested** 2026-12-14 |
| L298N IN3 / IN4 (right dir) | PB14 / PB15 | GPIO out | no | **tested** 2026-12-14 |
| Servo signal | PA6 | TIM3_CH1 PWM 50 Hz | no | planned |
| Ultrasonic ECHO | PA8 | TIM1_CH1 input capture (PWM-input mode, 1 µs) | **yes** (PA8 is tolerant) | **tested** 2026-12-15 |
| Ultrasonic TRIG | PA11 | GPIO out (10 µs pulse) | no | **tested** 2026-12-15 |
| Line sensor S1–S5 (left→right) | PA15, PB3, PB4, PB5, **PB8** | GPIO in (JTAG off, SWD on) | **yes**: the array drives 5 V push-pull (74HC14); all tolerant | **wired** 2026-12-15 (reads OK; range short, see probes/line-sensor) |
| IR sensor | **PB9** | GPIO in | **yes** (tolerant) | planned |
| Keypad rows R1–R4 | **PA2, PA3, PA12, PB10** | GPIO out | no (keypad is passive) | planned |
| Keypad cols C1–C4 | PA5, PA7, PB0, PB1 | GPIO in, pull-up, EXTI5/7/0/1 | no | planned |
| Battery voltage | **PA4** | ADC12_IN4 via 20k/10k divider (8.4 V → 2.8 V) | divided | planned |
| Status LED | PC13 | GPIO (onboard, active low) | | **tested** (blink, 2026-12-14) |
| Spare | PB11 | | | |

Timers: TIM1 = ultrasonic capture, TIM2 = motor PWM, TIM3 = servo 50 Hz. The control loop runs from SysTick (1 ms).
HC-05 (optional, later): only USART2 is left (PA2 TX / PA3 RX), which takes keypad rows R1/R2. Then move those rows to PB11
and drop one keypad column (4x3 is enough for mode keys), or drop the IR sensor.

### L298N module notes
- Remove the **ENA** and **ENB** jumpers so PA0/PA1 can control speed with PWM.
- Keep the **5V-EN** jumper on (its regulator powers the L298N's own logic). **Don't** connect its 5 V terminal to our 5 V rail.
- Motor A (OUT1/OUT2) = left, motor B (OUT3/OUT4) = right. If a wheel spins backwards, swap that motor's two wires.
