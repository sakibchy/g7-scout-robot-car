#!/usr/bin/env bash
# Show what the STM32 receives from the T-SIMCam over the UART link (reads g_link over the ST-LINK).
#   tools/link.sh          one reading
#   tools/link.sh -w       keep watching (Ctrl-C to stop)
set -e
cd "$(dirname "$0")/.."
ELF=.pio/build/bluepill/firmware.elf
NM=$(command -v arm-none-eabi-nm || echo ~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm)
ADDR=$("$NM" "$ELF" | awk '$3=="g_link"{print "0x"$1}')
[ -n "$ADDR" ] || { echo "g_link not found in $ELF (build first)"; exit 1; }
OCD_DIR=$(ls -d ~/.platformio/packages/tool-openocd* | head -1)
OCD="$OCD_DIR/bin/openocd"
SCRIPTS="$OCD_DIR/scripts"

read_once() {
  # g_link: bytes, frames, crcErrors, lastFrameMs (4 x u32), then LinkFrame (10 bytes); HAL tick = uwTick
  local TICK; TICK=$("$NM" "$ELF" | awk '$3=="uwTick"{print "0x"$1}')
  local DRV; DRV=$("$NM" "$ELF" | awk '$3=="g_drive"{print "0x"$1}')
  "$OCD" -s "$SCRIPTS" -f interface/stlink.cfg -f target/stm32f1x.cfg \
    -c "init" -c "echo [read_memory $ADDR 32 4]" -c "echo [read_memory $((ADDR+16)) 8 10]" \
    -c "echo [read_memory $TICK 32 1]" -c "echo [read_memory $DRV 32 4]" -c "shutdown" 2>&1 | grep "^0x" | python3 -c '
import sys
l=[x.split() for x in sys.stdin.read().strip().splitlines()[-4:]]
b,f,e,t=[int(x,0) for x in l[0]]; fr=[int(x,0) for x in l[1]]; now=int(l[2][0],0)
s8=lambda v: v-256 if v>127 else v
fl=fr[1]; names=["target","app","E-STOP","guard"]
on=",".join(n for i,n in enumerate(names) if fl>>i&1) or "-"
modes=["none","Idle","Manual","Line","Obstacle","Follow"]
age=(now-t) if f else None
print(f"bytes {b}  frames {f}  crc errors {e}  last frame {age} ms ago" + ("  <-- STALE (motors would stop)" if age is None or age>200 else ""))
m,lw,rw,why=[int(x,0) for x in l[3]]; lw-= (lw>>31)<<32; rw-= (rw>>31)<<32
why=["driving" if m in (2,4,5) else "-","STOP: link lost","STOP: app not alive","STOP: E-STOP","FORWARD BLOCKED: obstacle","STOP: no gap found (Obstacle mode gave up)","STOP: ultrasonic not answering","WAITING: Follow mode, band not in view"][why]
print(f"  car: mode {modes[m] if m<6 else m}  motors L {lw:5} R {rw:5}  {why}")
print(f"  seq {fr[0]:3}  flags [{on}]  mode_req {modes[fr[2]] if fr[2]<6 else fr[2]}  throttle {s8(fr[5]):4}  steer {s8(fr[6]):4}  target x {s8(fr[3]):4} size {fr[4]:3}")'
}
if [ "$1" = "-w" ]; then while true; do read_once; sleep 0.5; done; else read_once; fi
