#!/usr/bin/env python3
from __future__ import annotations

import argparse
import glob
import hashlib
import json
import os
import platform
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass, field
from typing import Any, Callable, Dict, List, Optional

try:
    import fcntl
except ImportError:
    fcntl = None

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import models as M

VERSION = "1.0"
ROOT = os.path.dirname(os.path.dirname(HERE))

EXIT_OK, EXIT_ERROR, EXIT_HOST, EXIT_DEVICE, EXIT_NO = 0, 1, 2, 3, 4

GAME_FILES = ("TAMAART.BIN", "rockbox.ipod")
SAVE_NAME = "TAMASAVE.BIN"
SAVE_MAGIC = b"TAMASAVEFILE-V1\nWRITE=ON\n"
SAVE_SIZE = 16384
MARKER_DIR = ".gotchipod"
MARKER_NAME = "install.json"
TMP_PREFIX = ".gotchipod-tmp-"
MAX_IMAGE = 8 * 1024 * 1024
DISABLED_SUFFIX = ".gotchipod-disabled"

WAIT_DISK_SECONDS = 120
WAIT_DFU_SECONDS = 120
WAIT_GAME_SECONDS = 60

DISK_MODE_HOWTO = (
    "  - Plug the iPod into this Mac with its USB cable. If it is running Apple's software it shows up\n"
    "    by itself.\n"
    "  - If GotchiPod is running: first save your pet by switching the game off (hold Play/Pause\n"
    "    for 2.5 seconds, or Settings > Power off). A forced restart skips that save, and the game\n"
    "    saves at most every 10 minutes while it runs.\n"
    "  - Then hold MENU and the centre button until the iPod restarts, and immediately hold the centre\n"
    "    button and PLAY until the disk mode screen appears. (Holding MENU at start-up boots Apple's\n"
    "    software instead.)")
DFU_HOWTO = ("Hold MENU and the centre button. Keep holding through the Apple logo until the screen goes\n"
             "black (about 12 seconds), then let go.")

class InstallError(Exception):

    def __init__(self, message: str, code: int = EXIT_ERROR):
        super().__init__(message)
        self.message = message
        self.code = code

class Finished(InstallError):

    def __init__(self) -> None:
        super().__init__("", EXIT_OK)

def say(text: str = "") -> None:
    print(text, flush=True)

def step(n: int, total: int, text: str) -> None:
    say("")
    say("[%d/%d] %s" % (n, total, text))

def fmt_size(n: int) -> str:
    return "%.1f MB" % (n / 1048576.0) if n >= 1048576 else "%d bytes" % n

def now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%S%z")

F_NOCACHE = 48
F_FULLFSYNC = 51

def _nocache(fileno: int) -> None:
    if fcntl is not None and sys.platform == "darwin":
        try:
            fcntl.fcntl(fileno, F_NOCACHE, 1)
        except OSError:
            pass

def _full_sync(fileno: int) -> None:
    try:
        if fcntl is not None and sys.platform == "darwin":
            fcntl.fcntl(fileno, F_FULLFSYNC)
        else:
            os.fsync(fileno)
    except OSError:
        os.fsync(fileno)

def sha256_file(path: str, nocache: bool = False) -> str:
    h = hashlib.sha256()
    with open(path, "rb", buffering=0) as f:
        if nocache:
            _nocache(f.fileno())
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()

def find_ci(directory: str, name: str) -> Optional[str]:
    try:
        for entry in os.listdir(directory):
            if entry.lower() == name.lower():
                return entry
    except OSError:
        pass
    return None

@dataclass
class UsbDevice:
    product_id: int
    name: str = ""
    mount_points: List[str] = field(default_factory=list)
    file_system: str = ""

def _parse_id(value: Any) -> Optional[int]:
    if isinstance(value, int):
        return value
    if isinstance(value, str):
        m = re.match(r"\s*(0x[0-9a-fA-F]+|\d+)", value)
        if m:
            return int(m.group(1), 0)
    return None

def _is_apple(vendor: Any) -> bool:
    if isinstance(vendor, str):
        return "apple" in vendor.lower() or "05ac" in vendor.lower()
    return vendor == M.APPLE_VENDOR_ID

def _mounts_below(node: Any, own: Any, out: List[Dict[str, str]]) -> None:
    if isinstance(node, dict):
        if node is not own and ("product_id" in node or "USBDeviceKeyProductID" in node):
            return
        if node.get("mount_point"):
            out.append({"mount_point": node["mount_point"], "file_system": str(node.get("file_system", ""))})
        for v in node.values():
            _mounts_below(v, own, out)
    elif isinstance(node, list):
        for v in node:
            _mounts_below(v, own, out)

def parse_usb_profile(data: Any) -> List[UsbDevice]:
    found: List[UsbDevice] = []

    def walk(node: Any) -> None:
        if isinstance(node, list):
            for v in node:
                walk(v)
        elif isinstance(node, dict):
            pid = _parse_id(node.get("product_id", node.get("USBDeviceKeyProductID")))
            vendor = node.get("vendor_id", node.get("USBDeviceKeyVendorID"))
            if pid is not None and _is_apple(vendor):
                mounts: List[Dict[str, str]] = []
                _mounts_below(node, node, mounts)
                found.append(UsbDevice(pid, str(node.get("_name", "")),
                                       [m["mount_point"] for m in mounts],
                                       next((m["file_system"] for m in mounts if m["file_system"]), "")))
            for v in node.values():
                if isinstance(v, (list, dict)):
                    walk(v)

    walk(data)
    return found

class Host:

    name = "macOS"

    def __init__(self, allow_send: bool = True):
        self.allow_send = allow_send

    def usb_devices(self) -> List[UsbDevice]:
        for data_type in ("SPUSBDataType", "SPUSBHostDataType"):
            try:
                r = subprocess.run(["system_profiler", data_type, "-json"], capture_output=True, text=True, timeout=30)
                devices = parse_usb_profile(json.loads(r.stdout or "{}"))
            except (OSError, ValueError, subprocess.SubprocessError):
                continue
            if devices:
                return devices
        return []

    def apple_usb_pids(self) -> List[int]:
        try:
            txt = subprocess.run(["ioreg", "-p", "IOUSB", "-l", "-w0"], capture_output=True, text=True,
                                 timeout=10).stdout
        except (OSError, subprocess.SubprocessError):
            return []
        out = []
        for block in txt.split("+-o "):
            if '"idVendor" = %d' % M.APPLE_VENDOR_ID in block:
                m = re.search(r'"idProduct" = (\d+)', block)
                if m:
                    out.append(int(m.group(1)))
        return sorted(out)

    def volume_mounts(self) -> List[str]:
        out = []
        for v in sorted(glob.glob("/Volumes/*")):
            if os.path.isdir(os.path.join(v, "iPod_Control")):
                out.append(v)
        return out

    def serial_ports(self) -> List[str]:
        return sorted(glob.glob("/dev/cu.usbmodemTAMA*"))

    def running_game(self) -> Optional[str]:
        tama = os.path.join(ROOT, "tools", "tama.py")
        if not os.path.isfile(tama):
            return None
        for port in self.serial_ports():
            try:
                r = subprocess.run([sys.executable, tama, "--port", port, "--timeout", "3", "ping"],
                                   capture_output=True, text=True, timeout=15)
            except (OSError, subprocess.SubprocessError):
                continue
            lines = r.stdout.strip().splitlines()
            if r.returncode == 0 and lines:
                return lines[0].strip()
        return None

    def kill_agent(self) -> None:
        if not self.allow_send:
            raise AssertionError("kill_agent called on a host that must not send")
        subprocess.run(["pkill", "-f", "AMPDevicesAgent"], capture_output=True)

    def sync(self) -> None:
        subprocess.run(["sync"], capture_output=True)

    def eject(self, mount: str) -> bool:
        r = subprocess.run(["diskutil", "eject", mount], capture_output=True, text=True)
        return r.returncode == 0

    def run_capture(self, argv: List[str], timeout: float = 120) -> "subprocess.CompletedProcess[str]":
        check_tool_argv(argv, self.allow_send)
        return subprocess.run(argv, capture_output=True, text=True, timeout=timeout)

    def run_streaming(self, argv: List[str], prefix: str = "    | ") -> int:
        check_tool_argv(argv, self.allow_send)
        p = subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        assert p.stdout is not None
        for line in p.stdout:
            say(prefix + line.rstrip())
        return p.wait()

