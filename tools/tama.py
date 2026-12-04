#!/usr/bin/env python3
USAGE = """tama.py: drive and inspect GotchiPod OS over the USB debug link (or the simulator's pseudo-terminal).

Python standard library only. The device shows up on the Mac as /dev/cu.usbmodem* (a CDC-ACM serial
port, no driver needed); the simulator prints a path with `build/tama_sim --serve`.

  tools/tama.py ping                     is it there? (prints the build)
  tools/tama.py about                    the Developer screen's text
  tools/tama.py state                    the game state line
  tools/tama.py perf                     frame time statistics, USB cost, heap
  tools/tama.py log [-f] [N]             the firmware log ring (-f: keep following; N: start at line N)
  tools/tama.py press center|menu|play|prev|next
  tools/tama.py hold KEY MS
  tools/tama.py wheel N                  N detents (negative = anticlockwise)
  tools/tama.py shot out.png             what the panel shows (also .ppm); reports the transfer time
  tools/tama.py run build/os/rockbox.ipod   upload a build into RAM and start it (writes no flash)
  tools/tama.py script file.txt          run a simulator script file (wait = real time on the device)
  tools/tama.py repl                     type commands by hand
  tools/tama.py cmd "raw command"        any command of the language (see docs/FIRMWARE-PORT.md)
  tools/tama.py peek ADDR LEN [file]     read-only RAM dump (hexdump, or a file)
  tools/tama.py crash | reboot | usb

  --port PATH   the serial port (default $TAMA_PORT, else the only /dev/cu.usbmodem*)
  --timeout S   how long to wait for an answer (default 10; wait and hold add their own time)
"""
import argparse
import binascii
import glob
import os
import select
import struct
import sys
import termios
import time
import zlib

MAX_IMAGE = 8 * 1024 * 1024

class LinkError(Exception):
    pass

def rgb565_to_rgb(data, w=320, h=240):
    n = w * h
    if len(data) < n * 2:
        raise LinkError("short frame: %d bytes" % len(data))
    out = bytearray(n * 3)
    t5 = [v * 255 // 31 for v in range(32)]
    t6 = [v * 255 // 63 for v in range(64)]
    o = 0
    for i in range(0, n * 2, 2):
        c = data[i] | (data[i + 1] << 8)
        out[o] = t5[c >> 11]
        out[o + 1] = t6[(c >> 5) & 63]
        out[o + 2] = t5[c & 31]
        o += 3
    return bytes(out)

def write_png(path, rgb, w=320, h=240):
    def chunk(tag, body):
        c = struct.pack(">I", len(body)) + tag + body
        return c + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) \
        + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)

def save_frame(path, data):
    rgb = rgb565_to_rgb(data)
    if path.lower().endswith(".ppm"):
        with open(path, "wb") as f:
            f.write(b"P6\n320 240\n255\n" + rgb)
    else:
        write_png(path, rgb)

def find_port():
    ports = sorted(glob.glob("/dev/cu.usbmodem*"))
    if not ports:
        raise LinkError("no /dev/cu.usbmodem* port: is the iPod running a TAMA_USB=1 build and connected? "
                        "(or pass --port, e.g. the path printed by `build/tama_sim --serve`)")
    if len(ports) > 1:
        raise LinkError("several ports (%s): pass --port" % ", ".join(ports))
    return ports[0]

