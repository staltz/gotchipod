import contextlib
import io
import json
import os
import plistlib
import shutil
import stat
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gotchipod_install as G
import models as M

REPO = os.path.dirname(os.path.dirname(HERE))
REAL_BOOTLOADER = next((p for p in (os.path.join(REPO, "vendor", "rockbox", M.NANO_3G.bootloader_file),
                                    os.path.join(REPO, "bundle", M.NANO_3G.bootloader_file))
                        if os.path.isfile(p)), "")

STUB_TOOL = """#!/bin/sh
echo "$@" >> "$(dirname "$0")/calls.log"
case "$1" in
  --mkdfu-inst|--mkdfu-uninst) for last; do :; done; echo stub > "$last"; exit 0 ;;
esac
exit 99
"""

def sysinfo_bytes(family=12, updater=26, junk=b""):
    return junk + plistlib.dumps({"FamilyID": family, "UpdaterFamilyID": updater}) + (b"\0\0" if junk else b"")

def run_main(argv, **kw):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = G.main(argv, **kw)
    return code, out.getvalue(), err.getvalue()

def snapshot(root):
    snap = {}
    for d, dirs, files in os.walk(root):
        for n in dirs:
            snap[os.path.join(d, n)] = "dir"
        for n in files:
            p = os.path.join(d, n)
            snap[p] = G.sha256_file(p)
    return snap

class Registry(unittest.TestCase):
    def test_only_the_nano_3g_is_enabled(self):
        self.assertEqual([m.id for m in M.enabled_models()], ["ipod-nano-3g"])
        for m in M.MODELS:
            if not m.enabled:
                self.assertTrue(m.reason, m.id)

    def test_reasons_follow_the_brief(self):
        self.assertIn("no screen, power or hard-disk drivers", M.CLASSIC.reason)
        self.assertEqual(M.NANO_5G.reason, "different chip, no Rockbox bootloader")
        self.assertIn("ipodpatcher", M.NANO_2G.reason)

    def test_lookups(self):
        self.assertIs(M.by_disk_pid(0x1262), M.NANO_3G)
        self.assertIs(M.by_disk_pid(0x1261), M.CLASSIC)
        self.assertIs(M.by_disk_pid(0x1267), M.NANO_7G)
        self.assertIs(M.by_disk_pid(0x1260), M.NANO_2G)
        self.assertIsNone(M.by_disk_pid(0x9999))
        self.assertIs(M.by_updater_family(26), M.NANO_3G)
        self.assertIs(M.by_updater_family(38), M.CLASSIC)
        self.assertIs(M.by_family(12), M.NANO_3G)
        self.assertIs(M.by_id("ipod-nano-3g"), M.NANO_3G)

    def test_nano_3g_and_classic_share_a_dfu_pid(self):
        both = M.by_dfu_pid(0x1223)
        self.assertEqual({m.id for m in both}, {"ipod-nano-3g", "ipod-classic"})
        self.assertTrue(M.dfu_pid_is_ambiguous(0x1223))
        self.assertFalse(M.dfu_pid_is_ambiguous(0x1225))

    def test_dfu_only_accepts_the_pid_of_the_identified_model(self):
        self.assertTrue(M.accepts_dfu_pid(M.NANO_3G, 0x1223))
        self.assertFalse(M.accepts_dfu_pid(M.NANO_3G, 0x1225))
        self.assertFalse(M.accepts_dfu_pid(M.NANO_3G, 0x1262))
        self.assertFalse(M.accepts_dfu_pid(M.CLASSIC, 0x1223))

