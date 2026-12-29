r"""
Build the "-Zadig" firmware: the same firmware and version as the normal Creator build, but
without the MS OS descriptors, so Windows does not bind WinUSB on its own and the radio works
with the libusb-win32 driver installed by Zadig (HDSDR's ExtIO_Si570 needs that driver).

    python build-zadig.py all             (or: mkii-ptt mkii-atu legacy geminus-mkii geminus-legacy)

Two firmware versions of each radio, same version number:
    <Radio>-<major>.<minor>-WinUSB   normal Creator build: MS OS descriptors, Windows binds WinUSB
    <Radio>-<major>.<minor>-Zadig    this script: USB the same as before 3.248 (no MS OS string,
                                     bcdDevice 3, no WinUSB answer in usbvend01.c)

How it works
  1. Build the Proficio project in PSoC Creator (or cyprjmgr) as usual.
  2. This script copies the .cydsn to _zadig-build\<name>\ (git-ignored; the tree is not
     touched) and in the copy's Generated_Source:
       USBFS.h        removes  #define USBFS_ENABLE_MSOS_STRING
       USBFS_descr.c  bcdDevice 0x04u -> 0x03u
     It recompiles the generated USBFS*.c files and replaces them in the project library,
     recompiles the application sources with DF(ZADIG) (usbvend01.c leaves out the MS OS
     answer; DF(ULTIMUS) too for Ultimus), links and makes the .cyacd / .hex like
     build-ultimus.py, then copies them to the tree's Release\ as
     <Radio>-<major>.<minor>-Zadig.cyacd / .hex (never overwriting a different build).

Requires: PSoC Creator 4.4 (Keil C51 licence), Python 3. 2026-12-15.
"""
from __future__ import print_function
import glob
import importlib.util
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def _load(name, fname):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, fname))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


bu = _load("build_ultimus", "build-ultimus.py")
copy_release = bu.copy_release
DBG = bu.DBG
GEN = os.path.join("Generated_Source", "PSoC3")

# key: (tree, Creator project, [(release name, ultimus major or None), ...])
VARIANTS = {
    "mkii-ptt": ("Proficio-Ultimus-MKII-PTT", "Proficio-MKII-PTT",
                 [("Proficio-MKII-PTT", None), ("Ultimus-MKII-PTT", 8)]),
    "mkii-atu": ("Proficio-Ultimus-MKII-ATU", "Proficio-MKII-ATU",
                 [("Proficio-MKII-ATU", None), ("Ultimus-MKII-ATU", 7)]),
    "legacy":   ("Proficio-Ultimus-Legacy", "Proficio-Legacy",
                 [("Proficio-Legacy", None), ("Ultimus-Legacy", 6)]),
    "geminus-mkii":   ("Geminus-MKII", "Geminus", [("Geminus-MKII", None)]),
    "geminus-legacy": ("Geminus-Legacy", "Geminus", [("Geminus-Legacy", None)]),
}


def fail(msg):
    raise SystemExit("FAILED: " + msg)


def patch(path, old, new):
    """Replace old (a regex) by new exactly once in path; fail otherwise."""
    t = open(path, newline="").read()
    t2, n = re.subn(old, new, t)
    if n != 1:
        fail("%s: expected 1 match for %r, found %d" % (path, old, n))
    open(path, "w", newline="").write(t2)


def check_built(src_cydsn, proj, tree):
    cyacd = os.path.join(src_cydsn, DBG, proj + ".cyacd")
    if not os.path.isfile(cyacd):
        fail("%s not built yet: build it in PSoC Creator first" % tree)
    built = os.path.getmtime(cyacd)
    for f in os.listdir(src_cydsn):
        if f.endswith((".c", ".h", ".cysch", ".cydwr")) or f == proj + ".cyprj":
            if os.path.getmtime(os.path.join(src_cydsn, f)) > built + 2:
                fail("%s changed after the last Creator build: build %s first" % (f, tree))
    for f in os.listdir(os.path.join(src_cydsn, "TopDesign")):
        if os.path.getmtime(os.path.join(src_cydsn, "TopDesign", f)) > built + 2:
            fail("TopDesign changed after the last Creator build: build %s first" % tree)
    t = open(os.path.join(src_cydsn, GEN, "USBFS.h")).read()
    if not re.search(r"^#define\s+USBFS_ENABLE_MSOS_STRING\b", t, re.M):
        fail("%s has no MS OS string in USBFS.h: it is not a WinUSB build" % tree)
    if "#ifndef ZADIG" not in open(os.path.join(src_cydsn, "usbvend01.c")).read():
        fail("%s usbvend01.c has no '#ifndef ZADIG' around the MS OS answer" % tree)


