#!/usr/bin/env python3
"""End-to-end test of the file transfer without hardware.

The dongle side is the real firmware code (main/xfer.c built for the PC as
tools/host/host_xfer); the PC side is tools/receiver.py. They talk through
pipes instead of USB.

    python tools/test_xfer.py        exit code 0 = all tests passed
"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import receiver as rx  # noqa: E402

EXE = HERE / "host" / ("host_xfer.exe" if os.name == "nt" else "host_xfer")
failures = []


def check(cond, msg):
    print(("  ok   " if cond else "  FAIL ") + msg)
    if not cond:
        failures.append(msg)


class PipePort:
    def __init__(self, proc):
        self.proc = proc
        self.buf = bytearray()
        self.cv = threading.Condition()
        threading.Thread(target=self._pump, daemon=True).start()

    def _pump(self):
        while True:
            b = self.proc.stdout.read1(65536)
            if not b:
                return
            with self.cv:
                self.buf += b
                self.cv.notify()

    def read_some(self, n):
        with self.cv:
            if not self.buf:
                self.cv.wait(0.05)
            out = bytes(self.buf[:n])
            del self.buf[:n]
            return out

    def write(self, data):
        try:
            self.proc.stdin.write(data)
            self.proc.stdin.flush()
        except OSError:
            pass


class FakePort:
    def __init__(self, data):
        self.data = bytearray(data)
        self.sent = bytearray()

    def read_some(self, n):
        out = bytes(self.data[:n])
        del self.data[:n]
        if not out:
            time.sleep(0.01)
        return out

    def write(self, data):
        self.sent += data


def make_tree(root):
    rnd = random.Random(7)
    files = {
        "a.txt": b"Arsene Lupin\n",
        "vuoto.bin": b"",
        "chunk_esatto.bin": bytes(rnd.getrandbits(8) for _ in range(4096)),
        "chunk_piu_uno.bin": bytes(rnd.getrandbits(8) for _ in range(4097)),
        "grande.bin": os.urandom(300 * 1024 + 17),
        "sub/dir/profondo.dat": os.urandom(12345),
        "nome con spazi.txt": b"spazi ok",
    }
    skipped = [".nascosto", "System Volume Information/x.bin", "sub/.cache/y.bin"]
    for rel, data in list(files.items()) + [(s, b"skip") for s in skipped]:
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    return files


def run_host(root, answer=True, out=None):
    proc = subprocess.Popen([str(EXE), str(root)], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    session = None
    if answer:
        r = rx.Receiver(PipePort(proc), out, log=lambda *a: None, show_progress=False)
        session = r.session(hello_timeout=5)
    try:
        rc = proc.wait(timeout=15)
    finally:
        if proc.poll() is None:
            proc.kill()
    return rc, session


def test_full_transfer(tmp):
    print("full transfer, host_xfer (firmware code) -> receiver.py")
    src, out = tmp / "card", tmp / "pc"
    src.mkdir()
    files = make_tree(src)
    t0 = time.monotonic()
    rc, session = run_host(src, out=out)
    check(rc == 0, f"dongle reports success (rc={rc}, {time.monotonic() - t0:.2f} s)")
    check(session is not None, "receiver reports COMPLETE")
    if session is None:
        return
    got = {p.relative_to(session).as_posix(): p.read_bytes()
           for p in session.rglob("*") if p.is_file()}
    check(set(got) == set(files), f"same file list ({len(got)} files, hidden/system skipped)")
    check(all(got.get(k) == v for k, v in files.items()), "every file identical byte for byte")


def test_no_pc(tmp):
    print("receiver not running")
    src = tmp / "card2"
    src.mkdir()
    (src / "f.txt").write_bytes(b"x")
    t0 = time.monotonic()
    rc, _ = run_host(src, answer=False)
    check(rc == 3, f"dongle reports NO_PC (rc={rc}) after {time.monotonic() - t0:.1f} s")


def test_empty(tmp):
    print("empty card")
    src = tmp / "card3"
    src.mkdir()
    (src / ".solo_nascosto").write_bytes(b"x")
    rc, _ = run_host(src, answer=False)
    check(rc == 2, f"dongle reports EMPTY (rc={rc})")


def test_receiver_rules(tmp):
    print("receiver safety and robustness")
    check(rx.safe_relpath("../evil.txt") is None, "rejects ../")
    check(rx.safe_relpath("a/../../b") is None, "rejects nested ..")
    check(rx.safe_relpath("/etc/passwd") is None, "rejects absolute path")
    check(rx.safe_relpath("C:/x.txt").as_posix() == "C_/x.txt", "neutralises drive letter")
    check(rx.safe_relpath("con.txt").as_posix() == "_con.txt", "renames Windows reserved name")
    check(rx.safe_relpath("foto/ok.jpg").as_posix() == "foto/ok.jpg", "keeps normal path")

    data = b"collana della regina"
    stream = (b"ESP-ROM:esp32s3-20210327\r\nrst:0x1 (POWERON),boot:0x2b\r\n"
              + rx.frame(rx.HELLO, b"LUPIN1")
              + rx.frame(rx.BEGIN, struct.pack("<IQ", 1, len(data)))
              + rx.frame(rx.FILE, struct.pack("<Q", len(data)) + b"x/y.txt")
              + rx.frame(rx.DATA, data))
    good = FakePort(stream + rx.frame(rx.END, struct.pack("<I", zlib.crc32(data)))
                    + rx.frame(rx.DONE))
    session = rx.Receiver(good, tmp / "pc2", log=lambda *a: None, show_progress=False).session(2)
    check(session is not None and (session / "x" / "y.txt").read_bytes() == data,
          "boot noise before HELLO is ignored")
    check(good.sent.endswith(rx.frame(rx.ACK, b"\x00")), "receiver ACKs DONE")

    bad = FakePort(stream + rx.frame(rx.END, struct.pack("<I", zlib.crc32(data) ^ 1)))
    session = rx.Receiver(bad, tmp / "pc3", log=lambda *a: None, show_progress=False).session(2)
    check(session is None, "corrupted file stops the session")
    check(bad.sent.endswith(rx.frame(rx.ACK, b"\x01")), "receiver sends error ACK")
    check(not any((tmp / "pc3").rglob("*.txt*")), "no partial file left on disk")


def main():
    if not EXE.exists():
        sys.exit(f"Build {EXE} first (see README).")
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        test_full_transfer(tmp)
        test_no_pc(tmp)
        test_empty(tmp)
        test_receiver_rules(tmp)
    print(f"\n{'ALL PASSED' if not failures else f'{len(failures)} FAILED'}")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
