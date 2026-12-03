#!/usr/bin/env python3
import os, re, subprocess, sys, shutil, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
BIN = os.path.join(ROOT, "build", "savetest")
args = [a for a in sys.argv[1:] if not a.startswith("--")]
QUICK = "--quick" in sys.argv
WORK = args[0] if args else tempfile.mkdtemp(prefix="savetest.")
os.makedirs(WORK, exist_ok=True)
fails = 0
checks = 0

def check(cond, msg):
    global fails, checks
    checks += 1
    if not cond:
        fails += 1
        print("FAIL:", msg)
    elif os.environ.get("VERBOSE"):
        print("ok:  ", msg)

def run(d, chip, *a, rc=None):
    p = subprocess.run([BIN, d, str(chip)] + list(a), capture_output=True, text=True)
    if rc is not None and p.returncode != rc:
        check(False, "rc %d != %d for %s\n%s%s" % (p.returncode, rc, a, p.stdout, p.stderr))
    return p.returncode, p.stdout, p.stderr

def field(out, tag):
    m = re.search(r"^%s (.*)$" % tag, out, re.M)
    return m.group(1) if m else None

def make_dev(name, chip=0, **disk):
    d = os.path.join(WORK, name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    img = os.path.join(WORK, name + ".img")
    cmd = [sys.executable, "-I", os.path.join(HERE, "mkdisk.py"), img]
    for k, v in disk.items():
        if v is True:
            cmd.append("--" + k.replace("_", "-"))
        else:
            cmd += ["--" + k.replace("_", "-"), str(v)]
    subprocess.run(cmd, check=True, capture_output=True)
    run(d, chip, "mkfs", rc=0)
    os.environ["MOCK_VALIDATED"] = "1"
    run(d, chip, "populate", img, rc=0)
    del os.environ["MOCK_VALIDATED"]
    os.remove(img)
    return d

def clone(src, dst):
    shutil.rmtree(dst, ignore_errors=True)
    subprocess.run(["cp", "-c", "-R", src, dst], check=True)

def file_sectors(d, chip):
    _, o, _ = run(d, chip, "boot", "ro", "filesectors")
    m = re.search(r"FILESECTORS rc=(-?\d+)(.*)", o)
    return int(m.group(1)), [int(x) for x in m.group(2).split()]

def hashall(d, chip):
    _, o, _ = run(d, chip, "boot", "ro", "hashall")
    return field(o, "HASHALL")

def lib(n, s):
    return None

def scenario_basic(chip, tag, **disk):
    d = make_dev("dev_" + tag, chip, **disk)
    rc, secs = file_sectors(d, chip)
    check(rc == 0 and len(secs) == 8, "%s: file found (%s)" % (tag, secs[:3]))
    if rc:
        return
    h0 = hashall(d, chip)
    _, o, _ = run(d, chip, "boot", "ro", "status", "load", "ops", "store:50:1", "ops")
    check("report-only" in o and "LOAD 0" in o, "%s: ro boot reports, loads nothing: %s" % (tag, field(o, "STATUS")))
    check(re.findall(r"progs=0 erases=0", o) == ["progs=0 erases=0"] * 2, "%s: ro boot programs/erases nothing" % tag)
    check(hashall(d, chip) == h0, "%s: ro boot leaves the disk unchanged" % tag)
    seq = [(104, 1), (2900, 2), (3000, 3), (50, 4), (6128, 5)]
    stored = []
    t = 0
    for n, seed in seq:
        _, o, _ = run(d, chip, "boot", "rw", "advance:%d" % (700000 * (t + 1)), "store:%d:%d" % (n, seed), "ops")
        m = re.search(r"STORE \d+ ([0-9a-f]+) -> (\d+)", o)
        check(m and m.group(2) == "1", "%s: store %d bytes written: %s" % (tag, n, o.strip().splitlines()[-2:]))
        stored.append(m.group(1))
        check("violations=0 panicked=0 refused=0" in o, "%s: no mock violations/panic/guard refusals" % tag)
        t += 1
        _, o, _ = run(d, chip, "boot", "ro", "load", "status")
        check(field(o, "LOAD") == "%d %s" % (n, m.group(1)), "%s: reload after store %d matches (%s)" % (tag, t, field(o, "LOAD")))
        want = "A#%d" % (t if t % 2 else t - 1) if False else None
    _, o, _ = run(d, chip, "boot", "ro", "status")
    check(re.search(r"A#[45]", o) and re.search(r"B#[45]", o), "%s: both slots in use, sequence 4/5: %s" % (tag, field(o, "STATUS")))
    _, o, _ = run(d, chip, "boot", "rw", "advance:700000", "store:77:9", "written")
    w = [int(x) for x in field(o, "WRITTEN").split()]
    ok = set()
    for off in secs[1:7]:
        ok.add(off // 2048); ok.add((off + 2047) // 2048)
    check(w and all(x in ok for x in w), "%s: only slot sectors written: %s of %s" % (tag, w, sorted(ok)))
    check(hashall(d, chip) == h0, "%s: the rest of the disk is byte-identical" % tag)
    return d

def scenario_rate(chip=0):
    d = make_dev("dev_rate", chip)
    _, o, _ = run(d, chip, "boot", "rw", "store:100:1", "store:100:2", "advance:1000", "flush:0",
                  "advance:119000", "flush:0", "store:100:3", "advance:599000", "store:100:3", "advance:2000", "store:100:3")
    r = re.findall(r"-> (-?\d+)", o)
    check(r == ["1", "0", "0", "1", "0", "0", "1"],
          "rate: first save at once, then queued; flush under 2 min does nothing, after 2 min writes; next store waits 10 min (%s)" % r)
    _, o, _ = run(d, chip, "boot", "rw", "advance:900000", "store:100:3", "ops")
    check("-> 0" in o and "progs=0 erases=0" in o, "rate: unchanged blob is not rewritten: %s" % o.strip().splitlines()[-2:])
    _, o, _ = run(d, chip, "boot", "rw", "store:100:7", "store:100:8", "flush", "flush")
    r = re.findall(r"-> (-?\d+)", o)
    check(r == ["1", "0", "1", "0"], "rate: forced flush writes the queue once (%s)" % r)

def scenario_failures():
    d = make_dev("dev_nofile", 0, nofile=True)
    _, o, _ = run(d, 0, "boot", "rw", "store:10:1", "status", "ops")
    check("file not found" in o and "progs=0 erases=0" in o, "no file: saving off, nothing written: %s" % field(o, "STATUS"))
    d = make_dev("dev_size", 0, size=8192)
    _, o, _ = run(d, 0, "boot", "rw", "store:10:1", "status", "ops")
    check("wrong file size" in o and "progs=0 erases=0" in o, "wrong size: %s" % field(o, "STATUS"))
    d = make_dev("dev_hdr", 0, header="NOTOURSFILE-V1xx")
    _, o, _ = run(d, 0, "boot", "rw", "store:10:1", "status", "ops")
    check("bad file header" in o and "progs=0 erases=0" in o, "bad header: %s" % field(o, "STATUS"))
    d = make_dev("dev_flag", 0, flag="NO")
    _, o, _ = run(d, 0, "boot", "rw", "store:10:1", "status", "ops")
    check("WRITE=NO" in o and "progs=0 erases=0" in o, "file says WRITE=NO: %s" % field(o, "STATUS"))
    d = make_dev("dev_chip", 3)
    _, o, _ = run(d, 3, "boot", "rw", "store:10:1", "status", "ops")
    check("not validated" in o and "progs=0 erases=0" in o, "unvalidated chip stays read-only: %s" % field(o, "STATUS"))
    d = os.path.join(WORK, "dev_empty")
    shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    _, o, _ = run(d, 0, "boot", "rw", "status", "ops")
    check("Save off" in o and "progs=0 erases=0" in o, "unformatted medium: saving off, nothing written: %s" % field(o, "STATUS"))

def scenario_corrupt():
    d = make_dev("dev_corrupt", 0)
    run(d, 0, "boot", "rw", "advance:1", "store:300:1")
    run(d, 0, "boot", "rw", "advance:1", "store:300:2")
    run(d, 0, "boot", "rw", "advance:1", "store:300:3")
    _, o, _ = run(d, 0, "boot", "ro", "load", "status")
    h3 = field(o, "LOAD")
    run(d, 0, "boot", "rw", "corrupt:1")
    _, o, _ = run(d, 0, "boot", "ro", "load", "status")
    check(field(o, "LOAD") != h3 and field(o, "LOAD").startswith("300"), "corrupt newest slot: falls back to the older one (%s)" % field(o, "STATUS"))
    run(d, 0, "boot", "rw", "corrupt:4")
    _, o, _ = run(d, 0, "boot", "ro", "load")
    check(field(o, "LOAD").startswith("0 "), "both slots corrupt: loads nothing")
    _, o, _ = run(d, 0, "boot", "rw", "advance:1", "store:300:7", "load")
    check("-> 1" in o, "both corrupt: a new save still goes out")

def scenario_powercut(chip, tag, torn=False, stride=1):
    base = make_dev("pc_base_" + tag, chip)
    run(base, chip, "boot", "rw", "advance:1", "store:1500:11", rc=0)
    _, o, _ = run(base, chip, "boot", "ro", "load")
    h_old = field(o, "LOAD")
    probe = os.path.join(WORK, "pc_probe")
    clone(base, probe)
    _, o, _ = run(probe, chip, "boot", "rw", "advance:700000", "store:1700:12", "ops")
    m = re.search(r"progs=(\d+) erases=(\d+)", o)
    nops = int(m.group(1)) + int(m.group(2))
    h_new = field(run(probe, chip, "boot", "ro", "load")[1], "LOAD")
    check(h_old != h_new, "%s: probe: old and new save differ" % tag)
    bad = 0
    seen_old = seen_new = 0
    cut = os.path.join(WORK, "pc_cut")
    pts = list(range(1, nops + 2, stride))
    for n in pts:
        clone(base, cut)
        rc, o, _ = run(cut, chip, "boot", "rw", "advance:700000", ("torn:%d" if torn else "cut:%d") % n, "store:1700:12")
        _, o, _ = run(cut, chip, "boot", "ro", "load", "status", ("ops"))
        got = field(o, "LOAD")
        if got == h_old: seen_old += 1
        elif got == h_new: seen_new += 1
        else:
            bad += 1
            print("   cut at op %d (rc %d): loaded %s, status %s" % (n, rc, got, field(o, "STATUS")))
        if "violations=0" not in o:
            bad += 1; print("   cut at op %d: mock violation" % n)
        _, o2, _ = run(cut, chip, "boot", "rw", "load", "ops")
        if rc == 77 and not ("progs=0 erases=0" in o2 and field(o2, "LOAD") == got and ("restored=1" in o2 or got == h_old)):
            bad += 1; print("   cut at op %d: rw boot after the cut: %s" % (n, o2.strip().replace("\n", " | ")))
    check(bad == 0, "%s: power cut at each of %d points: always the old or the new save (old %d, new %d, bad %d)" % (tag, len(pts), seen_old, seen_new, bad))
    shutil.rmtree(cut, ignore_errors=True)
    shutil.rmtree(probe, ignore_errors=True)

def fnv32(b):
    h = 2166136261
    for x in b:
        h = ((h ^ x) * 16777619) & 0xFFFFFFFF
    return "%08x" % h

def scenario_art(chip, tag, size=700000, **disk):
    d = make_dev("dev_art_" + tag, chip, art_size=size, **disk)
    want = fnv32(open(os.path.join(WORK, "dev_art_" + tag + ".img.art"), "rb").read()) if os.path.exists(os.path.join(WORK, "dev_art_" + tag + ".img.art")) else None
    h0 = hashall(d, chip)
    for chunk, mis in ((8192, 0), (2048, 0), (8192, 4), (1000, 1), (500000, 0)):
        _, o, _ = run(d, chip, "boot", "ro", "art:%d:%d" % (chunk, mis), "ops")
        m = re.search(r"ART size=(\d+) hash=([0-9a-f]+) bad=(\d) oob_accepted=(\d)", o)
        check(m and int(m.group(1)) == size and m.group(2) == want and m.group(3) == "0" and m.group(4) == "0",
              "%s: art file reads back byte for byte (chunk %d, dst offset %d): %s" % (tag, chunk, mis, (m.groups() if m else o.strip()[:200])))
        check("progs=0 erases=0" in o, "%s: reading the art file programs and erases nothing" % tag)
    check(hashall(d, chip) == h0, "%s: the disk is unchanged after reading the art file" % tag)
    _, o, _ = run(d, chip, "boot", "rw", "art:8192:0", "ops")
    check("hash=%s" % want in o, "%s: art readable from a writable mount as well" % tag)

def scenario_art_missing():
    d = make_dev("dev_art_missing", 0)
    _, o, _ = run(d, 0, "boot", "ro", "art")
    check("ART open -5" in o, "no art file: open fails cleanly (file not found): %s" % o.strip().splitlines()[-1:])

if not os.path.exists(BIN):
    sys.exit("build the harness first: tools/savetest/build.sh")

print("workdir", WORK)
scenario_basic(0, "hynix_bps4096_j2", bps=4096, spc=1, j=2)
scenario_basic(0, "hynix_bps512_spc4_j1", bps=512, spc=4, j=1, vol_mb=300)
scenario_basic(0, "hynix_bps2048_spc2_j1", bps=2048, spc=2, j=1)
scenario_basic(0, "hynix_frag", bps=4096, spc=1, j=2, frag=1)
scenario_basic(0, "hynix_nombr", bps=2048, spc=1, j=0, vol_mb=200)
scenario_basic(0, "hynix_mac_misaligned_512", bps=512, spc=4, j=1, res=33, vol_mb=200)
scenario_basic(0, "hynix_bigclusters", bps=4096, spc=8, j=2, vol_mb=3000)
scenario_basic(1, "micronas_4k_pages", bps=4096, spc=1, j=2)
scenario_basic(2, "toshiba_4k_pages_halves", bps=4096, spc=1, j=2)
scenario_art(0, "contig", bps=4096, spc=1, j=2)
scenario_art(0, "frag3", bps=4096, spc=1, j=2, art_frag=3)
scenario_art(0, "frag_512_spc4", bps=512, spc=4, j=1, art_frag=5)
scenario_art(0, "misaligned_512", size=300000, bps=512, spc=4, j=1, res=33, vol_mb=200, art_frag=2)
scenario_art(0, "bigclusters", bps=4096, spc=8, j=2, vol_mb=3000, art_frag=4)
scenario_art(1, "micronas_4k_pages", bps=4096, spc=1, j=2, art_frag=7)
scenario_art_missing()
if os.environ.get("ONLY") == "art":
    print("%d checks, %d failed" % (checks, fails))
    sys.exit(1 if fails else 0)
scenario_rate()
scenario_failures()
scenario_corrupt()
scenario_powercut(0, "hynix", stride=(23 if QUICK else 1))
scenario_powercut(0, "hynix_torn", torn=True, stride=(37 if QUICK else 3))
scenario_powercut(1, "micronas", stride=(29 if QUICK else 3))
print("%d checks, %d failed" % (checks, fails))
if not args:
    shutil.rmtree(WORK, ignore_errors=True)
sys.exit(1 if fails else 0)
