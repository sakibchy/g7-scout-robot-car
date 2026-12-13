# Pin map

Before wiring anything, update this table. Mark each pin's status as **planned**, **wired** or **tested**.

## T-SIMCam (ESP32-S3, V1.3)

Nearly every GPIO is wired to something on the board. The only ones we use externally:

| Pin | Use | Status |
|---|---|---|
| P1 TX (GPIO43) | UART → STM32 PA10 (RX) | planned |
| P1 RX (GPIO44) | UART ← STM32 PA9 (TX) | planned |
| GND | common ground with STM32 | planned |
| USB-C | 5 V from the buck (no 5 V pin on this board) | planned |

Internal (fixed by the board): camera GPIO4–17, IR-cut GPIO18, power-enable GPIO1, SD 38–40/47, mic 2/41/42, USB 19/20. For the full verified map, see `~/Development/personal/GodCalc/NOTES.md`.

## STM32 Blue Pill (STM32F103C8T6)

Reserved: PA13/PA14 (SWD for the ST-LINK), PB2 (BOOT1), PC13 (onboard LED). USB isn't used (we program with the ST-LINK), so PA11 is a normal GPIO.
PC14/PC15 are wired to the 32 kHz crystal on the Blue Pill: avoid them.
Only these pins are **not 5 V tolerant**: PA0–PA7, PB0, PB1. Anything that can output 5 V goes elsewhere.
PA15, PB3 and PB4 are JTAG pins by default: the firmware must disable JTAG (keep SWD) to use them.

| Function | Pin(s) | Peripheral | 5 V signal? | Status |
|---|---|---|---|---|
| UART TX → T-SIMCam GPIO44 | PA9 | USART1 TX | no (3.3 V both sides) | planned |
| UART RX ← T-SIMCam GPIO43 | PA10 | USART1 RX | no | planned |
| OLED SCL / SDA | PB6 / PB7 | I2C1 | pull-ups may be 5 V if OLED is on 5 V; PB6/PB7 are tolerant | planned |
| L298N ENA (left speed) | PB8 | TIM4_CH3 PWM ~1 kHz | no | planned |
| L298N ENB (right speed) | PB9 | TIM4_CH4 PWM | no | planned |
| L298N IN1 / IN2 (left dir) | PB12 / PB13 | GPIO out | no | planned |
| L298N IN3 / IN4 (right dir) | PB14 / PB15 | GPIO out | no | planned |
| Servo signal | PA6 | TIM3_CH1 PWM 50 Hz | no | planned |
| Ultrasonic ECHO | PA8 | TIM1_CH1 input capture | **yes** (PA8 is tolerant) | planned |
| Ultrasonic TRIG | PA11 | GPIO out (10 µs pulse) | no | planned |
| Line sensor S1–S5 (left→right) | PA15, PB3, PB4, PB5, PB10 | GPIO in | **yes** if the array runs on 5 V (all tolerant) | planned |
| IR sensor | PB11 | GPIO in | **yes** (tolerant) | planned |
| Keypad rows R1–R4 | PA0, PA1, PA2, PA3 | GPIO out | no (keypad is passive) | planned |
| Keypad cols C1–C4 | PA4, PA5, PA7, PB1 | GPIO in, pull-up, EXTI4/5/7/1 | no | planned |
| Battery voltage | PB0 | ADC1_IN8 via 20k/10k divider (8.4 V → 2.8 V) | divided | planned |
| Status LED | PC13 | GPIO (onboard, active low) | | planned |
| Spare | PA12 (has the USB 1.5k pull-up), PC14/PC15 (crystal) | | | |

Timers: TIM1 = ultrasonic capture, TIM2 = free (control-loop tick), TIM3 = servo, TIM4 = motors.

### L298N module notes
- Remove the **ENA** and **ENB** jumpers so PB8/PB9 can control speed with PWM.
- Keep the **5V-EN** jumper on (its regulator powers the L298N's own logic). **Don't** connect its 5 V terminal to our 5 V rail.
- Motor A (OUT1/OUT2) = left, motor B (OUT3/OUT4) = right. If a wheel spins backwards, swap that motor's two wires.
