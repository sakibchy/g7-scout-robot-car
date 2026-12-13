#!/usr/bin/env bash
# Full identification sweep of the T-SIMCam (ESP32-S3) over USB, plus its runtime view over WiFi.
# Read-only: chip/flash/eFuse info and the partition table; the board resets into download
# mode for the USB part and is hard-reset back into the app afterwards.
# Needs esptool >= 4.8 with espefuse:  python3 -m venv ~/.cache/robocar-tools-venv &&
#   ~/.cache/robocar-tools-venv/bin/pip install esptool
# Usage: tsimcam/tools/probe.sh [host-ip] [outfile]
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
HOST=${1:-192.168.0.200}
OUT=${2:-$ROOT/hardware/probes/tsimcam-$(date +%Y%m%d-%H%M).txt}
PY=${PY:-$HOME/.cache/robocar-tools-venv/bin/python}
PORT=$(ls /dev/serial/by-id/usb-Espressif* 2>/dev/null | head -1)
GEN=$(find ~/.platformio/packages/framework-arduinoespressif32/tools -name gen_esp32part.py | head -1)
mkdir -p "$(dirname "$OUT")"
ET=("$PY" -m esptool --chip esp32s3 --port "$PORT")

{
echo "# T-SIMCam probe $(date -Iseconds)"
echo "port: ${PORT:-none}"
if [ -n "$PORT" ]; then
  echo; echo "## Chip, MAC, flash (esptool)"
  "${ET[@]}" --after no-reset flash-id 2>&1 | grep -vE "^(Serial port|Connecting|Uploading stub|Running stub|Stub running|Staying|Hard resetting|esptool v)"
  echo; echo "## Security info"
  "${ET[@]}" --before no-reset --after no-reset get-security-info 2>&1 | grep -vE "^(Serial port|Connecting|esptool v|Staying)"
  echo; echo "## eFuse summary"
  "$PY" -m espefuse --chip esp32s3 --port "$PORT" --before no-reset summary 2>&1 | grep -vE "^(Connecting|espefuse v|Serial port|=+$)"
  echo; echo "## Partition table (flash 0x8000)"
  TMP=$(mktemp)
  "${ET[@]}" --before no-reset --after hard-reset read-flash 0x8000 0xC00 "$TMP" >/dev/null 2>&1 \
    && python3 "$GEN" "$TMP" 2>/dev/null || echo "read failed"
  rm -f "$TMP"
  # esptool's own hard reset often leaves this board in download mode; pulse RTS ourselves
  python3 -c "import serial,time; s=serial.Serial('$PORT',115200); s.dtr=False; s.rts=True; time.sleep(0.1); s.rts=False; s.close()" 2>/dev/null
fi
echo; echo "## Runtime (http://$HOST)"
for i in $(seq 1 20); do curl -s -m 1 -o /dev/null "http://$HOST/status" && break; sleep 1; done
echo "--- /status"; curl -s -m 3 "http://$HOST/status"; echo
echo "--- /mem";    curl -s -m 3 "http://$HOST/mem"; echo
} | tee "$OUT"
echo; echo "saved: $OUT"