class FakeHost(Host):

    name = "macOS (test volume)"

    def __init__(self, devices: Optional[List[UsbDevice]] = None, apple_pids: Optional[List[int]] = None):
        super().__init__(allow_send=False)
        self.game: Optional[str] = None
        self.devices = devices or []
        self._pids = apple_pids or []

    def usb_devices(self) -> List[UsbDevice]:
        return list(self.devices)

    def apple_usb_pids(self) -> List[int]:
        return list(self._pids)

    def volume_mounts(self) -> List[str]:
        return []

    def serial_ports(self) -> List[str]:
        return []

    def running_game(self) -> Optional[str]:
        return self.game

    def sync(self) -> None:
        pass

    def eject(self, mount: str) -> bool:
        return True

def load_fake_usb(spec: str) -> List[UsbDevice]:
    text = open(spec).read() if os.path.exists(spec) else spec
    try:
        data = json.loads(text)
    except ValueError as e:
        raise InstallError("--fake-usb: that is not valid JSON (%s)" % e)
    if isinstance(data, list) and all(isinstance(d, dict) and "mount_point" in d or "product_id" in d for d in data):
        out = []
        for d in data:
            pid = _parse_id(d.get("product_id"))
            if pid is None:
                raise InstallError("--fake-usb: every entry needs a product_id")
            out.append(UsbDevice(pid, str(d.get("name", "fake")), [d["mount_point"]] if d.get("mount_point") else []))
        return out
    return parse_usb_profile(data)

MKS_BUILD = {"--mkdfu-inst", "--mkdfu-uninst"}
MKS_SEND = {"--bl-inst", "--bl-uninst"}
MKS_SCAN = {"--dfuscan"}
MKS_ALLOWED = MKS_BUILD | MKS_SEND | MKS_SCAN

def mks5lboot_argv(tool: str, action: str, arg: str = "", out: str = "", pid: Optional[int] = None) -> List[str]:
    if action not in MKS_ALLOWED:
        raise InstallError("internal error: mks5lboot action %r is not allowed" % action)
    argv = [tool, action]
    if arg:
        argv.append(arg)
    if out:
        argv.append(out)
    if pid is not None:
        argv += ["-p", "0x%04x" % pid]
    return argv

def check_tool_argv(argv: List[str], allow_send: bool) -> None:
    if os.path.basename(argv[0]) != "mks5lboot":
        return
    if any(a == "--single" or a.startswith("--single=") for a in argv):
        raise InstallError("Refusing to run mks5lboot with --single: it would erase Apple's boot code.")
    actions = [a for a in argv[1:] if a.startswith("--")]
    if not actions or any(a not in MKS_ALLOWED for a in actions):
        raise InstallError("internal error: refusing mks5lboot arguments %r" % (argv[1:],))
    if any(a in MKS_SEND for a in actions) and not allow_send:
        raise InstallError("internal error: this run must not write to a device (dry run or test)")

@dataclass
class Layout:
    name: str
    game_dir: str
    boot_dir: str
    tool: str
    in_repo: bool = False

    @property
    def manifest_path(self) -> str:
        return os.path.join(self.game_dir, "manifest.json")

@dataclass
class Bundle:
    layout: Layout
    manifest: Optional[dict]
    hashes: Dict[str, str] = field(default_factory=dict)

    @property
    def rockbox_ipod(self) -> str:
        return os.path.join(self.layout.game_dir, "rockbox.ipod")

    @property
    def tamaart(self) -> str:
        return os.path.join(self.layout.game_dir, "TAMAART.BIN")

    def game_path(self, name: str) -> str:
        return os.path.join(self.layout.game_dir, name)

    def bootloader(self, model: M.Model) -> str:
        return os.path.join(self.layout.boot_dir, model.bootloader_file)

    @property
    def tool(self) -> str:
        return self.layout.tool

def candidate_layouts(explicit: Optional[str], root: str = ROOT) -> List[Layout]:
    if explicit:
        d = os.path.abspath(explicit)
        return [Layout("--bundle " + d, d, d, os.path.join(d, "mks5lboot"))]
    b = os.path.join(root, "bundle")
    return [
        Layout("bundle/ next to the installer", b, b, os.path.join(b, "mks5lboot")),
        Layout("this repository's build", os.path.join(root, "build", "os"), os.path.join(root, "vendor", "rockbox"),
               os.path.join(root, "build", "rockbox", "mks5lboot"), in_repo=True),
    ]

def locate_bundle(explicit: Optional[str], root: str = ROOT, need_game: bool = True) -> Bundle:
    layouts = candidate_layouts(explicit, root)
    for lay in layouts:
        probe = os.path.join(lay.game_dir, "rockbox.ipod") if need_game else lay.tool
        if os.path.isfile(probe):
            manifest = None
            if os.path.isfile(lay.manifest_path):
                try:
                    with open(lay.manifest_path) as f:
                        manifest = json.load(f)
                except (OSError, ValueError) as e:
                    raise InstallError("The bundle's manifest.json is damaged (%s). Download the bundle again." % e)
            return Bundle(lay, manifest)
    if not need_game:
        return Bundle(layouts[-1], None)
    if explicit:
        raise InstallError("There is no rockbox.ipod in %s." % os.path.abspath(explicit))
    raise InstallError("I cannot find the game files (rockbox.ipod, TAMAART.BIN).\n"
                       "  - If you downloaded a release, run ./install from inside the unzipped folder.\n"
                       "  - If this is the source repository, build them first: ./tools/build_os.sh")

