# STM32 Blue Pill: probe results

Probed 2026-12-14 with `stm32/tools/probe.sh`. Raw output: [probes/stm32-20261214-0146.txt](probes/stm32-20261214-0146.txt).
Run the script again whenever a different board is connected.


## Summary

- The chip is an **STM32F103C6**, not the usual C8.
- That means **32 KB flash and 10 KB RAM** (half the usual), and **no TIM4, USART3, I2C2 or SPI2**.
- It runs at **72 MHz** from the 8 MHz crystal.
- It is not read-protected, so it can be flashed and debugged freely.

The pin map ([pinmap.md](pinmap.md)) is built around these limits.


## Chip details

| Item | Value | How we know |
|---|---|---|
| Core | ARM Cortex-M3, revision r1p1 | CPUID register `0x411FC231` (GD32 clones report r2p1) |
| Device | low-density STM32F10x, revision A | device ID `0x412`, DBGMCU_IDCODE `0x10006412` |
| Flash | 32 KB, 1 KB pages | size register reads `0x0020`; reading past 32 KB gives a bus error |
| RAM | 10 KB (0x20000000 to 0x200027FF) | reading past 10 KB gives a bus error |
| Unique ID | `05D4FF38 374E3230 43136937` | address 0x1FFFF7E8 |
| Maker | STMicroelectronics | debug ROM table, JEP106 code `0x20` |
| Read protection | off | option byte RDP = `0xA5` |
| Write protection | none | FLASH_WRPR = `0xFFFFFFFF` |
| Watchdog | software-controlled | option byte USER = `0xFF` |
| Built-in bootloader | v2.2, present | flashes over USART1 (PA9/PA10). We use it for WiFi flashing through the T-SIMCam, entered by software (backup-register note + reset), see [stm32/README.md](../stm32/README.md). Runs at 24 MHz (HSI/2 x6) |
| Clock | 72 MHz (8 MHz crystal, PLL x9) | RCC_CR `0x03036283`, RCC_CFGR `0x001D040A` |

One oddity: the debug ROM table reports part number `0x410` (medium-density), while the device ID says `0x412`.
The memory tests show it really is a 32 KB / 10 KB chip.

**Peripherals available:** TIM1 (advanced), TIM2, TIM3, USART1, USART2, I2C1, SPI1, ADC1, ADC2.

**Flash contents:** our own firmware. The factory demo program was overwritten before it could be backed up.
Its stack pointer (`0x20002800`) showed it was built for this 10 KB chip.


## Programmer: ST-LINK V2 (clone)

| Item | Value |
|---|---|
| USB ID | `0483:3748` |
| Firmware | `V2J37S7` |
| Serial | `B55B5A1A000000009F19F001` |
| Target voltage | 3.18 V |
| Reset wire | not connected; software reset is used instead |
| Tools | `st-info` and `st-flash` 1.9.0, OpenOCD, PlatformIO (`upload_protocol = stlink`) |


## Connection problems and fixes

**Symptom:** `st-info` said "Failed to enter SWD mode" and OpenOCD said "unable to connect to the target",
while still showing about 3.18 V.

**Why that was confusing:** the ST-LINK measures its own 3.3 V output. A voltage reading does not prove the board is connected.

**Fix:** the SWD wiring and header were fixed: SWDIO to DIO, SWCLK to DCLK, GND, 3.3V.

**Second time (2026-12-17):** "unable to connect" again, with the errors changing on every try (DP_FAULT, DP_ERROR,
IDCODE_ERROR). Swapping wires, new jumpers, 100 kHz, BOOT0 = 1, holding RESET and taking the board off the car all failed.
While stuck, the ST-LINK's 3.3V pin did not power the board either. **Unplugging the ST-LINK's USB and plugging it back
in fixed it at once.** It happened a second time the same day, and replugging fixed it again.

**If it happens again:**
1. **Replug the ST-LINK's USB.**
2. Check the data wires and the solder joints on the 4-pin header.
3. Or set BOOT0 to 1 and press RESET. This stops a running program from blocking SWD.
4. Flash, then set BOOT0 back to 0.
5. Or skip the ST-LINK: flash over WiFi (`python3 tools/stm32_flash.py` in `stm32/`).

**OpenOCD tip:** OpenOCD stops at the first bus error. Wrap test reads in `catch` (the probe script does this),
or the chip stays halted.
