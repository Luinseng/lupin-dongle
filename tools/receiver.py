#!/usr/bin/env python3
"""Lupin Dongle receiver: saves on this PC the files sent by the T-Dongle-S3.

Start it, then press BOOT on the dongle. Every file on the TF card is copied
into ./ricevuti/<date-time>/ keeping the folder structure.

    pip install pyserial
    python tools/receiver.py                  # finds the dongle by itself
    python tools/receiver.py --port COM7 --out D:/Lupin --once

Protocol: see main/xfer.h.
"""
import argparse
import binascii
import os
import struct
import sys
import time
import zlib
from datetime import datetime
from pathlib import Path

SYNC = b"\xa5\x5a"
HELLO, READY, BEGIN, FILE, DATA, END, ACK, DONE = range(1, 9)
MAX_PAYLOAD = 8192
IDLE_TIMEOUT_S = 10.0
ESPRESSIF_VID = 0x303A
WINDOWS_RESERVED = {"CON", "PRN", "AUX", "NUL"} | {f"COM{i}" for i in range(1, 10)} | {
    f"LPT{i}" for i in range(1, 10)}


def crc16(data):
    return binascii.crc_hqx(data, 0xFFFF)


def frame(ftype, payload=b""):
    head = bytes([ftype]) + struct.pack("<H", len(payload))
    return SYNC + head + payload + struct.pack("<H", crc16(head + payload))


def safe_relpath(rel):
    """Map a path sent by the dongle to a safe relative Path, or None.

    Rejects absolute paths and '.'/'..' parts so nothing is written outside
    the output folder; replaces characters Windows does not accept."""
    parts = []
    for part in rel.replace("\\", "/").split("/"):
        if part in ("", ".", ".."):
            return None
        part = "".join("_" if ord(c) < 32 or c in '<>:"|?*' else c for c in part)
        part = part.rstrip(" .") or "_"
        if part.split(".")[0].upper() in WINDOWS_RESERVED:
            part = "_" + part
        parts.append(part)
    return Path(*parts) if parts else None


class FrameReader:
    """Finds valid frames in a byte stream; garbage (boot messages) is skipped."""

    def __init__(self, port):
        self.port = port
        self.buf = bytearray()

    def _parse(self):
        while True:
            i = self.buf.find(SYNC)
            if i < 0:
                del self.buf[:max(0, len(self.buf) - 1)]
                return None
            del self.buf[:i]
            if len(self.buf) < 5:
                return None
            ftype = self.buf[2]
            n = self.buf[3] | (self.buf[4] << 8)
            if n > MAX_PAYLOAD:
                del self.buf[:1]
                continue
            if len(self.buf) < 7 + n:
                return None
            body = bytes(self.buf[2:5 + n])
            crc = self.buf[5 + n] | (self.buf[6 + n] << 8)
            if crc16(body) == crc:
                del self.buf[:7 + n]
                return ftype, body[3:]
            del self.buf[:1]

    def read(self, timeout):
        """Return (type, payload), or None after `timeout` seconds of silence."""
        deadline = time.monotonic() + timeout
        while True:
            f = self._parse()
            if f is not None:
                return f
            if time.monotonic() >= deadline:
                return None
            self.buf += self.port.read_some(65536)


class SerialPort:
    """pyserial adapter. RTS stays low: on the ESP32-S3 native USB port,
    raising RTS resets the chip. DTR is low by default; --dtr raises it."""

    def __init__(self, device, dtr=False):
        import serial
        self.ser = serial.Serial()
        self.ser.port = device
        self.ser.baudrate = 115200
        self.ser.timeout = 0.05
        self.ser.dtr = dtr
        self.ser.rts = False
        self.ser.open()

    def read_some(self, n):
        waiting = self.ser.in_waiting
        return self.ser.read(min(n, waiting) if waiting else 1)

    def write(self, data):
        self.ser.write(data)

    def close(self):
        self.ser.close()


def human_mb(n):
    return f"{n / 1048576:.1f}"