def verify_bundle(b: Bundle, need_models: List[M.Model], say_ok: Callable[[str], None] = say) -> None:
    lay = b.layout
    for name in GAME_FILES:
        p = b.game_path(name)
        if not os.path.isfile(p):
            raise InstallError("Missing %s in %s%s." % (name, lay.game_dir,
                               "\n  Build it with ./tools/build_os.sh" if lay.in_repo else ""))
        if os.path.getsize(p) == 0:
            raise InstallError("%s is empty." % p)
    if os.path.getsize(b.rockbox_ipod) > MAX_IMAGE:
        raise InstallError("rockbox.ipod is bigger than 8 MiB, the most the bootloader can load.")
    with open(b.tamaart, "rb") as f:
        if f.read(6) != b"TAMART":
            raise InstallError("TAMAART.BIN does not look like a GotchiPod art file.")
    if lay.in_repo:
        gap = abs(os.path.getmtime(b.rockbox_ipod) - os.path.getmtime(b.tamaart))
        if gap > 600:
            say_ok("  Warning: rockbox.ipod and TAMAART.BIN were built %d minutes apart. They must come "
                   "from the same ./tools/build_os.sh run." % (gap // 60))

    expected: Dict[str, str] = {}
    if b.manifest:
        for name, info in (b.manifest.get("files") or {}).items():
            expected[name] = str(info.get("sha256", "")).lower()
        for name in GAME_FILES:
            if name not in expected:
                raise InstallError("The bundle's manifest does not list %s. Download the bundle again." % name)

    paths = {n: b.game_path(n) for n in GAME_FILES}
    for m in need_models:
        paths[m.bootloader_file] = b.bootloader(m)
    for name, p in paths.items():
        if not os.path.isfile(p):
            raise InstallError("Missing %s in %s." % (name, os.path.dirname(p)))
        digest = sha256_file(p)
        b.hashes[name] = digest
        if name in expected and expected[name] != digest:
            raise InstallError("%s does not match the bundle's manifest (damaged download?). "
                               "Download the bundle again." % name)
    for m in need_models:
        if b.hashes[m.bootloader_file] != m.bootloader_sha256:
            raise InstallError("%s is not the Rockbox bootloader this installer was tested with "
                               "(SHA-256 mismatch). I will not install it." % m.bootloader_file)
    if b.manifest and os.path.isfile(lay.tool) and "mks5lboot" in expected:
        if sha256_file(lay.tool) != expected["mks5lboot"]:
            raise InstallError("mks5lboot does not match the bundle's manifest. Download the bundle again.")
    release = (b.manifest or {}).get("version")
    say_ok("  Game files and bootloader are intact (%s%s)." % (lay.name, ", release " + str(release) if release else ""))

def parse_sysinfo(data: bytes) -> dict:
    start = data.find(b"<?xml")
    if start < 0:
        start = data.find(b"<plist")
    end = data.rfind(b"</plist>")
    if start < 0 or end < 0:
        raise ValueError("no plist found")
    body = data[start:end + len(b"</plist>")]
    try:
        parsed = plistlib.loads(body)
    except Exception:
        parsed = {}
        for key in SYSINFO_INT_KEYS:
            m = re.search(rb"<key>" + key.encode() + rb"</key>\s*<integer>(-?\d+)</integer>", body)
            if m:
                parsed[key] = int(m.group(1))
        if not parsed:
            raise
    if not isinstance(parsed, dict):
        raise ValueError("not a dictionary")
    return parsed

SYSINFO_INT_KEYS = ("FamilyID", "UpdaterFamilyID")

def read_sysinfo(mount: str) -> Optional[dict]:
    p = os.path.join(mount, "iPod_Control", "Device", "SysInfoExtended")
    if not os.path.isfile(p):
        return None
    try:
        with open(p, "rb") as f:
            return parse_sysinfo(f.read())
    except Exception:
        return None

@dataclass
class Identity:
    model: Optional[M.Model]
    problem: str = ""
    usb_pid: Optional[int] = None
    family_id: Optional[int] = None
    updater_family_id: Optional[int] = None

def identify(usb_pid: Optional[int], sysinfo: Optional[dict]) -> Identity:
    fam = sysinfo.get("FamilyID") if sysinfo else None
    upd = sysinfo.get("UpdaterFamilyID") if sysinfo else None
    ident = Identity(None, usb_pid=usb_pid, family_id=fam if isinstance(fam, int) else None,
                     updater_family_id=upd if isinstance(upd, int) else None)

    sources: List[tuple] = []
    if usb_pid is not None:
        sources.append(("the USB product id 0x%04x" % usb_pid, M.by_disk_pid(usb_pid)))
    if sysinfo is not None:
        by_upd = M.by_updater_family(ident.updater_family_id) if ident.updater_family_id is not None else None
        by_fam = M.by_family(ident.family_id) if ident.family_id is not None else None
        if by_upd and by_fam and by_upd is not by_fam:
            ident.problem = "the iPod's own SysInfoExtended is inconsistent (FamilyID %s, UpdaterFamilyID %s)" % (fam, upd)
            return ident
        sources.append(("its SysInfoExtended (FamilyID %s, UpdaterFamilyID %s)" % (fam, upd), by_upd or by_fam))

    if not sources:
        ident.problem = "I have nothing to identify it by (no USB id and no SysInfoExtended)"
        return ident
    known = [(label, m) for label, m in sources if m]
    unknown = [label for label, m in sources if not m]
    if not known:
        ident.problem = "I do not recognise it (%s)" % "; ".join(unknown)
        return ident
    models = {m.id: m for _, m in known}
    if len(models) > 1:
        ident.problem = "the sources disagree: " + ", ".join("%s says %s" % (l, m.name) for l, m in known)
        return ident
    model = known[0][1]
    if unknown and model.enabled:
        ident.problem = "%s says it is a %s, but %s does not agree" % (known[0][0], model.name, unknown[0])
        return ident
    ident.model = model
    return ident

@dataclass
class Candidate:
    mount: Optional[str]
    usb_pid: Optional[int]
    name: str = ""
    file_system: str = ""

def scan_ipods(host: Host, fake_volume: Optional[str] = None) -> List[Candidate]:
    devices = host.usb_devices()
    if fake_volume:
        pid = devices[0].product_id if devices else None
        return [Candidate(fake_volume, pid, "fake volume")]
    cands: List[Candidate] = []
    for d in devices:
        if M.by_disk_pid(d.product_id) or any(os.path.isdir(os.path.join(m, "iPod_Control")) for m in d.mount_points):
            if d.product_id in {p for m in M.MODELS for p in m.dfu_pids + m.wtf_pids}:
                continue
            cands.append(Candidate(d.mount_points[0] if d.mount_points else None, d.product_id, d.name, d.file_system))
    for mount in host.volume_mounts():
        if any(c.mount == mount for c in cands):
            continue
        bare = [c for c in cands if c.mount is None]
        if len(bare) == 1:
            bare[0].mount = mount
        else:
            cands.append(Candidate(mount, None, os.path.basename(mount)))
    return cands

def describe_other_states(host: Host) -> str:
    pids = host.apple_usb_pids()
    names = M.known_apple_pids()
    seen = [names[p] for p in pids if p in names]
    return "; ".join(seen)

def check_one_ipod(cands: List[Candidate]) -> Candidate:
    if len(cands) > 1:
        raise InstallError("I can see %d iPods. Connect only one at a time and run this again." % len(cands))
    return cands[0]

@dataclass
class Found:
    mount: str
    model: M.Model
    ident: Identity
    sysinfo: Optional[dict]

def classify(cand: Candidate, host: Host) -> Found:
    sysinfo = read_sysinfo(cand.mount) if cand.mount else None
    ident = identify(cand.usb_pid, sysinfo)
    if ident.model is None:
        raise InstallError("There is an iPod connected, but %s.\nI will not touch a device I cannot identify." %
                           ident.problem, EXIT_DEVICE)
    model = ident.model
    if not model.enabled:
        raise InstallError("This is an %s.\nGotchiPod does not support it yet, because: %s." % (model.name, model.reason),
                           EXIT_DEVICE)
    if not cand.mount:
        raise InstallError("I can see the %s but its disk is not mounted. Unplug it and plug it in again, or "
                           "try: diskutil mountDisk <disk>. (Look in Disk Utility if it shows as unmounted.)" % model.name)
    if cand.file_system and "fat" not in cand.file_system.lower() and "dos" not in cand.file_system.lower():
        raise InstallError("The iPod's disk is formatted as %s. GotchiPod needs the normal FAT32 format: restore "
                           "the iPod as a Windows iPod (Finder > the iPod > Restore, or iTunes for Windows)." %
                           cand.file_system)
    return Found(cand.mount, model, ident, sysinfo)

def read_marker(mount: str) -> Optional[dict]:
    d = find_ci(mount, MARKER_DIR)
    if not d:
        return None
    p = os.path.join(mount, d, MARKER_NAME)
    try:
        with open(p) as f:
            data = json.load(f)
        return data if isinstance(data, dict) else None
    except (OSError, ValueError):
        return None

def atomic_write(path: str, data: bytes) -> None:
    tmp = os.path.join(os.path.dirname(path), TMP_PREFIX + os.path.basename(path))
    with open(tmp, "wb") as f:
        f.write(data)
        f.flush()
        _full_sync(f.fileno())
    os.replace(tmp, path)

def write_marker(mount: str, model: M.Model, hashes: Dict[str, str], sizes: Dict[str, int], previous: Optional[dict],
                 bootloader_installed: Optional[bool], attempted_at: Optional[str]) -> None:
    d = os.path.join(mount, find_ci(mount, MARKER_DIR) or MARKER_DIR)
    os.makedirs(d, exist_ok=True)
    prev = previous or {}
    attempt = attempted_at or prev.get("bootloader_attempted_at")
    marker = {
        "schema": 1,
        "model": model.id,
        "installer_version": VERSION,
        "installed_at": now_iso(),
        "files": {n: {"sha256": hashes[n], "size": sizes[n]} for n in GAME_FILES if n in hashes},
        "bootloader_installed": bootloader_installed,
        "bootloader_attempted_at": attempt,
        "bootloader_sha256": model.bootloader_sha256 if (bootloader_installed or attempt) else None,
    }
    atomic_write(os.path.join(d, MARKER_NAME), (json.dumps(marker, indent=2) + "\n").encode())

def bootloader_state(ctx: "Ctx", marker: Optional[dict]) -> Optional[bool]:
    if ctx.game_seen or ctx.bootloader_known or (marker or {}).get("bootloader_installed"):
        return True
    if marker is not None and marker.get("bootloader_installed") is False and marker.get("bootloader_removed_at"):
        return False
    return None

def clean_stale_temps(mount: str) -> None:
    for entry in os.listdir(mount):
        if entry.startswith(TMP_PREFIX):
            try:
                os.remove(os.path.join(mount, entry))
            except OSError:
                pass

def rockbox_conflict(mount: str) -> Optional[str]:
    d = find_ci(mount, ".rockbox")
    if not d:
        return None
    name = find_ci(os.path.join(mount, d), "rockbox.ipod")
    return os.path.join(mount, d, name) if name else None

def resolve_rockbox_conflict(mount: str, disable: bool, dry_run: bool) -> None:
    conflict = rockbox_conflict(mount)
    if not conflict:
        return
    if not disable:
        raise InstallError(
            "This iPod already has a Rockbox installation (/.rockbox/rockbox.ipod).\n"
            "Rockbox's bootloader starts that one before GotchiPod, so the game would never run.\n"
            "To keep going, run again with --disable-rockbox: it renames that file to\n"
            "/.rockbox/rockbox.ipod%s (nothing is deleted; rename it back to undo)." % DISABLED_SUFFIX)
    target = conflict + DISABLED_SUFFIX
    if os.path.exists(target):
        target += "." + time.strftime("%Y%m%d%H%M%S")
    if dry_run:
        say("  (dry run) would rename %s to %s" % (conflict[len(mount):], target[len(mount):]))
        return
    os.rename(conflict, target)
    say("  Renamed /.rockbox/rockbox.ipod to %s so GotchiPod starts instead." % target[len(mount):])

def copy_verified(src: str, mount: str, name: str, expect: str, progress: bool = False) -> str:
    existing = find_ci(mount, name)
    final = os.path.join(mount, existing or name)
    if existing and sha256_file(final, nocache=True) == expect:
        return "unchanged"
    tmp = os.path.join(mount, TMP_PREFIX + name)
    total = os.path.getsize(src)
    try:
        done = 0
        with open(src, "rb") as fin, open(tmp, "wb") as fout:
            while True:
                chunk = fin.read(1 << 20)
                if not chunk:
                    break
                fout.write(chunk)
                done += len(chunk)
                if progress and total > (4 << 20):
                    sys.stdout.write("\r    %s: %d%%" % (name, done * 100 // total))
                    sys.stdout.flush()
            fout.flush()
            _full_sync(fout.fileno())
        if progress and total > (4 << 20):
            sys.stdout.write("\r" + " " * 40 + "\r")
        if sha256_file(tmp, nocache=True) != expect:
            raise InstallError("Reading %s back from the iPod gave different data than I wrote. The disk may be "
                               "failing or the cable loose; nothing was replaced. Try again." % name)
        os.replace(tmp, final)
    except OSError as e:
        raise InstallError("Could not write %s to the iPod: %s. Is the disk full or the iPod's disk locked?" % (name, e))
    finally:
        if os.path.exists(tmp):
            os.remove(tmp)
    return "copied"

def ensure_save_file(mount: str, dry_run: bool) -> str:
    existing = find_ci(mount, SAVE_NAME)
    if existing:
        return "kept"
    if dry_run:
        return "would create"
    path = os.path.join(mount, SAVE_NAME)
    tmp = os.path.join(mount, TMP_PREFIX + SAVE_NAME)
    with open(tmp, "wb") as f:
        f.write(SAVE_MAGIC + b"\0" * (SAVE_SIZE - len(SAVE_MAGIC)))
        f.flush()
        _full_sync(f.fileno())
    if find_ci(mount, SAVE_NAME):
        os.remove(tmp)
        return "kept"
    os.rename(tmp, path)
    return "created"

def verify_on_volume(mount: str, hashes: Dict[str, str]) -> None:
    for name in GAME_FILES:
        real = find_ci(mount, name)
        if not real:
            raise InstallError("%s is missing on the iPod after copying." % name)
        if sha256_file(os.path.join(mount, real), nocache=True) != hashes[name]:
            raise InstallError("%s on the iPod does not match after copying. Run ./install update to try again." % name)

def build_id(image: str) -> Optional[str]:
    try:
        with open(image, "rb") as f:
            m = re.search(rb"tama-os ([\x21-\x7e]+)", f.read())
    except OSError:
        return None
    return m.group(1).decode() if m else None

def build_has_usb(image: str) -> bool:
    bid = build_id(image)
    return bool(bid and bid.endswith("-usb1"))

def game_build(line: str) -> str:
    parts = line.split()
    return parts[1] if len(parts) > 1 and parts[0] == "tama-os" else line

def report_running_game(line: str, bundle: Optional[Bundle]) -> None:
    say("  GotchiPod is running on the connected iPod (%s)," % line)
    say("  so Rockbox's bootloader is already installed on it.")
    if bundle is not None and os.path.isfile(bundle.rockbox_ipod):
        ours = build_id(bundle.rockbox_ipod)
        if ours:
            say("  It runs build %s; this installer has build %s%s." % (
                game_build(line), ours, " (the same)" if ours == game_build(line) else ""))

@dataclass
class Ctx:
    host: Host
    bundle_dir: Optional[str] = None
    dry_run: bool = False
    yes: bool = False
    skip_bootloader: bool = False
    disable_rockbox: bool = False
    reinstall_bootloader: bool = False
    delete_files: bool = False
    delete_save: bool = False
    fake_volume: Optional[str] = None
    wait_seconds: float = WAIT_DISK_SECONDS
    dfu_seconds: float = WAIT_DFU_SECONDS
    game_seconds: float = WAIT_GAME_SECONDS
    sleep: Callable[[float], None] = time.sleep
    monotonic: Callable[[], float] = time.monotonic
    ask: Callable[[str], str] = input
    game_seen: Optional[str] = None
    had_game_before: bool = False
    bootloader_known: bool = False
    bundle: Optional[Bundle] = None

    def confirm(self, prompt: str) -> bool:
        if self.yes:
            say("%s yes (--yes)" % prompt)
            return True
        if self.dry_run:
            say("(dry run) would ask: %s" % prompt)
            return True
        try:
            return self.ask(prompt + " ").strip().lower() == "yes"
        except EOFError:
            say("")
            say("(No answer: this is not an interactive terminal. Pass --yes to go ahead without asking.)")
            return False

def preflight(ctx: Ctx, need_tool: bool, need_game_files: bool = True, need_bootloader: Optional[bool] = None,
              tool_action: str = "--mkdfu-inst") -> Bundle:
    say("  Computer: %s" % ctx.host.name)
    bundle = locate_bundle(ctx.bundle_dir, need_game=need_game_files)
    enabled = M.enabled_models()
    if need_bootloader is None:
        need_bootloader = need_tool
    if need_game_files:
        verify_bundle(bundle, enabled if need_bootloader else [])
    if not need_tool:
        return bundle

    tool = bundle.tool
    if not os.path.isfile(tool):
        script = os.path.join(ROOT, "tools", "build_mks5lboot.sh")
        if bundle.layout.in_repo and os.path.isfile(script):
            if ctx.dry_run:
                say("  mks5lboot is not built yet. (dry run) would build it now with tools/build_mks5lboot.sh "
                    "(needs git and clang).")
                return bundle
            say("  mks5lboot (the tool that talks to the iPod) is not built yet. Building it now with\n"
                "  tools/build_mks5lboot.sh; this needs git and clang, and takes a minute the first time.")
            r = subprocess.run(["bash", script])
            if r.returncode != 0 or not os.path.isfile(tool):
                raise InstallError("Building mks5lboot failed. Install the Xcode command line tools "
                                   "(xcode-select --install) and check your internet connection, then run this again.")
        else:
            raise InstallError("mks5lboot is missing from the bundle (%s). Download the bundle again." % tool)
    if not os.access(tool, os.X_OK):
        try:
            os.chmod(tool, 0o755)
        except OSError:
            raise InstallError("%s is not executable and I cannot change that." % tool)
    subprocess.run(["xattr", "-d", "com.apple.quarantine", tool], capture_output=True)

    with tempfile.TemporaryDirectory(prefix="gotchipod-") as tmp:
        out = os.path.join(tmp, "check.dfu")
        for m in enabled:
            if tool_action == "--mkdfu-inst":
                argv = mks5lboot_argv(tool, "--mkdfu-inst", bundle.bootloader(m), out)
            else:
                argv = mks5lboot_argv(tool, "--mkdfu-uninst", m.rockbox_platform, out)
            try:
                r = ctx.host.run_capture(argv, timeout=60)
            except OSError as e:
                raise InstallError("I cannot run mks5lboot (%s). It is built for Apple-silicon Macs in the "
                                   "downloadable bundle; on an Intel Mac run ./tools/build_mks5lboot.sh." % e)
            if r.returncode != 0 or not os.path.isfile(out) or os.path.getsize(out) == 0:
                raise InstallError("mks5lboot could not build the %s image:\n%s" % (
                    "installer" if tool_action == "--mkdfu-inst" else "uninstaller", (r.stdout + r.stderr).strip()))
            os.remove(out)
    say("  mks5lboot works and accepts the bootloader.")
    return bundle

def step2_find(ctx: Ctx, n: int, total: int) -> Found:
    step(n, total, "Looking for the iPod in disk mode")
    deadline = ctx.monotonic() + ctx.wait_seconds
    announced = False
    while True:
        cands = scan_ipods(ctx.host, ctx.fake_volume)
        if cands:
            break
        if ctx.dry_run:
            game = ctx.host.running_game()
            if game:
                report_running_game(game, ctx.bundle)
            say("  No iPod in disk mode is connected. (dry run) a real run would wait up to %d seconds here." %
                ctx.wait_seconds)
            say("  To connect it:\n" + DISK_MODE_HOWTO)
            raise Finished()
        if not announced:
            game = ctx.host.running_game()
            if game:
                ctx.game_seen = game
                report_running_game(game, ctx.bundle)
                say("  The game can't copy files itself: the iPod has to be in disk mode for that.")
            other = describe_other_states(ctx.host)
            say("  I cannot see an iPod in disk mode yet%s." % (" (I do see: %s)" % other if other else ""))
            say("  To connect it:\n" + DISK_MODE_HOWTO)
            say("  Waiting up to %d seconds..." % ctx.wait_seconds)
            announced = True
        if ctx.monotonic() >= deadline:
            raise InstallError("No iPod showed up in %d seconds. Connect it as described above and run this again." %
                               ctx.wait_seconds, EXIT_NO)
        ctx.sleep(2)
    found = classify(check_one_ipod(cands), ctx.host)
    ident = found.ident
    say("  Found: %s" % found.model.name)
    say("    volume %s%s" % (found.mount, "" if ident.usb_pid is None else ", USB id 0x%04x" % ident.usb_pid) +
        ("" if ident.updater_family_id is None else ", family %s/%s" % (ident.family_id, ident.updater_family_id)))
    return found

def step3_copy(ctx: Ctx, found: Found, bundle: Bundle, n: int, total: int) -> Dict[str, int]:
    step(n, total, "Copying the game to the iPod")
    mount = found.mount
    sizes = {name: os.path.getsize(bundle.game_path(name)) for name in GAME_FILES}
    resolve_rockbox_conflict(mount, ctx.disable_rockbox, ctx.dry_run)

    need = sum(sizes.values()) + SAVE_SIZE + (1 << 20)
    free = shutil.disk_usage(mount).free
    if free < need:
        raise InstallError("The iPod has %s free and the game needs about %s. Free some space (delete music or "
                           "photos in iTunes or Finder) and run this again." % (fmt_size(free), fmt_size(need)))
    say("  Free space on the iPod: %s (need about %s)." % (fmt_size(free), fmt_size(need)))

    if ctx.dry_run:
        for name in GAME_FILES:
            ex = find_ci(mount, name)
            same = ex and sha256_file(os.path.join(mount, ex)) == bundle.hashes[name]
            say("  (dry run) would %s /%s (%s)" % ("keep (already identical)" if same else "copy", name, fmt_size(sizes[name])))
        if find_ci(mount, SAVE_NAME):
            say("  /%s exists: it would be left untouched (it holds your pet)" % SAVE_NAME)
        else:
            say("  (dry run) would create /%s (%d bytes)" % (SAVE_NAME, SAVE_SIZE))
        say("  (dry run) would write /%s/%s and verify every file by reading it back" % (MARKER_DIR, MARKER_NAME))
        return sizes

    clean_stale_temps(mount)
    is_tty = sys.stdout.isatty()
    for name in GAME_FILES:
        status = copy_verified(bundle.game_path(name), mount, name, bundle.hashes[name], progress=is_tty)
        say("  /%s: %s (%s)" % (name, "already up to date" if status == "unchanged" else "copied and checked", fmt_size(sizes[name])))
    save = ensure_save_file(mount, False)
    say("  /%s: %s" % (SAVE_NAME, "created" if save == "created" else "kept as it is (it holds your pet)"))
    say("  Flushing to the disk and checking every file again by reading it back...")
    ctx.host.sync()
    verify_on_volume(mount, bundle.hashes)
    say("  All files verified.")
    return sizes

def finish_volume(ctx: Ctx, found: Found, bundle: Bundle, sizes: Dict[str, int], previous: Optional[dict],
                  bootloader_installed: Optional[bool], attempted_at: Optional[str]) -> None:
    write_marker(found.mount, found.model, bundle.hashes, sizes, previous, bootloader_installed, attempted_at)
    ctx.host.sync()
    say("  Ejecting the iPod...")
    if not ctx.host.eject(found.mount):
        say("  I could not eject it (something is using the disk). Eject it from Finder before unplugging.")

def run_dfu(ctx: Ctx, found: Found, action: str, bundle: Bundle) -> None:
    model = found.model
    say("  " + DFU_HOWTO.replace("\n", "\n  "))
    say("  (You can leave the cable plugged in. Waiting up to %d seconds; I keep macOS's helper out of the way.)" %
        ctx.dfu_seconds)
    pid = wait_for_dfu(ctx, model)
    say("  The iPod is in DFU mode. Sending now...")
    if action == "--bl-inst":
        bl = bundle.bootloader(model)
        if sha256_file(bl) != model.bootloader_sha256:
            raise InstallError("The bootloader file changed since I checked it. Stopping.")
        argv = mks5lboot_argv(bundle.tool, "--bl-inst", bl, pid=pid)
    else:
        argv = mks5lboot_argv(bundle.tool, "--bl-uninst", model.rockbox_platform, pid=pid)
    rc = ctx.host.run_streaming(argv)
    if rc != 0:
        raise InstallError("mks5lboot reported an error (exit code %d, see above). Unplug the iPod, let it restart "
                           "(hold MENU and the centre button if it is stuck), and try again with:\n    %s" %
                           (rc, "./install --reinstall-bootloader" if action == "--bl-inst" else "./install uninstall"))

def wait_for_dfu(ctx: Ctx, model: M.Model) -> int:
    start = ctx.monotonic()
    last_kill = -10.0
    warned_wtf = False
    while True:
        t = ctx.monotonic()
        if t - start > ctx.dfu_seconds:
            raise InstallError("The iPod did not enter DFU mode within %d seconds. Nothing was changed. Try again; "
                               "the button hold has to start from a restarted iPod (if it is stuck, hold MENU and "
                               "the centre button for about 8 seconds first)." % ctx.dfu_seconds, EXIT_NO)
        if t - last_kill >= 1.0:
            ctx.host.kill_agent()
            last_kill = t
        pids = ctx.host.apple_usb_pids()
        for p in pids:
            if M.accepts_dfu_pid(model, p):
                return p
        if not warned_wtf and any(p in model.wtf_pids for p in pids):
            warned_wtf = True
            say("  macOS grabbed the iPod before I could (it moved on to Apple's recovery image). Let go, wait a "
                "few seconds, and do the button hold again; I am still waiting.")
        ctx.sleep(0.2)

def wait_for_game(ctx: Ctx) -> bool:
    deadline = ctx.monotonic() + ctx.game_seconds
    tama = os.path.join(ROOT, "tools", "tama.py")
    seen_port = False
    while ctx.monotonic() < deadline:
        ports = ctx.host.serial_ports()
        if ports:
            seen_port = True
            if os.path.isfile(tama):
                try:
                    r = subprocess.run([sys.executable, tama, "--port", ports[0], "--timeout", "5", "ping"],
                                       capture_output=True, text=True, timeout=30)
                except subprocess.SubprocessError:
                    r = None
                if r is not None and r.returncode == 0:
                    say("  GotchiPod answers on %s: %s" % (ports[0], (r.stdout.strip().splitlines() or ["running"])[-1]))
                    return True
            else:
                say("  The game's USB link is up on %s." % ports[0])
                return True
        ctx.sleep(1)
    if seen_port:
        say("  The USB link appeared but the game did not answer. Look at the iPod's screen.")
    else:
        say("  The game's USB link did not appear. That is fine if this build was made without it; look at the "
            "iPod's screen to see whether GotchiPod started.")
    return False

def step4_bootloader(ctx: Ctx, found: Found, bundle: Bundle, sizes: Dict[str, int], marker: Optional[dict],
                     n: int, total: int) -> bool:
    step(n, total, "Installing the bootloader")
    if ctx.skip_bootloader:
        say("  Skipped (--skip-bootloader).")
        return False
    state = marker or {}
    if ctx.game_seen and not ctx.reinstall_bootloader:
        say("  Already installed: GotchiPod was running on this iPod a moment ago, which needs the bootloader.\n"
            "  Skipping. (--reinstall-bootloader forces this step.)")
        state["bootloader_installed"] = True
        return False
    if bootloader_state(ctx, marker) is None and not state.get("bootloader_attempted_at") \
            and not ctx.reinstall_bootloader:
        if ctx.had_game_before:
            say("  This iPod already had GotchiPod on its disk before this run.")
            if ctx.dry_run:
                say("  (dry run) would ask whether GotchiPod starts when the iPod is switched on, and skip this "
                    "step on yes.")
                return False
            if ctx.confirm("Does GotchiPod start when the iPod is switched on? Type yes to skip installing the "
                           "bootloader, anything else to install it:"):
                say("  Good. Remembered; skipping. (--reinstall-bootloader forces the step.)")
                ctx.bootloader_known = True
                return False
    attempted = state.get("bootloader_attempted_at")
    if state.get("bootloader_installed") and not ctx.reinstall_bootloader:
        say("  The bootloader is already installed on this iPod (marker says so). Use --reinstall-bootloader "
            "to run that step again.")
        return False
    if attempted and not state.get("bootloader_installed") and not ctx.reinstall_bootloader:
        say("  A bootloader install was started on this iPod on %s." % attempted)
        if ctx.dry_run:
            say("  (dry run) would ask whether GotchiPod started afterwards.")
        elif ctx.confirm("Did GotchiPod start on the iPod after that? Type yes to skip this step, "
                                    "anything else to install again:"):
            say("  Good. Remembered; skipping. (--reinstall-bootloader forces the step.)")
            state["bootloader_installed"] = True
            return False
        else:
            say("  Installing again.")
    if ctx.dry_run:
        say("  (dry run) would explain the bootloader, ask for yes, write the marker, eject, guide you into DFU, "
            "catch it (pkill -f AMPDevicesAgent about once a second), and run:")
        say("    mks5lboot --bl-inst %s -p 0x%04x" % (bundle.bootloader(found.model), found.model.dfu_pid))
        return False
    if ctx.fake_volume:
        say("  Fake volume: the DFU steps are never run against a fake volume.")
        return False

    say("  This writes Rockbox's bootloader into the iPod's boot flash, next to Apple's. Apple's software stays:\n"
        "  hold MENU while the iPod starts to use it. `./install uninstall` removes it.")
    if not ctx.confirm("Type yes to continue:"):
        finish_volume(ctx, found, bundle, sizes, marker, bootloader_state(ctx, marker), None)
        raise InstallError("Stopped before the bootloader. The game files are on the iPod; nothing else changed.", EXIT_NO)
    finish_volume(ctx, found, bundle, sizes, marker, False, now_iso())
    run_dfu(ctx, found, "--bl-inst", bundle)
    return True

def cmd_models(ctx: Optional[Ctx] = None) -> int:
    say("GotchiPod runs on:")
    for m in M.enabled_models():
        say("  %-34s %-9s ready" % (m.name, m.soc))
    say("")
    say("Not supported yet:")
    for m in M.MODELS:
        if not m.enabled:
            say("  %s (%s)" % (m.name, m.soc))
            say("      because: %s" % m.reason)
    return EXIT_OK

def cmd_detect(ctx: Ctx) -> int:
    say("Looking for an iPod...")
    cands = scan_ipods(ctx.host, ctx.fake_volume)
    if not cands:
        game = ctx.host.running_game()
        if game:
            try:
                bundle = locate_bundle(ctx.bundle_dir, need_game=True)
            except InstallError:
                bundle = None
            report_running_game(game, bundle)
            say("To update or uninstall, the iPod has to be in disk mode:\n" + DISK_MODE_HOWTO)
            return EXIT_OK
        other = describe_other_states(ctx.host)
        say("No iPod in disk mode is connected%s." % (" (I do see: %s)" % other if other else ""))
        say("To connect it:\n" + DISK_MODE_HOWTO)
        return EXIT_OK
    if len(cands) > 1:
        for c in cands:
            say("  iPod at %s (USB id %s)" % (c.mount or "unmounted", "0x%04x" % c.usb_pid if c.usb_pid is not None else "?"))
        raise InstallError("I can see %d iPods. Connect only one at a time." % len(cands))
    try:
        found = classify(cands[0], ctx.host)
    except InstallError as e:
        if e.code == EXIT_DEVICE:
            say(e.message)
            return EXIT_DEVICE
        raise
    say("Found: %s" % found.model.name)
    say("  volume: %s" % found.mount)
    if found.ident.usb_pid is not None:
        say("  USB product id: 0x%04x" % found.ident.usb_pid)
    if found.sysinfo is not None:
        say("  FamilyID %s, UpdaterFamilyID %s" % (found.ident.family_id, found.ident.updater_family_id))
    say("  Supported: yes")
    marker = read_marker(found.mount)
    if marker:
        say("  GotchiPod installed %s (installer %s); bootloader: %s" % (
            marker.get("installed_at", "?"), marker.get("installer_version", "?"),
            "installed" if marker.get("bootloader_installed") else
            ("install attempted %s" % marker["bootloader_attempted_at"] if marker.get("bootloader_attempted_at") else
             "unknown" if marker.get("bootloader_installed") is None else "not installed")))
    else:
        say("  GotchiPod is not installed here yet.")
    if rockbox_conflict(found.mount):
        say("  Note: /.rockbox/rockbox.ipod exists; install needs --disable-rockbox.")
    return EXIT_OK

def cmd_install(ctx: Ctx) -> int:
    total = 5
    step(1, total, "Checking this computer and the files")
    bundle = preflight(ctx, need_tool=not ctx.skip_bootloader and (ctx.dry_run or not ctx.fake_volume),
                       need_bootloader=not ctx.skip_bootloader)
    ctx.bundle = bundle
    found = step2_find(ctx, 2, total)
    marker = read_marker(found.mount)
    if marker and marker.get("model") not in (None, found.model.id):
        say("  Note: this iPod's marker was written for a different model (%s)." % marker.get("model"))
    existing = find_ci(found.mount, "rockbox.ipod")
    ctx.had_game_before = bool(existing and build_id(os.path.join(found.mount, existing)))
    sizes = step3_copy(ctx, found, bundle, 3, total)
    ran_dfu = step4_bootloader(ctx, found, bundle, sizes, marker, 4, total)
    if ctx.dry_run:
        say("")
        say("Dry run finished: nothing was changed.")
        return EXIT_OK
    if not ran_dfu:
        finish_volume(ctx, found, bundle, sizes, marker, bootloader_state(ctx, marker), None)
        step(5, total, "Done")
        say("  The game files are on the iPod. %s" % ("Restart the iPod (hold MENU and the centre button) to start GotchiPod."
                                                         if not ctx.skip_bootloader else ""))
        return EXIT_OK
    if build_has_usb(bundle.rockbox_ipod):
        step(5, total, "Waiting for GotchiPod to start")
        wait_for_game(ctx)
    else:
        step(5, total, "Done")
        say("  Look at the iPod's screen: it should restart into GotchiPod in a few seconds.")
    say("")
    say("Done. GotchiPod is on the iPod. Hold MENU while it starts to use Apple's software instead; "
        "./install uninstall removes the bootloader.")
    return EXIT_OK

def cmd_update(ctx: Ctx) -> int:
    total = 3
    step(1, total, "Checking the files")
    bundle = preflight(ctx, need_tool=False)
    ctx.bundle = bundle
    found = step2_find(ctx, 2, total)
    marker = read_marker(found.mount)
    sizes = step3_copy(ctx, found, bundle, 3, total)
    if ctx.dry_run:
        say("")
        say("Dry run finished: nothing was changed.")
        return EXIT_OK
    finish_volume(ctx, found, bundle, sizes, marker, bootloader_state(ctx, marker), None)
    say("")
    say("Done. Restart the iPod (hold MENU and the centre button) to start the new build.")
    return EXIT_OK

def delete_game_files(mount: str, with_save: bool) -> List[str]:
    removed = []
    names = list(GAME_FILES) + ([SAVE_NAME] if with_save else [])
    for name in names:
        real = find_ci(mount, name)
        if real:
            os.remove(os.path.join(mount, real))
            removed.append("/" + real)
    d = find_ci(mount, MARKER_DIR)
    if d:
        shutil.rmtree(os.path.join(mount, d), ignore_errors=True)
        removed.append("/" + d)
    rb = find_ci(mount, ".rockbox")
    if rb:
        for entry in os.listdir(os.path.join(mount, rb)):
            if entry.lower() == "rockbox.ipod" + DISABLED_SUFFIX:
                dst = os.path.join(mount, rb, "rockbox.ipod")
                if not find_ci(os.path.join(mount, rb), "rockbox.ipod"):
                    os.rename(os.path.join(mount, rb, entry), dst)
                    removed.append("(restored /.rockbox/rockbox.ipod)")
    return removed

def cmd_uninstall(ctx: Ctx) -> int:
    total = 4
    step(1, total, "Checking this computer and the tool")
    bundle = preflight(ctx, need_tool=ctx.dry_run or not ctx.fake_volume, need_game_files=False,
                       tool_action="--mkdfu-uninst")
    ctx.bundle = bundle
    found = step2_find(ctx, 2, total)
    marker = read_marker(found.mount)

    step(3, total, "Tidying the iPod's disk")
    if ctx.delete_files or ctx.delete_save:
        what = "the game files (rockbox.ipod, TAMAART.BIN)" + (" AND your pet's save file (TAMASAVE.BIN)" if ctx.delete_save else "")
        if ctx.dry_run:
            say("  (dry run) would delete %s" % what)
        else:
            say("  This deletes %s." % what + ("\n  The save file cannot be recovered." if ctx.delete_save else ""))
            if not ctx.confirm("Type yes to delete:"):
                raise InstallError("Nothing was deleted or changed.", EXIT_NO)
            say("  Removed: %s" % ", ".join(delete_game_files(found.mount, ctx.delete_save)))
    else:
        say("  Keeping the game files and your pet's save file (add --delete-files / --delete-save to remove them).")

    step(4, total, "Removing the bootloader")
    if ctx.fake_volume:
        say("  Fake volume: the DFU steps are never run against a fake volume.")
        return EXIT_OK
    if ctx.dry_run:
        say("  (dry run) would explain, ask for yes, eject, guide you into DFU, and run:")
        say("    mks5lboot --bl-uninst %s -p 0x%04x" % (found.model.rockbox_platform, found.model.dfu_pid))
        say("")
        say("Dry run finished: nothing was changed.")
        return EXIT_OK
    say("  This removes Rockbox's bootloader from the iPod's boot flash. Apple's own boot code is not touched,\n"
        "  so the iPod goes back to starting Apple's software by itself.")
    if not ctx.confirm("Type yes to continue:"):
        raise InstallError("Stopped. The bootloader is still installed.", EXIT_NO)
    if marker and not (ctx.delete_files or ctx.delete_save):
        marker["bootloader_installed"] = False
        marker["bootloader_attempted_at"] = None
        marker["bootloader_removed_at"] = now_iso()
        atomic_write(os.path.join(found.mount, find_ci(found.mount, MARKER_DIR) or MARKER_DIR, MARKER_NAME),
                     (json.dumps(marker, indent=2) + "\n").encode())
    ctx.host.sync()
    say("  Ejecting the iPod...")
    ctx.host.eject(found.mount)
    run_dfu(ctx, found, "--bl-uninst", bundle)
    say("")
    say("Done. The bootloader is gone; the iPod will start Apple's software.")
    return EXIT_OK

COMMANDS = ("install", "update", "uninstall", "detect", "models")

def build_parser() -> argparse.ArgumentParser:
    common = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    common.add_argument("--bundle", metavar="DIR", help="look for the game files, bootloader and mks5lboot in DIR")
    common.add_argument("--dry-run", action="store_true", help="check everything and show what would happen; change nothing")
    common.add_argument("--yes", "-y", action="store_true", help="do not ask for confirmation")
    common.add_argument("--fake-volume", metavar="DIR", help=argparse.SUPPRESS)
    common.add_argument("--fake-usb", metavar="JSON", help=argparse.SUPPRESS)
    common.add_argument("--wait-seconds", type=float, default=WAIT_DISK_SECONDS, help=argparse.SUPPRESS)

    p = argparse.ArgumentParser(prog="install", allow_abbrev=False,
                                description="Put GotchiPod on an iPod.", epilog="With no command, `install` runs.")
    p.add_argument("--version", action="version", version="GotchiPod installer " + VERSION)
    sub = p.add_subparsers(dest="command", metavar="{install,update,uninstall,detect,models}")

    s = sub.add_parser("install", parents=[common], allow_abbrev=False, help="copy the game and install the bootloader")
    s.add_argument("--skip-bootloader", action="store_true", help="only copy the game files")
    s.add_argument("--disable-rockbox", action="store_true",
                   help="if /.rockbox/rockbox.ipod exists, rename it so GotchiPod starts instead")
    s.add_argument("--reinstall-bootloader", action="store_true", help="run the bootloader step even if it looks done")
    s = sub.add_parser("update", parents=[common], allow_abbrev=False, help="copy the game files only (no DFU)")
    s.add_argument("--disable-rockbox", action="store_true", help="as for install")
    s = sub.add_parser("uninstall", parents=[common], allow_abbrev=False, help="remove the bootloader")
    s.add_argument("--delete-files", action="store_true", help="also delete rockbox.ipod and TAMAART.BIN from the iPod")
    s.add_argument("--delete-save", action="store_true", help="also delete your pet's save file (cannot be undone)")
    sub.add_parser("detect", parents=[common], allow_abbrev=False, help="show the connected iPod and whether it is supported")
    sub.add_parser("models", parents=[common], allow_abbrev=False, help="list every model and its status")
    return p

def normalise_argv(argv: List[str]) -> List[str]:
    if not argv or (argv[0].startswith("-") and argv[0] not in ("-h", "--help", "--version")):
        return ["install"] + argv
    return argv

def host_check(system: str) -> None:
    if system != "Darwin":
        raise InstallError("This installer only runs on macOS for now (this computer is %s). "
                           "Linux and Windows support is planned." % system, EXIT_HOST)

def make_ctx(args: argparse.Namespace, host: Optional[Host] = None) -> Ctx:
    dry = bool(getattr(args, "dry_run", False))
    fake_volume = getattr(args, "fake_volume", None)
    fake_usb = getattr(args, "fake_usb", None)
    if host is None:
        if fake_volume or fake_usb:
            host = FakeHost(load_fake_usb(fake_usb) if fake_usb else [])
        else:
            host = Host(allow_send=not dry)
    if fake_volume and not os.path.isdir(fake_volume):
        raise InstallError("--fake-volume: %s is not a directory." % fake_volume)
    return Ctx(host=host, bundle_dir=args.bundle, dry_run=dry, yes=args.yes,
               skip_bootloader=getattr(args, "skip_bootloader", False),
               disable_rockbox=getattr(args, "disable_rockbox", False),
               reinstall_bootloader=getattr(args, "reinstall_bootloader", False),
               delete_files=getattr(args, "delete_files", False),
               delete_save=getattr(args, "delete_save", False),
               fake_volume=os.path.abspath(fake_volume) if fake_volume else None,
               wait_seconds=args.wait_seconds)

def main(argv: Optional[List[str]] = None, host: Optional[Host] = None, system: Optional[str] = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if any(a == "--single" or a.startswith("--single=") for a in argv):
        sys.stderr.write("Error: --single is not available. It would erase Apple's boot code, and this installer "
                         "only ever installs next to it (dual boot).\n")
        return EXIT_ERROR
    try:
        args = build_parser().parse_args(normalise_argv(argv))
    except SystemExit as e:
        return EXIT_OK if e.code in (0, None) else EXIT_ERROR
    if args.command is None:
        build_parser().print_help()
        return EXIT_OK
    try:
        if args.command == "models":
            return cmd_models()
        if not getattr(args, "fake_volume", None) and not getattr(args, "fake_usb", None):
            host_check(system or platform.system())
        ctx = make_ctx(args, host)
        return {"install": cmd_install, "update": cmd_update, "uninstall": cmd_uninstall,
                "detect": cmd_detect}[args.command](ctx)
    except InstallError as e:
        if e.message:
            sys.stderr.write("\nError: %s\n" % e.message)
        return e.code
    except KeyboardInterrupt:
        sys.stderr.write("\nCancelled.\n")
        return EXIT_NO

if __name__ == "__main__":
    sys.exit(main())
