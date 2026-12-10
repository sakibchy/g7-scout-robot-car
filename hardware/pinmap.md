# Pin map

Before wiring anything, update this table. Mark each pin's status as **planned**, **wired** or **tested**.

## T-SIMCam (ESP32-S3, V1.3)

Nearly every GPIO is wired to something on the board. The only ones we use externally:

| Pin | Use | Status |
|---|---|---|
| P1 TX (GPIO43) | UART → STM32 RX | planned |
| P1 RX (GPIO44) | UART ← STM32 TX | planned |
| GND | common ground with STM32 | planned |
| USB-C / 5 V | power from 5 V rail | planned |

Internal (fixed by the board): camera GPIO4–17, IR-cut GPIO18, power-enable GPIO1, SD 38–40/47, mic 2/41/42, USB 19/20. For the full verified map, see `~/Development/personal/GodCalc/NOTES.md`.

## STM32 Blue Pill (STM32F103C8T6)

Pins are tight, so plan here first. Reserved: PA13/PA14 (SWD for the ST-LINK), PA11/PA12 (USB), PB2 (BOOT1), PC13 (onboard LED).
Only these pins are **not 5 V tolerant**: PA0–PA7, PB0, PB1. Put 5 V signals elsewhere, such as the ultrasonic echo.

| Function | Pins (proposed) | Peripheral | Status |
|---|---|---|---|
| UART ↔ T-SIMCam | PA9 TX, PA10 RX | USART1 | planned |
| OLED | PB6 SCL, PB7 SDA | I2C1 | planned |
| Motor PWM L/R | TBD | TIM PWM | — (driver not chosen) |
| Motor direction | TBD | GPIO | — |
| Servo | TBD | TIM PWM 50 Hz | — |
| Ultrasonic trig/echo | TBD (echo on 5 V-tolerant pin) | TIM input capture | — |
| IR line array | TBD | GPIO / ADC | — |
| 4x4 keypad | TBD (8 pins) | GPIO + EXTI | — |