class Receiver:
    def __init__(self, port, out_root, log=print, show_progress=True):
        self.port = port
        self.reader = FrameReader(port)
        self.out_root = Path(out_root)
        self.log = log
        self.show_progress = show_progress

    def send(self, ftype, payload=b""):
        self.port.write(frame(ftype, payload))

    def wait_hello(self, timeout=None):
        while True:
            f = self.reader.read(1.0 if timeout is None else timeout)
            if f is None:
                if timeout is not None:
                    return False
                continue
            if f[0] == HELLO and f[1].startswith(b"LUPIN"):
                self.send(READY)
                return True

    def session(self, hello_timeout=None):
        """Handle one transfer. Returns the session folder, or None on failure."""
        if not self.wait_hello(hello_timeout):
            return None
        self.log("Dongle collegato, attendo i file...")
        while True:
            f = self.reader.read(IDLE_TIMEOUT_S)
            if f is None:
                self.log("Nessuna risposta dal dongle: sessione annullata.")
                return None
            if f[0] == HELLO:
                self.send(READY)
                continue
            if f[0] == BEGIN and len(f[1]) == 12:
                total_files, total_bytes = struct.unpack("<IQ", f[1])
                break
        out = self.out_root / datetime.now().strftime("%Y%m%d-%H%M%S")
        k = 1
        while out.exists():
            k += 1
            out = self.out_root / (datetime.now().strftime("%Y%m%d-%H%M%S") + f"-{k}")
        out.mkdir(parents=True)
        self.log(f"Ricevo {total_files} file ({human_mb(total_bytes)} MB) in {out}")
        return out if self._receive(out, total_files, total_bytes) else None

    def _receive(self, out, total_files, total_bytes):
        fh = tmp = dest = None
        size = got = crc = 0
        done_bytes = done_files = 0
        t0 = last = time.monotonic()
        name = ""
        try:
            while True:
                f = self.reader.read(IDLE_TIMEOUT_S)
                if f is None:
                    self.log("\nTrasferimento interrotto: il dongle non risponde.")
                    return False
                ftype, p = f
                if ftype == FILE and len(p) >= 8:
                    size = struct.unpack("<Q", p[:8])[0]
                    name = p[8:].decode("utf-8", "replace")
                    rel = safe_relpath(name)
                    if rel is None:
                        self.log(f"\nPercorso rifiutato: {name!r}")
                        self.send(ACK, b"\x01")
                        return False
                    dest = out / rel
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    tmp = dest.with_name(dest.name + ".part")
                    fh = open(tmp, "wb")
                    got = crc = 0
                elif ftype == DATA and fh is not None:
                    fh.write(p)
                    got += len(p)
                    done_bytes += len(p)
                    crc = zlib.crc32(p, crc)
                elif ftype == END and fh is not None and len(p) == 4:
                    fh.close()
                    fh = None
                    ok = got == size and crc == struct.unpack("<I", p)[0]
                    if ok:
                        os.replace(tmp, dest)
                        done_files += 1
                    else:
                        os.remove(tmp)
                    self.send(ACK, b"\x00" if ok else b"\x01")
                    if not ok:
                        self.log(f"\nFile corrotto, trasferimento fermato: {name}")
                        return False
                elif ftype == DONE:
                    self.send(ACK, b"\x00")
                    dt = max(time.monotonic() - t0, 1e-6)
                    self.log(f"\nCOMPLETE: {done_files}/{total_files} file, "
                             f"{human_mb(done_bytes)} MB in {dt:.1f} s "
                             f"({done_bytes / 1024 / dt:.0f} KB/s)")
                    return done_files == total_files
                elif ftype == HELLO:
                    self.send(READY)
                    self.log("\nIl dongle ha ricominciato: sessione annullata.")
                    return False
                now = time.monotonic()
                if self.show_progress and (now - last > 0.1 or ftype == DONE):
                    last = now
                    pct = done_bytes * 100 // total_bytes if total_bytes else 100
                    bar = "#" * (pct // 5) + "." * (20 - pct // 5)
                    line = (f"[{bar}] {pct:3d}%  {done_files}/{total_files}  "
                            f"{human_mb(done_bytes)}/{human_mb(total_bytes)} MB  {name[-40:]}")
                    sys.stdout.write("\r" + line[:110].ljust(110))
                    sys.stdout.flush()
        finally:
            if fh is not None:
                fh.close()
                os.remove(tmp)


def find_port():
    from serial.tools import list_ports
    for p in list_ports.comports():
        if p.vid == ESPRESSIF_VID:
            return p.device
    return None


def main():
    ap = argparse.ArgumentParser(description="Riceve i file dal Lupin Dongle (T-Dongle-S3).")
    ap.add_argument("--port", help="porta seriale, es. COM7 o /dev/ttyACM0 (default: automatica)")
    ap.add_argument("--out", default="ricevuti", help="cartella di destinazione (default: ./ricevuti)")
    ap.add_argument("--once", action="store_true", help="esci dopo un trasferimento")
    ap.add_argument("--dtr", action="store_true",
                    help="tieni alto il segnale DTR (prova se il dongle mostra RICEVITORE PC NON AVVIATO)")
    args = ap.parse_args()
    try:
        import serial  # noqa: F401
    except ImportError:
        sys.exit("Manca pyserial: esegui  pip install pyserial")

    print("Lupin Dongle receiver. Ctrl+C per uscire.")
    while True:
        device = args.port or find_port()
        if not device:
            print("In attesa del dongle (collegalo alla porta USB)...", end="\r")
            time.sleep(1)
            continue
        try:
            port = SerialPort(device, dtr=args.dtr)
        except Exception as e:  # port busy or unplugged
            print(f"Impossibile aprire {device}: {e}")
            time.sleep(2)
            continue
        print(f"Connesso a {device}. Premi BOOT sul dongle.          ")
        try:
            rx = Receiver(port, args.out)
            while True:
                result = rx.session()
                if args.once:
                    sys.exit(0 if result else 1)
                print("\nPronto per un altro trasferimento. Premi BOOT sul dongle.")
        except KeyboardInterrupt:
            print("\nUscita.")
            return
        except Exception as e:  # usually the dongle was unplugged
            print(f"\nConnessione persa ({e}). Riprovo...")
            time.sleep(1)
        finally:
            port.close()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nUscita.")
