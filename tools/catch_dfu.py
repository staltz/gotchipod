#!/usr/bin/env python3
import subprocess
import time
import sys

WIND3X = "/tmp/wInd3x/wind3x"
DFU_PID = 4643

def apple_pids():
    txt = subprocess.run(["ioreg", "-p", "IOUSB", "-w0", "-l"],
                         capture_output=True, text=True).stdout
    out = []
    for block in txt.split("+-o "):
        if '"idVendor" = 1452' in block:
            import re
            m = re.search(r'"idProduct" = (\d+)', block)
            if m:
                out.append(int(m.group(1)))
    return sorted(out)

def kill_agent():
    subprocess.run(["pkill", "-f", "AMPDevicesAgent"],
                   capture_output=True)

def main():
    timeout = float(sys.argv[1]) if len(sys.argv) > 1 else 180.0
    end = time.time() + timeout
    last = None
    last_kill = 0.0

    print(f"watching for DFU (0x{DFU_PID:04x}) for {timeout:.0f}s", flush=True)
    while time.time() < end:
        if time.time() - last_kill > 1.0:
            kill_agent()
            last_kill = time.time()

        cur = apple_pids()
        if cur != last:
            print(f"  {time.strftime('%H:%M:%S')} pids={cur}", flush=True)
            last = cur

        if DFU_PID in cur:
            print(f">>> DFU at {time.strftime('%H:%M:%S')} -- running haxdfu now",
                  flush=True)
            r = subprocess.run([WIND3X, "haxdfu"],
                               capture_output=True, text=True, timeout=120)
            print(r.stdout)
            print(r.stderr, file=sys.stderr)
            print(f"haxdfu exit={r.returncode}", flush=True)
            return 0 if r.returncode == 0 else 1

        time.sleep(0.05)

    print("timed out without seeing DFU", flush=True)
    return 2

if __name__ == "__main__":
    sys.exit(main())
