#!/usr/bin/env bash
# Read the HC-SR04 distance from the STM32 over the ST-LINK (g_sonar).
#   tools/sonar.sh       one reading      tools/sonar.sh -w   keep watching (Ctrl-C to stop)
set -e
cd "$(dirname "$0")/.."
ELF=.pio/build/bluepill/firmware.elf
NM=$(command -v arm-none-eabi-nm || echo ~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm)
A=$("$NM" "$ELF" | awk '$3=="g_sonar"{print "0x"$1}'); T=$("$NM" "$ELF" | awk '$3=="uwTick"{print "0x"$1}')
OCD=$(ls -d ~/.platformio/packages/tool-openocd*/ | head -1)
once() {
  "$OCD/bin/openocd" -s "$OCD/scripts" -f interface/stlink.cfg -f target/stm32f1x.cfg -c init \
    -c "echo [read_memory $A 32 5]" -c "echo [read_memory $T 32 1]" -c shutdown 2>&1 | grep "^0x" | python3 -c '
import sys
l=[x.split() for x in sys.stdin.read().splitlines()]
us,cm,n,to,last=[int(x,0) for x in l[0]]; now=int(l[1][0],0)
age=now-last if n else None
d="none (out of range)" if cm==255 else f"{cm} cm"
print(f"distance {d:>20}   echo {us:5} us   readings {n}  timeouts {to}  last {age} ms ago")'
}
if [ "$1" = "-w" ]; then while true; do once; sleep 0.3; done; else once; fi