def build_one(tree, proj, name, ultimus_major):
    src_cydsn = os.path.join(HERE, tree, proj + ".cydsn")
    print("=== %s-Zadig from %s ===" % (name, tree))
    work_root = os.path.join(HERE, "_zadig-build", name)
    work = os.path.join(work_root, proj + ".cydsn")
    if os.path.isdir(work_root):
        shutil.rmtree(work_root)
    shutil.copytree(src_cydsn, work, ignore=shutil.ignore_patterns("codegentemp"))

    print("--- Generated_Source: MS OS string off, bcdDevice 3")
    patch(os.path.join(work, GEN, "USBFS.h"),
          r"\n#define[ \t]+USBFS_ENABLE_MSOS_STRING[^\r\n]*\r?\n", "\n")
    patch(os.path.join(work, GEN, "USBFS_descr.c"),
          r"(/\* bcdDevice\s+\*/ )0x04u, 0x00u,", r"\g<1>0x03u, 0x00u,")

    print("--- C51 generated USBFS sources, replace in %s.lib" % proj)
    objs = []
    for src in sorted(glob.glob(os.path.join(work, GEN, "USBFS*.c"))):
        base = os.path.splitext(os.path.basename(src))[0]
        if not os.path.isfile(os.path.join(work, DBG, base + ".obj")):
            continue   # not part of this build
        bu.c51(os.path.join(GEN, base + ".c"), base, work)
        objs.append(os.path.join(DBG, base + ".obj"))
    if not any(o.endswith("USBFS_descr.obj") for o in objs):
        fail("USBFS_descr.obj not rebuilt")
    lib = os.path.join(DBG, proj + ".lib")
    bu.run([os.path.join(bu.KEIL, "LIBX51.exe"), "REPLACE", ",".join(objs), "IN", lib], work)

    defs = ["DF(ZADIG)"] if ultimus_major is None else ["DF(ZADIG,ULTIMUS)"]
    print("--- C51 application sources with " + defs[0])
    for src in bu.app_sources(work, proj):
        bu.c51(src, os.path.splitext(src)[0], work, defs)

    out_cyacd, out_hex = bu.link_and_hex(work, proj)

    major, minor = copy_release.firmware_version(os.path.join(src_cydsn, "basic-plus.h"),
                                                 ultimus=ultimus_major is not None)
    if ultimus_major is not None and major != ultimus_major:
        fail("basic-plus.h Ultimus major is %d, expected %d" % (major, ultimus_major))
    rel = os.path.join(HERE, "Release")
    used = copy_release.place({".cyacd": out_cyacd, ".hex": out_hex}, rel,
                              "%s-cw-carrier-%d.%d-Zadig" % (name, major, minor))
    print("OK: %s\\Release\\%s.cyacd / .hex" % (tree, used))
    return used


def main():
    args = [a.lower() for a in sys.argv[1:]] or ["all"]
    keys = list(VARIANTS) if args == ["all"] else args
    for k in keys:
        if k not in VARIANTS:
            fail("unknown radio '%s' (use: %s, all)" % (k, ", ".join(VARIANTS)))
    os.environ["PATH"] = os.pathsep.join([bu.KEIL, bu.GNU, bu.CBIN, os.environ.get("PATH", "")])
    done = []
    for k in keys:
        tree, proj, outs = VARIANTS[k]
        check_built(os.path.join(HERE, tree, proj + ".cydsn"), proj, tree)
        for name, um in outs:
            done.append(build_one(tree, proj, name, um))
    print("BUILD OK: " + ", ".join(done))


if __name__ == "__main__":
    main()
