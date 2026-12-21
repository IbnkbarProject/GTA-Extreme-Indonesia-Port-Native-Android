#!/usr/bin/env python3
"""v1.1.0 (55/56): proof that the read-only reference folders were not changed.

Records path, size, mtime (and SHA-256 with --full) of:
  - C:\\Program Files (x86)\\GTAind Naufal\\GTA Extreme Indonesia v7.1   (whole tree)
  - C:\\Users\\Administrator\\Documents\\GTA San Andreas User Files     (whole tree)
  - C:\\Users\\Administrator\\Downloads: only the whitelisted files the work reads (never the whole folder)

Usage:
  python -I tests/tools/refs_snapshot.py record  --out <snapshot.json> [--full]
  python -I tests/tools/refs_snapshot.py compare --base <snapshot.json> [--full]
The snapshot file lives outside the repository. compare exits 0 only when nothing changed.
"""
import argparse
import hashlib
import json
import os
import sys

TREES = [
    r"C:\Program Files (x86)\GTAind Naufal\GTA Extreme Indonesia v7.1",
    r"C:\Users\Administrator\Documents\GTA San Andreas User Files",
    # v1.1.0 (56): the 25 GTA Mobile icon sources (read-only; copies go to assets/touch)
    r"C:\Users\Administrator\Documents\REA GTA IND\launcher_art\touch_icons_v3",
]
DOWNLOADS = r"C:\Users\Administrator\Downloads"
DOWNLOADS_WHITELIST = [
    "port_5033D_v54.log",
    "port_V2507_v54.log",
    "port_23021RAA2Y_v54.log",
    "port (12).log",
    "Lampu sen.rar",
    r"Lampu sen\Lampu sen\cleo\cleo_text\turn_indicators2.1.txt",
    r"Lampu sen\Lampu sen\Cara Instal!.txt",
    # v1.1.0 (56): the logs and archives the v56 work reads
    "port_23021RAA2Y_v55.log",
    "port_23021RAA2Y_v55 (1).log",
    "port_23021RAA2Y_v55 (2).log",
    "port_V2507_v50.log",
    r"Compressed\cacmods.rar",
]


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def entry(path, full):
    st = os.stat(path)
    e = {"size": st.st_size, "mtime_ns": st.st_mtime_ns}
    if full:
        e["sha256"] = sha256(path)
    return e


def take(full):
    snap = {}
    for tree in TREES:
        for base, dirs, files in os.walk(tree):
            dirs.sort()
            for f in sorted(files):
                p = os.path.join(base, f)
                snap[p] = entry(p, full)
    for rel in DOWNLOADS_WHITELIST:
        p = os.path.join(DOWNLOADS, rel)
        snap[p] = entry(p, full) if os.path.isfile(p) else {"missing": True}
    return snap


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["record", "compare"])
    ap.add_argument("--out", default="")
    ap.add_argument("--base", default="")
    ap.add_argument("--full", action="store_true")
    a = ap.parse_args()
    snap = take(a.full)
    if a.mode == "record":
        with open(a.out, "w", encoding="utf-8") as f:
            json.dump({"full": a.full, "files": snap}, f, indent=0, sort_keys=True)
        print("recorded %d files (%s)" % (len(snap), "sha256" if a.full else "size+mtime"))
        return
    with open(a.base, encoding="utf-8") as f:
        base = json.load(f)["files"]
    changed = []
    for p in sorted(set(base) | set(snap)):
        b, n = base.get(p), snap.get(p)
        if b is None or n is None:
            changed.append((p, "added" if b is None else "removed"))
            continue
        keys = ["size", "mtime_ns", "missing"] + (["sha256"] if a.full and "sha256" in b else [])
        if any(b.get(k) != n.get(k) for k in keys):
            changed.append((p, "changed"))
    for p, why in changed[:50]:
        print("%s: %s" % (why, p))
    print("reference compare: %d files, %d changed" % (len(snap), len(changed)))
    sys.exit(1 if changed else 0)


if __name__ == "__main__":
    main()