class Identification(unittest.TestCase):
    def test_sysinfo_with_junk_before_and_after(self):
        d = G.parse_sysinfo(sysinfo_bytes(junk=b"\x00\x01garbage\n"))
        self.assertEqual(d["FamilyID"], 12)
        self.assertEqual(d["UpdaterFamilyID"], 26)
        self.assertEqual(G.parse_sysinfo(sysinfo_bytes())["UpdaterFamilyID"], 26)

    def test_sysinfo_as_a_real_nano_3g_writes_it(self):
        real = (b'<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0">\n<dict>\n'
                b'<key>FamilyID</key>\n<integer>12</integer>\n'
                b'<key>ImageSpecifications</key>\n<array>\n<key>1067</key>\n<dict>\n'
                b'<key>FormatId</key>\n<integer>1067</integer>\n</dict>\n</array>\n'
                b'<key>UpdaterFamilyID</key>\n<integer>26</integer>\n</dict>\n</plist>\n')
        with self.assertRaises(Exception):
            plistlib.loads(real)
        d = G.parse_sysinfo(real)
        self.assertEqual((d["FamilyID"], d["UpdaterFamilyID"]), (12, 26))
        self.assertIs(G.identify(0x1262, d).model, M.NANO_3G)

    def test_broken_sysinfo_is_ignored(self):
        with tempfile.TemporaryDirectory() as t:
            os.makedirs(os.path.join(t, "iPod_Control", "Device"))
            with open(os.path.join(t, "iPod_Control", "Device", "SysInfoExtended"), "wb") as f:
                f.write(b"not a plist at all")
            self.assertIsNone(G.read_sysinfo(t))
        with self.assertRaises(ValueError):
            G.parse_sysinfo(b"nothing here")

    def test_agreeing_sources_give_the_model(self):
        i = G.identify(0x1262, {"FamilyID": 12, "UpdaterFamilyID": 26})
        self.assertIs(i.model, M.NANO_3G)

    def test_one_source_is_enough(self):
        self.assertIs(G.identify(0x1262, None).model, M.NANO_3G)
        self.assertIs(G.identify(None, {"UpdaterFamilyID": 26}).model, M.NANO_3G)

    def test_disagreement_is_refused(self):
        i = G.identify(0x1262, {"UpdaterFamilyID": 31})
        self.assertIsNone(i.model)
        self.assertIn("disagree", i.problem)

    def test_enabled_model_needs_the_other_source_to_agree_not_merely_to_exist(self):
        i = G.identify(0x1262, {"FamilyID": 999, "UpdaterFamilyID": 999})
        self.assertIsNone(i.model)

    def test_unsupported_model_is_still_named(self):
        self.assertIs(G.identify(0x1261, {"UpdaterFamilyID": 24}).model, M.CLASSIC)
        self.assertIs(G.identify(0x1263, None).model, M.NANO_4G)

    def test_nothing_known(self):
        self.assertIsNone(G.identify(None, None).model)
        self.assertIsNone(G.identify(0x7777, None).model)

    def test_usb_profile_parsing_both_field_styles(self):
        old = {"SPUSBDataType": [{"_name": "USB31Bus", "_items": [
            {"_name": "Keyboard", "product_id": "0x0267", "vendor_id": "apple_vendor_id"},
            {"_name": "iPod", "product_id": "0x1262", "vendor_id": "apple_vendor_id",
             "Media": [{"volumes": [{"mount_point": "/Volumes/PIPOD", "file_system": "MS-DOS FAT32"}]}]},
            {"_name": "Other", "product_id": "0x1262", "vendor_id": "0x1234 (Someone)"}]}]}
        devs = G.parse_usb_profile(old)
        ipod = [d for d in devs if d.product_id == 0x1262]
        self.assertEqual(len(ipod), 1)
        self.assertEqual(ipod[0].mount_points, ["/Volumes/PIPOD"])
        self.assertEqual(ipod[0].file_system, "MS-DOS FAT32")
        new = {"SPUSBHostDataType": [{"_name": "Bus", "_items": [
            {"USBDeviceKeyProductID": "0x1262", "USBDeviceKeyVendorID": "0x05ac"}]}]}
        self.assertEqual([d.product_id for d in G.parse_usb_profile(new)], [0x1262])

class Safety(unittest.TestCase):
    def test_single_cannot_be_built(self):
        with self.assertRaises(G.InstallError):
            G.mks5lboot_argv("mks5lboot", "--single")
        with self.assertRaises(G.InstallError):
            G.mks5lboot_argv("mks5lboot", "--dfusend", "x.dfu")

    def test_single_is_refused_at_the_last_line_of_defence(self):
        with self.assertRaises(G.InstallError):
            G.check_tool_argv(["/x/mks5lboot", "--bl-inst", "bl.ipod", "--single"], allow_send=True)
        with self.assertRaises(G.InstallError):
            G.check_tool_argv(["/x/mks5lboot", "--dfusend", "x.dfu"], allow_send=True)
        with self.assertRaises(G.InstallError):
            G.check_tool_argv(["/x/mks5lboot", "--mkdfu-raw", "a.bin", "b.dfu"], allow_send=True)

    def test_single_on_the_command_line_is_refused(self):
        for argv in (["--single"], ["install", "--single"], ["uninstall", "--single"]):
            code, out, err = run_main(argv)
            self.assertEqual(code, G.EXIT_ERROR)
            self.assertIn("erase Apple's boot code", err)

    def test_sending_needs_a_host_that_may_send(self):
        with self.assertRaises(G.InstallError):
            G.check_tool_argv(["/x/mks5lboot", "--bl-inst", "bl.ipod", "-p", "0x1223"], allow_send=False)
        G.check_tool_argv(["/x/mks5lboot", "--bl-inst", "bl.ipod", "-p", "0x1223"], allow_send=True)
        G.check_tool_argv(["/x/mks5lboot", "--mkdfu-inst", "bl.ipod", "o.dfu"], allow_send=False)

    def test_a_host_that_may_not_send_cannot_kill_the_agent(self):
        with mock.patch("subprocess.run") as run:
            with self.assertRaises(AssertionError):
                G.Host(allow_send=False).kill_agent()
            with self.assertRaises(AssertionError):
                G.FakeHost().kill_agent()
            run.assert_not_called()

    def test_argv_shapes(self):
        self.assertEqual(G.mks5lboot_argv("t", "--bl-inst", "b", pid=0x1223), ["t", "--bl-inst", "b", "-p", "0x1223"])
        self.assertEqual(G.mks5lboot_argv("t", "--bl-uninst", "ipodnano3g", pid=0x1223),
                         ["t", "--bl-uninst", "ipodnano3g", "-p", "0x1223"])

    def test_other_hosts_exit_2(self):
        for system in ("Linux", "Windows"):
            with self.assertRaises(G.InstallError) as cm:
                G.host_check(system)
            self.assertEqual(cm.exception.code, G.EXIT_HOST)
            code, _, err = run_main(["detect"], system=system)
            self.assertEqual(code, G.EXIT_HOST)
            self.assertIn("only runs on macOS", err)
        G.host_check("Darwin")

