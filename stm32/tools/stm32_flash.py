#!/usr/bin/env python3
"""Flash the Blue Pill over WiFi, through the T-SIMCam (no ST-LINK).

    python3 tools/stm32_flash.py                       # build output .pio/build/bluepill/firmware.bin, car at 192.168.0.200
    python3 tools/stm32_flash.py --host 192.168.4.1    # on the car's own WiFi (G7-Scout)
    python3 tools/stm32_flash.py --raw                 # recovery: the STM32 is already in its ROM loader (BOOT0 = 1)

How it works: the T-SIMCam (tsimcam/src/link.cpp) opens TCP port 2323. We send 'B' and it asks the STM32 to jump into
its built-in ROM serial loader (only accepted in Idle), then passes bytes straight through at 8E1. We speak ST's
USART bootloader protocol (AN3155): sync, get ID, erase, write, read back to verify, Go.
Lost bytes on the UART are handled: a failed block is retried, and if that is not enough the whole flash starts over
(up to 3 times). If it still fails, the Blue Pill stays in its ROM loader with no program running: just run this again
(it finds the loader already waiting). Last resort: the ST-LINK.
"""
import argparse, os, socket, sys, time

ACK, NACK = 0x79, 0x1F
VERIFY_BLOCK = 128
FLASH = 0x08000000
F103C6_PID = 0x412


class Loader:
    def __init__(self, host, port, raw):
        self.s = socket.create_connection((host, port), timeout=5)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.retries = 0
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

    def drain(self):
        self.s.settimeout(0.15)
        try:
            while self.s.recv(4096): pass
        except (socket.timeout, BlockingIOError):
            pass

    def retry(self, fn, what, tries=6):
        # A damaged byte on the UART (seen 2026-12-17: the loader answered NACK 0x1f) fails one block, not
        # the flash: drain what's left, wait for the loader to go back to waiting for a command, try again.
        for i in range(tries):
            try:
                return fn()
            except (RuntimeError, TimeoutError) as e:
                if i == tries - 1:
                    raise
                self.retries += 1
                print(f"\n  retry {what}: {e}", flush=True)
                self.resync()

    def resync(self):
        # Get the loader back to "waiting for a command". After a lost byte it can be one byte out of step (it
        # then refuses every 2-byte command), or still waiting for the rest of a write block.
        # Single 0x7F bytes until it answers: in step, two bytes make a bad command (NACK); out of step, one
        # completes the pair (NACK); a fresh loader takes the first as its baud-rate sync (ACK). Any answer
        # means it is back at the start of a command. A loader still inside a write block swallows up to 258
        # bytes, so after a few silent probes send a burst to finish that block, then probe again.
        self.drain()
        for burst in (False, True, True):
            if burst:
                self.s.sendall(b"\x7f" * 300)
                time.sleep(0.3)
                self.drain()
            for _ in range(6):
                self.s.sendall(b"\x7f")
                try:
                    b = self.read(1, 0.4)[0]
                except TimeoutError:
                    continue
                if b in (ACK, NACK):
                    self.drain()
                    return
        raise SystemExit("no answer from the STM32 ROM loader (is the car in Idle? wiring A9/A10/GND?)")

    def readmem(self, a, n):
        self.cmd(0x11, "READ")
        self.s.sendall(self.addr(a)); self.ack(what="read addr")
        self.s.sendall(bytes([n - 1, (n - 1) ^ 0xFF])); self.ack(what="read len")
        return self.read(n)

    def go(self, a):
        self.cmd(0x21, "GO")
        self.s.sendall(self.addr(a)); self.ack(what="go addr")


class VerifyError(Exception):
    pass


def flash_once(ld, img, cmds):
    ld.retry(lambda: ld.erase_all(cmds), "erase")
    print("erased")
    for off in range(0, len(img), 256):
        ld.retry(lambda: ld.write(FLASH + off, img[off:off + 256]), f"write 0x{FLASH + off:08x}", tries=2)
        print(f"\rwrite {off + min(256, len(img) - off):6}/{len(img)}", end="", flush=True)
    print()
    # Read back in 128-byte blocks (smaller bursts through the T-SIMCam's UART buffer).
    for off in range(0, len(img), VERIFY_BLOCK):
        n = min(VERIFY_BLOCK, len(img) - off)
        if ld.retry(lambda: ld.readmem(FLASH + off, n), f"read 0x{FLASH + off:08x}") != img[off:off + n]:
            raise VerifyError(f"verify failed at 0x{FLASH + off:08x}")
        print(f"\rverify {off + n:6}/{len(img)}", end="", flush=True)
    print()
    ld.retry(lambda: ld.go(FLASH), "go")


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
    ld.resync()
    ver, cmds = ld.get()
    pid = ld.pid()
    print(f"ROM loader v{ver >> 4}.{ver & 15}, chip ID 0x{pid:03x}")
    if pid != F103C6_PID:
        raise SystemExit(f"unexpected chip ID 0x{pid:03x} (expected 0x{F103C6_PID:03x}); not flashing")
    if len(img) > 32 * 1024:
        raise SystemExit("image larger than 32 KB")

    # Bytes still get lost now and then on the UART (about one per few KB, 2026-12-17). Single blocks are
    # retried; if that is not enough, start over from the erase. Up to 3 full attempts.
    for attempt in range(1, 4):
        try:
            flash_once(ld, img, cmds)
            break
        except (RuntimeError, TimeoutError, VerifyError) as e:
            if attempt == 3:
                raise
            print(f"\n  attempt {attempt} failed ({e}); starting over from the erase", flush=True)
            ld.retries += 1
            ld.resync()
    print(f"done in {time.time() - t0:.1f} s ({ld.retries} retries), new firmware started")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, TimeoutError, ConnectionError, OSError) as e:
        sys.exit(f"FAILED: {e}")