class Link:
    def __init__(self, port=None, timeout=10.0):
        self.port = port or os.environ.get("TAMA_PORT") or find_port()
        self.timeout = timeout
        self.fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            attrs = termios.tcgetattr(self.fd)
            iflag, oflag, cflag, lflag, ispeed, ospeed, cc = attrs
            iflag = 0
            oflag = 0
            lflag = 0
            cflag = (cflag & ~(termios.CSIZE | termios.PARENB | termios.CSTOPB)) | termios.CS8 | termios.CREAD | termios.CLOCAL
            cc[termios.VMIN] = 0
            cc[termios.VTIME] = 0
            termios.tcsetattr(self.fd, termios.TCSANOW, [iflag, oflag, cflag, lflag, ispeed, ospeed, cc])
        except termios.error:
            pass
        self.buf = bytearray()
        end = time.time() + 1.0
        while time.time() < end and self._read_some(0.05):
            pass
        self.buf.clear()

    def close(self):
        try:
            os.close(self.fd)
        except OSError:
            pass

    def _read_some(self, timeout):
        r, _, _ = select.select([self.fd], [], [], timeout)
        if not r:
            return False
        try:
            d = os.read(self.fd, 65536)
        except BlockingIOError:
            return False
        except OSError as e:
            raise LinkError("port error: %s" % e)
        if not d:
            raise LinkError("port closed")
        self.buf += d
        return True

    def _write(self, data, timeout=10.0):
        data = memoryview(data)
        end = time.time() + timeout
        while len(data):
            try:
                n = os.write(self.fd, data[:4096])
                data = data[n:]
            except BlockingIOError:
                if time.time() > end:
                    raise LinkError("write timed out")
                select.select([], [self.fd], [], 0.1)
            except OSError as e:
                raise LinkError("port error: %s" % e)

    def _readline(self, deadline):
        while True:
            i = self.buf.find(b"\n")
            if i >= 0:
                line = bytes(self.buf[:i]).rstrip(b"\r").decode("utf-8", "replace")
                del self.buf[:i + 1]
                return line
            left = deadline - time.time()
            if left <= 0:
                raise LinkError("timed out waiting for the device")
            self._read_some(min(left, 0.2))

    def _readbytes(self, n, deadline):
        while len(self.buf) < n:
            left = deadline - time.time()
            if left <= 0:
                raise LinkError("timed out in a binary block (%d of %d bytes)" % (len(self.buf), n))
            self._read_some(min(left, 0.2))
        d = bytes(self.buf[:n])
        del self.buf[:n]
        return d

    def drain_input(self):
        while self._read_some(0.05):
            pass
        self.buf.clear()

    def command(self, line, timeout=None, echo=None):
        t = self.timeout if timeout is None else timeout
        self._write(line.encode() + b"\n")
        deadline = time.time() + t
        lines, blobs = [], []
        while True:
            l = self._readline(deadline)
            if l.startswith(".BIN "):
                parts = l.split()
                n = int(parts[2])
                blobs.append((parts[1], self._readbytes(n, deadline + 5 + n / 1e6)))
                continue
            if l == ".OK":
                return lines, blobs, None
            if l.endswith(".OK"):
                lines.append(l[:-3])
                if echo:
                    echo(l[:-3])
                return lines, blobs, None
            if l.startswith(".ERR"):
                return lines, blobs, l[4:].strip() or "error"
            if l == ".READY":
                lines.append(l)
                return lines, blobs, None
            lines.append(l)
            if echo:
                echo(l)

    def handshake(self):
        self._write(b"\n")
        for _ in range(3):
            try:
                self.drain_input()
                lines, _, err = self.command("ping", timeout=3)
                if "pong" in lines:
                    return
            except LinkError:
                pass
        raise LinkError("no answer to ping on %s" % self.port)

def extra_time(line):
    p = line.split()
    try:
        if p and p[0] == "wait":
            return int(p[1]) / 1000.0
        if p and p[0] == "hold" and len(p) >= 3 and p[1] not in ("on", "off"):
            return int(p[2]) / 1000.0
        if p and p[0] == "wheel":
            return abs(int(p[1])) * 0.04
    except (ValueError, IndexError):
        pass
    return 0

def run_line(link, line, quiet=False, timeout=None):
    line = line.strip()
    if not line or line.startswith("#"):
        return True
    p = line.split()
    t = (timeout or link.timeout) + extra_time(line)
    t0 = time.time()
    lines, blobs, err = link.command(line, timeout=t, echo=None if quiet else lambda s: print(s, flush=True))
    for kind, data in blobs:
        if kind == "shot":
            dest = p[1] if len(p) > 1 and p[0] in ("shot", "roomshot", "pcamshot") else "shot.png"
            save_frame(dest, data)
            if not quiet:
                dt = time.time() - t0
                print("saved %s (%d bytes in %.0f ms, %.1f MB/s)" % (dest, len(data), dt * 1000, len(data) / max(dt, 1e-6) / 1e6), flush=True)
    if err:
        print("error: " + err, file=sys.stderr)
        return False
    return True

def hexdump(addr, data):
    out = []
    for i in range(0, len(data), 16):
        c = data[i:i + 16]
        out.append("%08x  %-47s  %s" % (addr + i, " ".join("%02x" % b for b in c), "".join(chr(b) if 32 <= b < 127 else "." for b in c)))
    return "\n".join(out)