class Wait(unittest.TestCase):
    class Scripted(G.Host):
        def __init__(self, script):
            super().__init__(allow_send=True)
            self.script, self.kills, self.polls = script, 0, 0

        def kill_agent(self):
            self.kills += 1

        def apple_usb_pids(self):
            self.polls += 1
            return self.script(self.polls)

    def ctx(self, host, **kw):
        clock = {"t": 0.0}

        def sleep(s):
            clock["t"] += s
        return G.Ctx(host=host, sleep=sleep, monotonic=lambda: clock["t"], **kw)

    def test_catches_dfu_and_kills_the_agent_about_once_a_second(self):
        h = self.Scripted(lambda n: [0x1262] if n < 31 else [0x1223])
        pid = G.wait_for_dfu(self.ctx(h), M.NANO_3G)
        self.assertEqual(pid, 0x1223)
        self.assertTrue(5 <= h.kills <= 8, h.kills)

    def test_other_dfu_pid_is_not_accepted_and_it_times_out(self):
        h = self.Scripted(lambda n: [0x1225])
        with self.assertRaises(G.InstallError) as cm:
            G.wait_for_dfu(self.ctx(h, dfu_seconds=10), M.NANO_3G)
        self.assertEqual(cm.exception.code, G.EXIT_NO)

    def test_macos_winning_the_race_is_reported(self):
        h = self.Scripted(lambda n: [0x1242] if n < 5 else [0x1223])
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(G.wait_for_dfu(self.ctx(h), M.NANO_3G), 0x1223)
        self.assertIn("macOS grabbed the iPod", out.getvalue())

