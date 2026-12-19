#!/usr/bin/env bash
# Show the 5-channel line sensor as seen by the STM32 (g_line over the ST-LINK), with the connection check.
# Which way round: tape under the car's LEFT side must light the first cell. If the last one lights, set
# LINE_MIRROR 1 in src/line.c.
#   tools/line.sh     one reading      tools/line.sh -w   keep watching (Ctrl-C to stop)
set -e
cd "$(dirname "$0")/.."
ELF=.pio/build/bluepill/firmware.elf
NM=$(command -v arm-none-eabi-nm || echo ~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm)
A=$("$NM" "$ELF" | awk '$3=="g_line"{print "0x"$1}')
OCD=$(ls -d ~/.platformio/packages/tool-openocd*/ | head -1)
once() {
  "$OCD/bin/openocd" -s "$OCD/scripts" -f interface/stlink.cfg -f target/stm32f1x.cfg -c init \
    -c "echo [read_memory $A 32 5]" -c shutdown 2>&1 | grep "^0x" | python3 -c '
import sys
raw,bits,ch,nd,nc=[int(x,0) for x in sys.stdin.read().split()]
cells=" ".join(("##" if bits>>i&1 else "..") for i in range(5))
pins=" ".join(str(raw>>i&1) for i in range(5))
bad=" ".join(f"S{i+1}" for i in range(5) if nd>>i&1)
conn=f"NOT CONNECTED: {bad} (pins float: check 5 V, GND, OUT wires)" if nd else ("connected" if nc else "")
print(f"left S1..S5 right [ {cells} ]   pins {pins}   changes {ch}   {conn}")'
}
if [ "$1" = "-w" ]; then while true; do once; sleep 0.3; done; else once; fi
