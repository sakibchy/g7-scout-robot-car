# Pin map

Update this file **before** wiring a pin. Each pin has a status:
- **Planned**: chosen, not wired yet
- **Wired**: connected, works, not fully tested
- **Tested**: connected and checked

How each tested pin was checked, and the problems we hit: [wiring-tested.md](wiring-tested.md).


## STM32 Blue Pill

The chip is an STM32F103**C6** (32 KB flash, 10 KB RAM). Compared with the usual C8 it has
**no TIM4 and no USART3**. Timers available: TIM1, TIM2, TIM3. Details: [stm32-blue-pill.md](stm32-blue-pill.md).

### Pins in use

| Function | Pin | Peripheral | Status |
|---|---|---|---|
| UART TX, to T-SIMCam IO46 | PA9 | USART1 TX (also the ROM loader, for WiFi flashing) | Tested 2026-12-15 |
| UART RX, from T-SIMCam IO45 | PA10 | USART1 RX (also the ROM loader, for WiFi flashing) | Tested 2026-12-15 |
| L298N IN1 / IN2 (left direction) | PB12 / PB13 | GPIO output; also the 100 Hz software speed PWM while ENA is bridged | Tested 2026-12-14 |
| L298N IN3 / IN4 (right direction) | PB14 / PB15 | GPIO output; also the 100 Hz software speed PWM while ENB is bridged | Tested 2026-12-14 |
| L298N ENA (left speed) | PA0 | TIM2 channel 1, PWM 1 kHz | Planned: not wired, ENA bridged to 5 V (`SOFT_PWM 1`) |
| L298N ENB (right speed) | PA1 | TIM2 channel 2, PWM 1 kHz | Planned: not wired, ENB bridged to 5 V (`SOFT_PWM 1`) |
| Ultrasonic Trig | PA11 | GPIO output, 10 µs pulse | Tested 2026-12-15, on the car 2026-12-17 |
| Ultrasonic Echo | PA8 | TIM1 channel 1, input capture (1 µs) | Tested 2026-12-15, on the car 2026-12-17 |
| Line sensor S1 to S5 (left to right) | PA15, PB3, PB4, PB5, PB8 | GPIO input | Wired 2026-12-15 |
| Servo signal | PA6 | TIM3 channel 1, PWM 50 Hz | Planned |
| OLED SCL / SDA | PB6 / PB7 | I2C1 | Planned |
| IR sensor | PB9 | GPIO input | Planned |
| Battery voltage | PA4 | ADC channel 4, through a 20k/10k divider | Planned |
| Status LED (onboard) | PC13 | GPIO output, on when low | Tested 2026-12-14 |
| Spare | PA2, PA3, PA5, PA7, PA12, PB0, PB1, PB10, PB11 | | freed when the keypad was dropped (2026-12-16) |

### 5 V signals

Only these pins are **not** 5 V tolerant: **PA0 to PA7, PB0, PB1**. Never send 5 V into them.

Pins that receive 5 V signals, all tolerant:
- PA8: ultrasonic Echo
- PA15, PB3, PB4, PB5, PB8: line sensor (it drives full 5 V outputs)
- PB9: IR sensor
- PB6/PB7: OLED, if it runs on 5 V with 5 V pull-ups

The battery voltage on PA4 goes through a divider: 8.4 V becomes 2.8 V.

### Reserved pins

| Pin | Reason |
|---|---|
| PA13, PA14 | SWD, for the ST-LINK |
| PB2 | BOOT1 |
| PC13 | onboard LED |
| PC14, PC15 | 32 kHz crystal: avoid |

PA15, PB3 and PB4 are JTAG pins after reset. The firmware turns JTAG off (SWD stays on) so the line sensor can use them.

### Timers

| Timer | Use |
|---|---|
| TIM1 | ultrasonic echo capture |
| TIM2 | motor speed PWM |
| TIM3 | servo 50 Hz |
| SysTick | 1 ms control loop tick; also steps the software motor PWM (`motorTick`) |

The backup register **BKP_DR1** carries the "enter the ROM loader" note across a reset (value 0xB007, WiFi flashing).

### Optional HC-05 Bluetooth (later)

USART2 (PA2 TX, PA3 RX) is free for it. The HC-05's TX is 3.3 V, so it is safe on PA3.


## T-SIMCam (ESP32-S3, V1.3)

Almost every pin on this board is already used by the board itself. We only use these:

| Pin | Use | Status |
|---|---|---|
| IO45 (6-pin header) | UART TX, to STM32 PA10 | Tested 2026-12-15 |
| IO46 (6-pin header) | UART RX, from STM32 PA9 | Tested 2026-12-15 |
| GND (6-pin header) | common ground with the STM32 | Tested 2026-12-15 |
| USB-C | 5 V power from the buck converter (the board has no 5 V pin) | Planned |

Notes:
- The header pins are **not soldered yet**. Solder IO45, IO46 and GND before driving.
- The P1 header (GPIO43/44) was the first plan, but it is a small JST socket that jumpers don't fit.
- IO45/IO46 are the Mini PCIe modem's serial pins. Our slot is empty, so they are free.

Used by the board itself: camera GPIO4 to 17, IR-cut filter GPIO18, power enable GPIO1, SD card GPIO38 to 40 and 47,
microphone GPIO2, 41, 42, USB GPIO19/20. Full map: [tsimcam-board.md](tsimcam-board.md).


## L298N motor driver

- **5V-EN jumper:** keep it on. It powers the L298N's own logic.
- **+5V screw terminal:** leave it empty. Never connect it to our 5 V rail or to a battery.
- **ENA and ENB jumpers:** take the bridges off **before** wiring PA0/PA1, so the STM32 controls speed.
  The firmware already drives PA0/PA1 as PWM outputs, and they are **not 5 V tolerant**: a wire from PA0 to an ENA
  that is still bridged to 5 V would push 5 V into the pin.
- **Motors:** left on OUT1/OUT2, right on OUT3/OUT4. If a wheel spins backwards, swap that motor's two wires.
