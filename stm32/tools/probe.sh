#!/usr/bin/env bash
# Full identification sweep of the STM32 behind the ST-LINK. Read-only except a RAM
# write/readback test above the advertised RAM (chip halted, values restored, flash untouched).
# Usage: stm32/tools/probe.sh [outfile]   (default: hardware/probes/stm32-<date>.txt)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$ROOT/hardware/probes/stm32-$(date +%Y%m%d-%H%M).txt}
mkdir -p "$(dirname "$OUT")"
OCD=(openocd -f interface/stlink.cfg -f target/stm32f1x.cfg)

{
echo "# STM32 probe $(date -Iseconds)"
echo; echo "## ST-LINK (st-info)"
st-info --version 2>&1 | grep -v DEBUG
st-info --probe 2>&1 | grep -v DEBUG
echo; echo "## Registers (openocd, core halted)"
"${OCD[@]}" -c "init" -c "halt" \
  -c "echo {--- SCB CPUID (0xE000ED00)}"           -c "mdw 0xE000ED00" \
  -c "echo {--- DBGMCU_IDCODE (0xE0042000)}"       -c "mdw 0xE0042000" \
  -c "echo {--- DBGMCU_CR (0xE0042004)}"           -c "mdw 0xE0042004" \
  -c "echo {--- Flash size reg, KB (0x1FFFF7E0)}"  -c "mdh 0x1FFFF7E0" \
  -c "echo {--- Unique ID 96-bit (0x1FFFF7E8)}"    -c "mdw 0x1FFFF7E8 3" \
  -c "echo {--- Option bytes (0x1FFFF800)}"        -c "mdw 0x1FFFF800 4" \
  -c "echo {--- FLASH_OBR (0x4002201C)}"           -c "mdw 0x4002201C" \
  -c "echo {--- FLASH_WRPR (0x40022020)}"          -c "mdw 0x40022020" \
  -c "echo {--- ROM table PID4..7,PID0..3,CID0..3 (0xE00FFFD0)}" -c "mdw 0xE00FFFD0 12" \
  -c "echo {--- RCC_CR, RCC_CFGR (0x40021000)}"    -c "mdw 0x40021000 2" \
  -c "echo {--- System memory bootloader start (0x1FFFF000)}" -c "mdw 0x1FFFF000 4" \
  -c "echo {--- Vector table of flashed app (0x08000000)}"    -c "mdw 0x08000000 2" \
  -c "echo {--- Flash above 32 KB readable? (0x08008000)}"    -c "if {[catch {mdw 0x08008000 4}]} {echo {bus error: no flash here}}" \
  -c "echo {--- Flash above 64 KB readable? (0x08010000)}"    -c "if {[catch {mdw 0x08010000 4}]} {echo {bus error: no flash here}}" \
  -c "echo {--- RAM test above 10 KB (0x20002800): save, write A5A5A5A5, read, restore}" \
  -c "if {[catch {set a [read_memory 0x20002800 32 1]; mww 0x20002800 0xA5A5A5A5; mdw 0x20002800; mww 0x20002800 \$a}]} {echo {bus error: no RAM here}}" \
  -c "echo {--- RAM test at end of 20 KB (0x20004FFC)}" \
  -c "if {[catch {set b [read_memory 0x20004FFC 32 1]; mww 0x20004FFC 0x5A5A5A5A; mdw 0x20004FFC; mww 0x20004FFC \$b}]} {echo {bus error: no RAM here}}" \
  -c "resume" -c "shutdown" 2>&1 | grep -vE "^(Open On-Chip|Licensed|For bug|\s+http|DEPRECATED|Info : (Listening|starting gdb))"
echo; echo "## Flash image checksum (first 32 KB)"
TMP=$(mktemp)
st-flash read "$TMP" 0x08000000 32768 >/dev/null 2>&1 && sha256sum "$TMP" | cut -c1-64 || echo "read failed"
rm -f "$TMP"
} | tee "$OUT"
echo; echo "saved: $OUT"