@unittest.skipUnless(os.path.isfile(REAL_BOOTLOADER), "vendor/rockbox bootloader not present")
class Installing(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix="gotchipod-test-")
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.bundle = os.path.join(self.tmp, "bundle")
        self.vol = os.path.join(self.tmp, "vol")
        os.makedirs(self.bundle)
        os.makedirs(os.path.join(self.vol, "iPod_Control", "Device"))
        with open(os.path.join(self.vol, "iPod_Control", "Device", "SysInfoExtended"), "wb") as f:
            f.write(sysinfo_bytes(junk=b"junk\n"))
        with open(os.path.join(self.bundle, "rockbox.ipod"), "wb") as f:
            f.write(os.urandom(300000))
        with open(os.path.join(self.bundle, "TAMAART.BIN"), "wb") as f:
            f.write(b"TAMART1\0" + os.urandom(100000))
        shutil.copy(REAL_BOOTLOADER, self.bundle)
        tool = os.path.join(self.bundle, "mks5lboot")
        with open(tool, "w") as f:
            f.write(STUB_TOOL)
        os.chmod(tool, os.stat(tool).st_mode | stat.S_IXUSR)
        self.calls = os.path.join(self.bundle, "calls.log")

    def args(self, *extra):
        return ["--fake-volume", self.vol, "--bundle", self.bundle] + list(extra)

    def tool_calls(self):
        if not os.path.exists(self.calls):
            return []
        with open(self.calls) as f:
            return f.read().splitlines()

    def read(self, name):
        with open(os.path.join(self.vol, name), "rb") as f:
            return f.read()

    def read_bundle(self, name):
        with open(os.path.join(self.bundle, name), "rb") as f:
            return f.read()

    def test_install_copies_verifies_and_writes_marker(self):
        code, out, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, 0, out + err)
        for n in ("rockbox.ipod", "TAMAART.BIN"):
            self.assertEqual(self.read(n), self.read_bundle(n))
        save = self.read("TAMASAVE.BIN")
        self.assertEqual(len(save), 16384)
        self.assertTrue(save.startswith(b"TAMASAVEFILE-V1\nWRITE=ON\n"))
        self.assertEqual(set(save[len(b"TAMASAVEFILE-V1\nWRITE=ON\n"):]), {0})
        marker = json.loads(self.read(".gotchipod/install.json"))
        self.assertEqual(marker["model"], "ipod-nano-3g")
        self.assertFalse(marker["bootloader_installed"])
        self.assertEqual(marker["files"]["rockbox.ipod"]["sha256"], G.sha256_file(os.path.join(self.bundle, "rockbox.ipod")))
        self.assertEqual([e for e in os.listdir(self.vol) if e.startswith(G.TMP_PREFIX)], [])

    def test_second_install_leaves_unchanged_files_alone(self):
        run_main(["install"] + self.args("--skip-bootloader"))
        code, out, _ = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, 0)
        self.assertEqual(out.count("already up to date"), 2)

    def test_existing_save_file_is_never_overwritten(self):
        mine = b"MY PET" * 100
        with open(os.path.join(self.vol, "tamasave.bin"), "wb") as f:
            f.write(mine)
        for cmd in ("install", "update"):
            code, out, err = run_main([cmd] + self.args("--skip-bootloader") if cmd == "install" else [cmd] + self.args())
            self.assertEqual(code, 0, out + err)
        self.assertEqual(self.read("tamasave.bin"), mine)
        self.assertEqual(len([e for e in os.listdir(self.vol) if e.lower() == "tamasave.bin"]), 1)
        self.assertEqual(G.ensure_save_file(self.vol, dry_run=False), "kept")
        self.assertEqual(self.read("tamasave.bin"), mine)

    def test_save_file_is_created_when_absent(self):
        self.assertEqual(G.ensure_save_file(self.vol, dry_run=True), "would create")
        self.assertFalse(os.path.exists(os.path.join(self.vol, "TAMASAVE.BIN")))
        self.assertEqual(G.ensure_save_file(self.vol, dry_run=False), "created")
        self.assertEqual(os.path.getsize(os.path.join(self.vol, "TAMASAVE.BIN")), 16384)

    def test_copy_goes_through_a_temp_name_then_rename(self):
        src = os.path.join(self.bundle, "rockbox.ipod")
        digest = G.sha256_file(src)
        seen = {}
        real_replace = os.replace

        def spy(a, b):
            seen["tmp_existed"] = os.path.exists(a) and os.path.basename(a).startswith(G.TMP_PREFIX)
            seen["final_existed_before"] = os.path.exists(b)
            seen["tmp_complete"] = G.sha256_file(a) == digest
            return real_replace(a, b)
        with mock.patch("os.replace", spy):
            self.assertEqual(G.copy_verified(src, self.vol, "rockbox.ipod", digest), "copied")
        self.assertEqual(seen, {"tmp_existed": True, "final_existed_before": False, "tmp_complete": True})

    def test_failed_verification_leaves_the_old_file_and_no_temp(self):
        src = os.path.join(self.bundle, "rockbox.ipod")
        old = b"old image"
        with open(os.path.join(self.vol, "rockbox.ipod"), "wb") as f:
            f.write(old)
        with self.assertRaises(G.InstallError):
            G.copy_verified(src, self.vol, "rockbox.ipod", "0" * 64)
        self.assertEqual(self.read("rockbox.ipod"), old)
        self.assertEqual([e for e in os.listdir(self.vol) if e.startswith(G.TMP_PREFIX)], [])

    def test_failed_write_leaves_no_half_file_under_the_real_name(self):
        src = os.path.join(self.bundle, "rockbox.ipod")
        with mock.patch.object(G, "_full_sync", side_effect=OSError("disk full")):
            with self.assertRaises(G.InstallError):
                G.copy_verified(src, self.vol, "rockbox.ipod", G.sha256_file(src))
        self.assertFalse(os.path.exists(os.path.join(self.vol, "rockbox.ipod")))
        self.assertEqual([e for e in os.listdir(self.vol) if e.startswith(G.TMP_PREFIX)], [])

    def test_existing_rockbox_install_stops_the_install(self):
        os.makedirs(os.path.join(self.vol, ".rockbox"))
        rb = os.path.join(self.vol, ".rockbox", "rockbox.ipod")
        with open(rb, "wb") as f:
            f.write(b"real rockbox")
        code, out, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("--disable-rockbox", err)
        self.assertTrue(os.path.exists(rb))
        self.assertFalse(os.path.exists(os.path.join(self.vol, "rockbox.ipod")))

    def test_disable_rockbox_renames_it(self):
        os.makedirs(os.path.join(self.vol, ".rockbox"))
        rb = os.path.join(self.vol, ".rockbox", "rockbox.ipod")
        with open(rb, "wb") as f:
            f.write(b"real rockbox")
        code, out, err = run_main(["install"] + self.args("--skip-bootloader", "--disable-rockbox"))
        self.assertEqual(code, 0, out + err)
        self.assertFalse(os.path.exists(rb))
        self.assertEqual(self.read(".rockbox/rockbox.ipod.gotchipod-disabled"), b"real rockbox")
        self.assertTrue(os.path.exists(os.path.join(self.vol, "rockbox.ipod")))

    def test_unsupported_model_exits_3_and_touches_nothing(self):
        for family, usb, name in ((24, None, "classic"), (31, None, "4th generation")):
            with open(os.path.join(self.vol, "iPod_Control", "Device", "SysInfoExtended"), "wb") as f:
                f.write(sysinfo_bytes(family=0, updater=family))
            before = snapshot(self.vol)
            code, out, err = run_main(["install"] + self.args())
            self.assertEqual(code, G.EXIT_DEVICE, out + err)
            self.assertIn(name, err)
            self.assertIn("because", err)
            self.assertEqual(snapshot(self.vol), before)
        self.assertEqual([c for c in self.tool_calls() if "bl-inst" in c], [])

    def test_unsupported_by_usb_id_and_disagreement(self):
        usb = '[{"product_id": "0x1261", "mount_point": "%s"}]' % self.vol
        code, out, err = run_main(["install"] + self.args("--fake-usb", usb))
        self.assertEqual(code, G.EXIT_DEVICE, out + err)
        self.assertIn("disagree", err)
        usb = '[{"product_id": "0x1262"}]'
        code, out, err = run_main(["install"] + self.args("--fake-usb", usb, "--skip-bootloader"))
        self.assertEqual(code, 0, out + err)

    def test_unknown_device_exits_3(self):
        os.remove(os.path.join(self.vol, "iPod_Control", "Device", "SysInfoExtended"))
        code, _, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, G.EXIT_DEVICE)
        self.assertIn("cannot identify", err)

    def test_dry_run_changes_nothing_and_never_sends(self):
        os.makedirs(os.path.join(self.vol, ".rockbox"))
        with open(os.path.join(self.vol, ".rockbox", "rockbox.ipod"), "wb") as f:
            f.write(b"x")
        before_vol, before_bundle = snapshot(self.vol), snapshot(self.bundle)
        with mock.patch.object(G.Host, "run_streaming") as stream, mock.patch.object(G.Host, "kill_agent") as kill:
            code, out, err = run_main(["--dry-run"] + self.args("--disable-rockbox"))
            code2, out2, err2 = run_main(["uninstall", "--dry-run", "--delete-save"] + self.args())
        self.assertEqual((code, code2), (0, 0), out + err + out2 + err2)
        stream.assert_not_called()
        kill.assert_not_called()
        self.assertEqual(snapshot(self.vol), before_vol)
        after = snapshot(self.bundle)
        after.pop(self.calls, None)
        before_bundle.pop(self.calls, None)
        self.assertEqual(after, before_bundle)
        self.assertIn("would copy", out)
        self.assertIn("mks5lboot --bl-inst", out)
        for call in self.tool_calls():
            self.assertTrue(call.startswith("--mkdfu-"), call)

    def test_dry_run_with_nothing_attached_exits_0(self):
        with mock.patch.object(G.Host, "usb_devices", return_value=[]), \
                mock.patch.object(G.Host, "volume_mounts", return_value=[]), \
                mock.patch.object(G.Host, "apple_usb_pids", return_value=[]):
            code, out, err = run_main(["--dry-run", "--bundle", self.bundle])
        self.assertEqual(code, 0, out + err)
        self.assertIn("No iPod in disk mode", out)

    def test_nothing_attached_times_out_with_4(self):
        with mock.patch.object(G.Host, "usb_devices", return_value=[]), \
                mock.patch.object(G.Host, "volume_mounts", return_value=[]), \
                mock.patch.object(G.Host, "apple_usb_pids", return_value=[]), \
                mock.patch("time.sleep"):
            code, out, err = run_main(["install", "--bundle", self.bundle, "--skip-bootloader", "--wait-seconds", "0"])
        self.assertEqual(code, G.EXIT_NO)

    def test_two_ipods_are_refused(self):
        devs = [G.UsbDevice(0x1262, "a", ["/x"]), G.UsbDevice(0x1262, "b", ["/y"])]
        with mock.patch.object(G.Host, "usb_devices", return_value=devs):
            code, out, err = run_main(["install", "--bundle", self.bundle, "--skip-bootloader"], system="Darwin")
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("only one", err)

    def test_fake_volume_never_reaches_dfu(self):
        code, out, err = run_main(["install", "--yes"] + self.args())
        self.assertEqual(code, 0, out + err)
        self.assertIn("never run against a fake volume", out)
        self.assertEqual(self.tool_calls(), [])

    def test_bad_bootloader_hash_is_refused(self):
        with open(os.path.join(self.bundle, M.NANO_3G.bootloader_file), "ab") as f:
            f.write(b"x")
        code, out, err = run_main(["install"] + self.args())
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("SHA-256 mismatch", err)
        self.assertEqual(os.listdir(self.vol), ["iPod_Control"])

    def test_manifest_is_enforced(self):
        files = {n: {"sha256": G.sha256_file(os.path.join(self.bundle, n))}
                 for n in ("rockbox.ipod", "TAMAART.BIN", M.NANO_3G.bootloader_file)}
        with open(os.path.join(self.bundle, "manifest.json"), "w") as f:
            json.dump({"files": files}, f)
        code, out, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, 0, out + err)
        with open(os.path.join(self.bundle, "TAMAART.BIN"), "ab") as f:
            f.write(b"tampered")
        code, out, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("manifest", err)

    def test_missing_game_files_say_how_to_build(self):
        os.remove(os.path.join(self.bundle, "TAMAART.BIN"))
        code, _, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("TAMAART.BIN", err)

    def test_not_enough_space(self):
        with mock.patch("shutil.disk_usage", return_value=shutil._ntuple_diskusage(100, 99, 1)):
            code, _, err = run_main(["install"] + self.args("--skip-bootloader"))
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("free", err)

    def test_attempted_bootloader_is_remembered_and_promoted(self):
        run_main(["install"] + self.args("--skip-bootloader"))
        path = os.path.join(self.vol, ".gotchipod", "install.json")
        with open(path) as f:
            m = json.load(f)
        m["bootloader_attempted_at"] = "2026-12-03T20:00:00+0000"
        with open(path, "w") as f:
            json.dump(m, f)
        code, out, err = run_main(["install", "--yes"] + self.args())
        self.assertEqual(code, 0, out + err)
        self.assertIn("started on this iPod on 2026-12-03", out)
        self.assertTrue(json.loads(self.read(".gotchipod/install.json"))["bootloader_installed"])

    def test_detect_with_fake_volume(self):
        code, out, err = run_main(["detect", "--fake-volume", self.vol])
        self.assertEqual(code, 0, out + err)
        self.assertIn("nano 3rd generation", out)
        self.assertIn("Supported: yes", out)

    def test_uninstall_keeps_the_save_unless_told(self):
        run_main(["install"] + self.args("--skip-bootloader"))
        code, out, err = run_main(["uninstall", "--delete-files", "--yes"] + self.args())
        self.assertEqual(code, 0, out + err)
        self.assertFalse(os.path.exists(os.path.join(self.vol, "rockbox.ipod")))
        self.assertFalse(os.path.exists(os.path.join(self.vol, "TAMAART.BIN")))
        self.assertTrue(os.path.exists(os.path.join(self.vol, "TAMASAVE.BIN")))
        code, out, err = run_main(["uninstall", "--delete-save", "--yes"] + self.args())
        self.assertEqual(code, 0, out + err)
        self.assertFalse(os.path.exists(os.path.join(self.vol, "TAMASAVE.BIN")))
        self.assertEqual([c for c in self.tool_calls() if "--bl-" in c], [])

    def test_full_install_orders_marker_eject_and_dfu_and_never_uses_single(self):
        events = []
        vol, bundle_dir = self.vol, self.bundle

        class Scripted(G.Host):
            def __init__(self):
                super().__init__(allow_send=True)

            def usb_devices(self):
                return [G.UsbDevice(0x1262, "iPod", [vol], "MS-DOS FAT32")]

            def volume_mounts(self):
                return []

            def apple_usb_pids(self):
                return [0x1223]

            def kill_agent(self):
                events.append("kill")

            def sync(self):
                pass

            def eject(self, mount):
                events.append("eject")
                return True

            def run_streaming(self, argv, prefix="    | "):
                G.check_tool_argv(argv, self.allow_send)
                with open(os.path.join(vol, ".gotchipod", "install.json")) as f:
                    events.append(("send", argv, json.load(f)))
                return 0

        host = Scripted()
        with mock.patch.object(G, "wait_for_game", return_value=True):
            code, out, err = run_main(["install", "--yes", "--bundle", bundle_dir], host=host, system="Darwin")
        self.assertEqual(code, 0, out + err)
        kinds = [e if isinstance(e, str) else "send" for e in events]
        self.assertEqual(kinds, ["eject", "kill", "send"])
        argv, marker_at_send = events[2][1], events[2][2]
        self.assertEqual(argv[1:], ["--bl-inst", os.path.join(bundle_dir, M.NANO_3G.bootloader_file), "-p", "0x1223"])
        self.assertNotIn("--single", argv)
        self.assertFalse(marker_at_send["bootloader_installed"])
        self.assertTrue(marker_at_send["bootloader_attempted_at"])
        self.assertEqual(self.read("rockbox.ipod"), self.read_bundle("rockbox.ipod"))

    def test_dfu_install_only_waits_for_usb_game_on_usb1_builds(self):
        vol, bundle_dir = self.vol, self.bundle

        class Scripted(G.Host):
            def __init__(self):
                super().__init__(allow_send=True)

            def usb_devices(self):
                return [G.UsbDevice(0x1262, "iPod", [vol], "MS-DOS FAT32")]

            def volume_mounts(self):
                return []

            def apple_usb_pids(self):
                return [0x1223]

            def kill_agent(self):
                pass

            def sync(self):
                pass

            def eject(self, mount):
                return True

            def run_streaming(self, argv, prefix="    | "):
                return 0

        for tag, expect_wait in (("usb0", False), ("usb1", True)):
            with open(os.path.join(bundle_dir, "rockbox.ipod"), "wb") as f:
                f.write(os.urandom(1000) + ("tama-os abc123-saverw-%s\0" % tag).encode() + os.urandom(300000))
            for p in (os.path.join(vol, ".gotchipod"), os.path.join(vol, "rockbox.ipod")):
                if os.path.isdir(p):
                    shutil.rmtree(p)
                elif os.path.exists(p):
                    os.remove(p)
            with mock.patch.object(G, "wait_for_game", return_value=True) as w:
                code, out, err = run_main(["install", "--yes", "--bundle", bundle_dir], host=Scripted(), system="Darwin")
            self.assertEqual(code, 0, out + err)
            self.assertEqual(w.called, expect_wait, tag)

    def test_failed_dfu_send_is_an_error_with_a_way_forward(self):
        vol = self.vol

        class Failing(G.Host):
            def usb_devices(self):
                return [G.UsbDevice(0x1262, "iPod", [vol], "MS-DOS FAT32")]

            def volume_mounts(self):
                return []

            def apple_usb_pids(self):
                return [0x1223]

            def kill_agent(self):
                pass

            def sync(self):
                pass

            def eject(self, mount):
                return True

            def run_streaming(self, argv, prefix=""):
                return 1
        code, out, err = run_main(["install", "--yes", "--bundle", self.bundle], host=Failing(), system="Darwin")
        self.assertEqual(code, G.EXIT_ERROR)
        self.assertIn("--reinstall-bootloader", err)

    def test_declining_the_prompt_exits_4(self):
        ctx = G.Ctx(host=G.FakeHost(), ask=lambda p: "no")
        self.assertFalse(ctx.confirm("Type yes to continue:"))
        ctx = G.Ctx(host=G.FakeHost(), ask=lambda p: " Yes ")
        self.assertTrue(ctx.confirm("Type yes to continue:"))
        def eof(p):
            raise EOFError
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertFalse(G.Ctx(host=G.FakeHost(), ask=eof).confirm("x"))

    def _install_with_answer(self, answer, preexisting):
        if preexisting:
            with open(os.path.join(self.vol, "rockbox.ipod"), "wb") as f:
                f.write(b"old" + b"tama-os old-build-usb1\0" + os.urandom(1000))
        host = G.FakeHost([G.UsbDevice(0x1262, "iPod", [self.vol], "MS-DOS FAT32")])
        asked = []
        ctx = G.Ctx(host=host, bundle_dir=self.bundle, sleep=lambda s: None,
                    ask=lambda prompt: asked.append(prompt) or answer)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            try:
                code = G.cmd_install(ctx)
            except G.InstallError as e:
                code = e.code
        return code, asked, out.getvalue()

    def test_a_plain_false_marker_is_unknown_but_uninstall_false_is_not(self):
        ctx = G.Ctx(host=G.FakeHost())
        self.assertIsNone(G.bootloader_state(ctx, {"bootloader_installed": False}))
        self.assertFalse(G.bootloader_state(ctx, {"bootloader_installed": False, "bootloader_removed_at": "x"}))
        self.assertTrue(G.bootloader_state(ctx, {"bootloader_installed": True}))
        self.assertIsNone(G.bootloader_state(ctx, None))

    def test_update_keeps_the_bootloader_unknown_and_install_then_asks(self):
        with open(os.path.join(self.bundle, "rockbox.ipod"), "wb") as f:
            f.write(os.urandom(1000) + b"tama-os new-build-usb1\0" + os.urandom(1000))
        code, out, err = run_main(["update"] + self.args())
        self.assertEqual(code, 0, out + err)
        with open(os.path.join(self.vol, ".gotchipod", "install.json")) as f:
            self.assertIsNone(json.load(f)["bootloader_installed"])
        code, asked, text = self._install_with_answer("yes", preexisting=False)
        self.assertEqual(code, 0, text)
        self.assertTrue(any("Does GotchiPod start" in a for a in asked), asked)

    def test_existing_gotchipod_files_ask_before_flashing(self):
        code, asked, text = self._install_with_answer("yes", preexisting=True)
        self.assertEqual(code, 0, text)
        self.assertTrue(any("Does GotchiPod start" in a for a in asked), asked)
        self.assertFalse(any("--bl-inst" in c for c in self.tool_calls()))
        with open(os.path.join(self.vol, ".gotchipod", "install.json")) as f:
            self.assertTrue(json.load(f)["bootloader_installed"])

    def test_fresh_ipod_is_not_mistaken_for_one_with_gotchipod(self):
        code, asked, text = self._install_with_answer("no", preexisting=False)
        self.assertFalse(any("Does GotchiPod start" in a for a in asked), asked)
        self.assertTrue(any("Type yes to continue" in a for a in asked), asked)
        self.assertEqual(code, G.EXIT_NO, text)

    def test_running_game_proves_the_bootloader_and_skips_dfu(self):
        vol = self.vol

        class Host(G.FakeHost):
            scans = 0

            def usb_devices(self):
                Host.scans += 1
                return [] if Host.scans == 1 else [G.UsbDevice(0x1262, "iPod", [vol], "MS-DOS FAT32")]

        host = Host()
        host.game = "tama-os cb82281-saverw-usb1 Dec  3 2026 17:04:13"
        ctx = G.Ctx(host=host, bundle_dir=self.bundle, yes=True, sleep=lambda s: None)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(G.cmd_install(ctx), 0)
        text = out.getvalue()
        self.assertIn("GotchiPod is running", text)
        self.assertIn("Already installed", text)
        self.assertFalse(any("--bl-inst" in c for c in self.tool_calls()), self.tool_calls())
        with open(os.path.join(vol, ".gotchipod", "install.json")) as f:
            self.assertTrue(json.load(f)["bootloader_installed"])

    def test_detect_reports_a_running_game(self):
        host = G.FakeHost()
        host.game = "tama-os cb82281-saverw-usb1 Dec  3 2026 17:04:13"
        ctx = G.Ctx(host=host, bundle_dir=self.bundle)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(G.cmd_detect(ctx), 0)
        self.assertIn("cb82281-saverw-usb1", out.getvalue())
        self.assertIn("disk mode", out.getvalue())

    def test_build_id_is_read_from_the_image(self):
        img = os.path.join(self.tmp, "img")
        with open(img, "wb") as f:
            f.write(os.urandom(1000) + b"tama-os abc123-saverw-usb1\0 Dec" + os.urandom(1000))
        self.assertEqual(G.build_id(img), "abc123-saverw-usb1")
        self.assertTrue(G.build_has_usb(img))
        self.assertEqual(G.game_build("tama-os abc123-saverw-usb1 Dec  3 2026"), "abc123-saverw-usb1")
        with open(img, "wb") as f:
            f.write(os.urandom(1000) + b"tama-os abc123-saverw-usb0\0 Dec" + os.urandom(1000))
        self.assertEqual(G.build_id(img), "abc123-saverw-usb0")
        self.assertFalse(G.build_has_usb(img))

class CommandLine(unittest.TestCase):
    def test_no_command_means_install(self):
        self.assertEqual(G.normalise_argv([]), ["install"])
        self.assertEqual(G.normalise_argv(["--dry-run"]), ["install", "--dry-run"])
        self.assertEqual(G.normalise_argv(["update", "--yes"]), ["update", "--yes"])
        self.assertEqual(G.normalise_argv(["--help"]), ["--help"])

    def test_usage_errors_are_exit_1_not_2(self):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(run_main(["bogus"])[0], G.EXIT_ERROR)
            self.assertEqual(run_main(["install", "--nonsense"])[0], G.EXIT_ERROR)
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(G.main(["--help"]), 0)

    def test_models_lists_everything(self):
        code, out, _ = run_main(["models"])
        self.assertEqual(code, 0)
        for m in M.MODELS:
            self.assertIn(m.name, out)
        self.assertIn("different chip, no Rockbox bootloader", out)

if __name__ == "__main__":
    unittest.main()
