# STM32 "Blue Pill": probe results

Probed 2026-12-14 with `stm32/tools/probe.sh` (raw dump: `probes/stm32-20261214-0146.txt`).
Re-run the script whenever a different board is connected.

## Microcontroller: STM32F103**C6**, not the usual C8

| Item | Value | Source |
|---|---|---|
| Core | ARM **Cortex-M3 r1p1** (CPUID `0x411FC231`) | SCB->CPUID. GD32 clones report r2p1 |
| Device | `0x412` = STM32F10x **low-density**, revision `0x1000` (rev A) | DBGMCU_IDCODE `0x10006412` |
| Flash | **32 KB**, 1 KB pages | size register `0x0020`; reading 0x08008000 or 0x08010000 gives a **bus error** (no hidden flash) |
| RAM | **10 KB** (0x20000000–0x200027FF) | 0x20002800 and 0x20004FFC give a **bus error** (no hidden RAM) |
| Unique ID (96-bit) | `05D4FF38 374E3230 43136937` | 0x1FFFF7E8 |
| Debug ROM table | JEP106 `0x20` bank 0 = **STMicroelectronics**, part `0x410` | 0xE00FFFD0. Note: the part number reads 0x410 (medium-density) while DEV_ID is 0x412; memory tests confirm it behaves as a C6 |
| Option bytes | RDP `0xA5` (**not read-protected**), USER `0xFF` (software watchdog, no reset on stop/standby), WRP none | 0x1FFFF800 = `FFFF5AA5 FFFFFFFF …`, FLASH_OBR `0x03FFFFFC`, FLASH_WRPR `0xFFFFFFFF` |
| ROM bootloader | present (reset vector `0x1FFFF021`) | system memory 0x1FFFF000; usable via BOOT0=1 + USART1 (PA9/PA10) |
| Clock | 8 MHz crystal works; PLL ×9 = **72 MHz** | RCC_CR `0x03036283` (HSE ready, PLL locked), RCC_CFGR `0x001D040A` |

**Peripherals on a low-density F103:** TIM1 (advanced), TIM2, TIM3; USART1, USART2; I2C1; SPI1; ADC1, ADC2.
**Not present:** TIM4, USART3, I2C2, SPI2. The pin map (`pinmap.md`) is built for this.

**Flash contents now:** our blink test (`stm32/src/main.c`), SHA-256 of the 32 KB image `ec6dc1fe…d45ced959`.
The factory demo program was overwritten before it could be backed up. Its stack pointer (`0x20002800`)
shows it was built for this 10 KB part.

## Programmer: ST-LINK/V2 (clone)

| Item | Value |
|---|---|
| USB ID | `0483:3748` |
| Firmware | `V2J37S7` |
| Serial | `B55B5A1A000000009F19F001` |
| Target voltage measured | 3.18 V |
| Reset line | NRST not connected, so the software reset (AIRCR) is used |
| Tools | `st-info`/`st-flash` 1.9.0, OpenOCD (`interface/stlink.cfg` + `target/stm32f1x.cfg`), PlatformIO `upload_protocol = stlink` |

## Connecting: what went wrong and what fixed it

- At first, `st-info` showed **"Failed to enter SWD mode"** and OpenOCD **"unable to connect to the target"**,
  while still reporting ~3.18 V. The ST-LINK measures its own 3.3 V output, so that reading doesn't prove the board is
  connected. It worked after the SWD wiring/header was fixed (SWDIO→DIO, SWCLK→DCLK, GND, 3.3V).
- If it fails again: check the data wires and the soldering of the 4-pin header, or set **BOOT0 = 1** and press RESET
  (that keeps a running program from blocking SWD), flash, then set BOOT0 back to 0.
- OpenOCD stops at the first bus error. Wrap test reads in `catch` (the probe script does) or the core stays halted.
