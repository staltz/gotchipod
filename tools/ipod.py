#!/usr/bin/env python3
USAGE = """Guarded wrapper around wInd3x for the bare-metal GotchiPod work.

Exists to make the dangerous commands impossible to run by accident. wInd3x's
`restore` rewrites NAND and `cfw` hands flash access to an arbitrary payload;
everything else is SRAM-only. This script refuses the dangerous ones outright
rather than relying on the operator remembering.

Usage:
  ./tools/ipod.py dfu            wait for DFU, patch it (haxdfu)
  ./tools/ipod.py selftest       upload the bring-up self-test
  ./tools/ipod.py run <file.dfu> upload a specific image
  ./tools/ipod.py status         report current mode
  ./tools/ipod.py recover        instructions for a wedged device
"""
import os
import re
import subprocess
import sys
import time

WIND3X = "/tmp/wInd3x/wind3x"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")

PIDS = {4643: "DFU", 4674: "WTF", 4706: "DISK"}
DFU_PID = 4643

FORBIDDEN = {
    "restore",
    "cfw",
}

def apple_pids():
    txt = subprocess.run(["ioreg", "-p", "IOUSB", "-w0", "-l"],
                         capture_output=True, text=True).stdout
    out = []
    for block in txt.split("+-o "):
        if '"idVendor" = 1452' in block:
            m = re.search(r'"idProduct" = (\d+)', block)
            if m:
                out.append(int(m.group(1)))
    return sorted(out)

def status():
    ps = apple_pids()
    if not ps:
        print("no Apple USB device present")
        return
    for p in ps:
        print(f"  {p} (0x{p:04x}) {PIDS.get(p, 'unknown')}")

def freeze_agent():
    subprocess.run(["pkill", "-STOP", "-f", "AMPDevicesAgent"],
                   capture_output=True)

def guard(cmd):
    if cmd in FORBIDDEN:
        sys.exit(
            f"refusing to run 'wInd3x {cmd}': it writes device flash.\n"
            "This wrapper is SRAM-only by design. See payload/README.md"
        )

def wind3x(*args, timeout=180):
    guard(args[0] if args else "")
    print(f"$ wind3x {' '.join(args)}", flush=True)
    r = subprocess.run([WIND3X, *args], capture_output=True, text=True,
                       timeout=timeout)
    sys.stdout.write(r.stdout)
    sys.stderr.write(r.stderr)
    return r.returncode

def wait_for_dfu(timeout=240.0):
    end = time.time() + timeout
    last = None
    last_freeze = 0.0
    while time.time() < end:
        if time.time() - last_freeze > 0.5:
            freeze_agent()
            last_freeze = time.time()
        cur = apple_pids()
        if cur != last:
            print(f"  {time.strftime('%H:%M:%S')} {cur}", flush=True)
            last = cur
        if DFU_PID in cur:
            return True
        time.sleep(0.05)
    return False

def cmd_dfu():
    if DFU_PID in apple_pids():
        print("already in DFU")
    else:
        print("waiting for DFU (put the device in DFU now)")
        if not wait_for_dfu():
            sys.exit("timed out waiting for DFU")
        print("DFU reached")
    return wind3x("haxdfu")

def cmd_selftest():
    path = os.path.join(BUILD, "selftest.dfu")
    if not os.path.exists(path):
        sys.exit(f"{path} missing; run tools/build_selftest.sh first")
    return wind3x("run", path, timeout=300)

def cmd_run(path):
    if not os.path.exists(path):
        sys.exit(f"{path} missing")
    return wind3x("run", path, timeout=300)

def cmd_recover():
    print("""
Recovering a wedged device
==========================

A failed payload replaces the code that services the clickwheel, so ordinary
button resets do nothing. The PMU still cuts power on a sustained hold:

  1. Unplug USB.
  2. Hold Menu + Center for 30+ seconds.
  3. Press any button to power on.
  4. If nothing happens, leave it unplugged until the battery drains.

Nothing is lost by doing this: the payload lives in SRAM, and the stock
firmware in NAND is never written.
""")

def main():
    if len(sys.argv) < 2:
        print(USAGE)
        return 1
    cmd = sys.argv[1]
    if cmd == "status":
        status()
        return 0
    if cmd == "dfu":
        return cmd_dfu()
    if cmd == "selftest":
        return cmd_selftest()
    if cmd == "run":
        if len(sys.argv) < 3:
            sys.exit("usage: ipod.py run <file.dfu>")
        return cmd_run(sys.argv[2])
    if cmd == "recover":
        cmd_recover()
        return 0
    print(USAGE)
    return 1

if __name__ == "__main__":
    sys.exit(main() or 0)
