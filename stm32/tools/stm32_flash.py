#!/usr/bin/env python3
"""Flash the Blue Pill over WiFi, through the T-SIMCam (no ST-LINK).

    python3 tools/stm32_flash.py                       # build output .pio/build/bluepill/firmware.bin, car at 192.168.0.200
    python3 tools/stm32_flash.py --host 192.168.4.1    # on the car's own WiFi (G7-Scout)
    python3 tools/stm32_flash.py --raw                 # recovery: the STM32 is already in its ROM loader (BOOT0 = 1)

How it works: the T-SIMCam (tsimcam/src/link.cpp) opens TCP port 2323. We send 'B' and it asks the STM32 to jump into
its built-in ROM serial loader (only accepted in Idle), then passes bytes straight through at 8E1. We speak ST's
USART bootloader protocol (AN3155): sync, get ID, erase, write, read back to verify, Go.
If anything fails after the erase, the Blue Pill has no program: run this again with --raw after setting BOOT0 to 1
and power-cycling it (then BOOT0 back to 0), or flash with the ST-LINK.
"""
import argparse, os, socket, sys, time

ACK, NACK = 0x79, 0x1F
FLASH = 0x08000000
F103C6_PID = 0x412


class Loader:
    def __init__(self, host, port, raw):
        self.s = socket.create_connection((host, port), timeout=5)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.s.sendall(b"R" if raw else b"B")
        if self.read(1, 5) != b"K":
            raise SystemExit("T-SIMCam did not open the bridge")

    def read(self, n, timeout=2.0):
        self.s.settimeout(timeout)
        out = b""
        end = time.time() + timeout
        while len(out) < n:
            if time.time() > end:
                raise TimeoutError(f"wanted {n} bytes, got {len(out)}")
            try:
                chunk = self.s.recv(n - len(out))
            except socket.timeout:
                continue
            if not chunk:
                raise ConnectionError("bridge closed")
            out += chunk
        return out

    def ack(self, timeout=2.0, what=""):
        b = self.read(1, timeout)[0]
        if b != ACK:
            raise RuntimeError(f"{what}: got 0x{b:02x} instead of ACK")

    def cmd(self, c, what):
        self.s.sendall(bytes([c, c ^ 0xFF]))
        self.ack(what=what)

    def sync(self):
        for _ in range(10):
            self.s.sendall(b"\x7f")
            try:
                b = self.read(1, 0.5)[0]
            except TimeoutError:
                continue
            if b in (ACK, NACK):          # NACK: already synced from an earlier attempt
                return
        raise SystemExit("no answer from the STM32 ROM loader (is the car in Idle? wiring A9/A10/GND?)")

    @staticmethod
    def addr(a):
        b = a.to_bytes(4, "big")
        return b + bytes([b[0] ^ b[1] ^ b[2] ^ b[3]])

    def get(self):
        self.cmd(0x00, "GET")
        n = self.read(1)[0]
        data = self.read(n + 1)
        self.ack(what="GET end")
        return data[0], set(data[1:])

    def pid(self):
        self.cmd(0x02, "GET ID")
        n = self.read(1)[0]
        d = self.read(n + 1)
        self.ack(what="GET ID end")
        return int.from_bytes(d, "big")

    def erase_all(self, cmds):
        if 0x44 in cmds:                   # extended erase
            self.cmd(0x44, "EXT ERASE")
            self.s.sendall(b"\xff\xff\x00")
        else:
            self.cmd(0x43, "ERASE")
            self.s.sendall(b"\xff\x00")
        self.ack(timeout=10, what="erase")

    def write(self, a, data):
        self.cmd(0x31, "WRITE")
        self.s.sendall(self.addr(a)); self.ack(what="write addr")
        n = len(data) - 1
        x = n
        for b in data: x ^= b
        self.s.sendall(bytes([n]) + data + bytes([x]))
        self.ack(timeout=3, what=f"write 0x{a:08x}")

    def readmem(self, a, n):
        self.cmd(0x11, "READ")
        self.s.sendall(self.addr(a)); self.ack(what="read addr")
        self.s.sendall(bytes([n - 1, (n - 1) ^ 0xFF])); self.ack(what="read len")
        return self.read(n)

    def go(self, a):
        self.cmd(0x21, "GO")
        self.s.sendall(self.addr(a)); self.ack(what="go addr")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("bin", nargs="?", default=os.path.join(here, "..", ".pio", "build", "bluepill", "firmware.bin"))
    ap.add_argument("--host", default="192.168.0.200")
    ap.add_argument("--port", type=int, default=2323)
    ap.add_argument("--raw", action="store_true", help="STM32 already in the ROM loader (BOOT0 = 1)")
    a = ap.parse_args()

    img = open(a.bin, "rb").read()
    img += b"\xff" * (-len(img) % 4)
    print(f"{a.bin}: {len(img)} bytes")
    t0 = time.time()
    ld = Loader(a.host, a.port, a.raw)
    ld.sync()
    ver, cmds = ld.get()
    pid = ld.pid()
    print(f"ROM loader v{ver >> 4}.{ver & 15}, chip ID 0x{pid:03x}")
    if pid != F103C6_PID:
        raise SystemExit(f"unexpected chip ID 0x{pid:03x} (expected 0x{F103C6_PID:03x}); not flashing")
    if len(img) > 32 * 1024:
        raise SystemExit("image larger than 32 KB")

    ld.erase_all(cmds)
    print("erased")
    for off in range(0, len(img), 256):
        ld.write(FLASH + off, img[off:off + 256])
        print(f"\rwrite {off + min(256, len(img) - off):6}/{len(img)}", end="", flush=True)
    print()
    for off in range(0, len(img), 256):
        n = min(256, len(img) - off)
        if ld.readmem(FLASH + off, n) != img[off:off + n]:
            raise SystemExit(f"VERIFY FAILED at 0x{FLASH + off:08x}")
        print(f"\rverify {off + n:6}/{len(img)}", end="", flush=True)
    print()
    ld.go(FLASH)
    print(f"done in {time.time() - t0:.1f} s, new firmware started")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, ConnectionError, OSError) as e:
        sys.exit(f"FAILED: {e}")