def cmd_run(args, link):
    img = open(args.image, "rb").read()
    if len(img) < 16 or img[4:8] != b"nn3g":
        raise LinkError("%s is not a rockbox.ipod image for the nano 3G (no 'nn3g' header)" % args.image)
    body = img[8:]
    csum = (117 + sum(body)) & 0xFFFFFFFF
    if struct.unpack(">I", img[:4])[0] != csum:
        raise LinkError("the image's own checksum is wrong")
    if len(body) > MAX_IMAGE:
        raise LinkError("image over the bootloader's 8 MiB limit")
    crc = zlib.crc32(body) & 0xFFFFFFFF
    print("image: %d bytes, crc %08x" % (len(body), crc))
    lines, _, err = link.command("run %d 0x%08x" % (len(body), crc), timeout=15)
    if err:
        raise LinkError("device refused: %s" % err)
    if ".READY" not in lines:
        raise LinkError("device did not say READY: %s" % lines)
    t0 = time.time()
    sent = 0
    mv = memoryview(body)
    while sent < len(body):
        n = os.write(link.fd, mv[sent:sent + 16384]) if select.select([], [link.fd], [], 5)[1] else 0
        sent += n
        if n == 0 and time.time() - t0 > 120:
            raise LinkError("upload stalled")
    dt = time.time() - t0
    print("uploaded %d bytes in %.2f s (%.2f MB/s)" % (len(body), dt, len(body) / dt / 1e6))
    deadline = time.time() + 60
    try:
        while True:
            l = link._readline(deadline)
            if l.startswith(".ERR"):
                raise LinkError("device: " + l[4:].strip())
            if l == ".OK":
                break
            if l.endswith(".OK"):
                print(l[:-3])
                break
            print(l)
    except LinkError as e:
        if "port" not in str(e) and "closed" not in str(e):
            raise
    print("the device is restarting into the new build (RAM only; nothing was written to flash)")
    if args.no_wait:
        return
    link.close()
    deadline = time.time() + 60
    time.sleep(1.5)
    while time.time() < deadline:
        try:
            l2 = Link(args.port, args.timeout)
            l2.handshake()
            lines, _, _ = l2.command("version", timeout=5)
            print("back: " + " ".join(lines))
            l2.close()
            return
        except (LinkError, OSError):
            time.sleep(1)
    raise LinkError("the device did not come back within 60 s (hold MENU+SELECT to reboot it)")

def main():
    ap = argparse.ArgumentParser(description=USAGE, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--timeout", type=float, default=10.0)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for n in ("ping", "about", "state", "perf", "crash", "reboot", "usb", "version"):
        sub.add_parser(n)
    s = sub.add_parser("log"); s.add_argument("-f", action="store_true"); s.add_argument("since", nargs="?", type=int, default=0)
    s = sub.add_parser("press"); s.add_argument("key")
    s = sub.add_parser("hold"); s.add_argument("key"); s.add_argument("ms", type=int)
    s = sub.add_parser("wheel"); s.add_argument("n", type=int)
    s = sub.add_parser("shot"); s.add_argument("out")
    s = sub.add_parser("run"); s.add_argument("image"); s.add_argument("--no-wait", action="store_true")
    s = sub.add_parser("script"); s.add_argument("file")
    sub.add_parser("repl")
    s = sub.add_parser("cmd"); s.add_argument("raw", nargs="+")
    s = sub.add_parser("peek"); s.add_argument("addr"); s.add_argument("len"); s.add_argument("out", nargs="?")
    args = ap.parse_args()

    try:
        link = Link(args.port, args.timeout)
        link.handshake()
        c = args.cmd
        ok = True
        if c in ("ping", "version"):
            ok = run_line(link, "version")
        elif c in ("about", "state", "perf", "crash", "reboot", "usb"):
            ok = run_line(link, c)
        elif c == "log":
            since = args.since
            while True:
                lines, _, err = link.command("log %d" % since)
                for l in lines:
                    if l.startswith("#next "):
                        since = int(l.split()[1])
                    else:
                        print(l, flush=True)
                if not args.f:
                    break
                time.sleep(0.3)
        elif c == "press":
            ok = run_line(link, "press " + args.key)
        elif c == "hold":
            ok = run_line(link, "hold %s %d" % (args.key, args.ms))
        elif c == "wheel":
            ok = run_line(link, "wheel %d" % args.n)
        elif c == "shot":
            ok = run_line(link, "shot " + args.out)
        elif c == "run":
            cmd_run(args, link)
        elif c == "script":
            for ln in open(args.file):
                if not run_line(link, ln):
                    ok = False
        elif c == "repl":
            print("connected to %s; type commands, ctrl-D to leave" % link.port)
            while True:
                try:
                    ln = input("tama> ")
                except EOFError:
                    break
                try:
                    run_line(link, ln)
                except LinkError as e:
                    print("link: %s" % e)
        elif c == "cmd":
            ok = run_line(link, " ".join(args.raw))
        elif c == "peek":
            addr = int(args.addr, 0)
            lines, blobs, err = link.command("peekraw 0x%x %s" % (addr, args.len))
            if err:
                print("error: " + err, file=sys.stderr)
                return 1
            data = blobs[0][1]
            if args.out:
                open(args.out, "wb").write(data)
                print("wrote %d bytes to %s" % (len(data), args.out))
            else:
                print(hexdump(addr, data))
        link.close()
        return 0 if ok else 1
    except (LinkError, OSError) as e:
        print("tama.py: %s" % e, file=sys.stderr)
        return 2

if __name__ == "__main__":
    sys.exit(main())
