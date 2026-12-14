#!/usr/bin/env bash
# Manual motor control over the ST-LINK (firmware: stm32/src/main.c, g_cmd).
#   tools/motor.sh LEFT RIGHT [MS]    LEFT/RIGHT -1000..1000 (sign = direction), MS default 1500, max 3000
# Examples: motor.sh 1000 0 = left wheel forward; motor.sh 0 -1000 = right wheel reverse; motor.sh 0 0 = stop
set -euo pipefail
cd "$(dirname "$0")/.."
L=${1:?left}; R=${2:?right}; MS=${3:-1500}
ADDR=$(arm-none-eabi-nm .pio/build/bluepill/firmware.elf 2>/dev/null | awk '$3=="g_cmd"{print $1}' || true)
[ -n "$ADDR" ] || ADDR=$(~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm .pio/build/bluepill/firmware.elf | awk '$3=="g_cmd"{print $1}')
A=$((16#$ADDR))
OCD=$(ls -d ~/.platformio/packages/tool-openocd*/ | head -1)
u32() { printf '0x%08x' $(( $1 & 0xffffffff )); }
"$OCD/bin/openocd" -s "$OCD/scripts" -f interface/stlink.cfg -f target/stm32f1x.cfg -c init \
  -c "mww $(u32 $((A+4))) $(u32 $L)" -c "mww $(u32 $((A+8))) $(u32 $R)" -c "mww $(u32 $((A+12))) $(u32 $MS)" \
  -c "set s [read_memory $(u32 $A) 32 1]; mww $(u32 $A) [expr {\$s + 1}]" -c shutdown >/dev/null 2>&1
echo "left=$L right=$R for ${MS} ms"
