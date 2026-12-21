#!/usr/bin/env python3
"""v1.1.0 (55): secret scan (AGENTS.md rule 5). Prints counts and places only, never a secret.

The secrets themselves are read at run time from outside the repository (the workspace's AGENTS.md lists the two
links and the QRIS image's path); nothing secret is stored in this script or the repository.

Scans:
  --repo           tracked and untracked (not ignored) files of the working tree
  --apk <file>     every entry of an APK (classes*.dex, res/, assets/, lib/)
  --paths <p ...>  any files or folders

Also flags private signing material (keystores, store/key passwords) in the scanned text.
Exit 0 only with 0 hits.
"""
import argparse
import os
import re
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WORKSPACE = os.path.dirname(ROOT)
AGENTS = os.path.join(WORKSPACE, "AGENTS.md")


def load_needles():
    with open(AGENTS, encoding="utf-8") as f:
        text = f.read()
    needles = []
    for key in ("Telegram:", "YouTube:"):
        m = re.search(re.escape(key) + r"\s*`([^`]+)`", text)
        if not m:
            sys.exit("cannot read the %s entry of AGENTS.md" % key)
        url = m.group(1).encode()
        needles.append((key.rstrip(":"), url))
        # the distinctive tail too (the link without its scheme and host)
        tail = url.rsplit(b"/", 1)[-1]
        if len(tail) >= 8:
            needles.append((key.rstrip(":") + " id", tail))
    m = re.search(r"QRIS:\s*`([^`]+)`", text)
    if not m or not os.path.isfile(m.group(1)):
        sys.exit("cannot read the QRIS entry of AGENTS.md")
    with open(m.group(1), "rb") as f:
        jpg = f.read()
    # three 48-byte windows from inside the compressed data: a verbatim copy anywhere carries them
    for i, at in enumerate((len(jpg) // 4, len(jpg) // 2, 3 * len(jpg) // 4)):
        needles.append(("QRIS window %d" % i, jpg[at:at + 48]))
    return needles


SIGNING = [
    ("keystore password", re.compile(rb"(storePassword|keyPassword)\s*[=:]\s*['\"]?[^\s'\"$]{4,}")),
    ("private keystore path", re.compile(rb"keystore_private")),
]
KEYSTORE_EXT = (".jks", ".keystore", ".p12", ".pfx")


def scan_blob(name, data, needles, hits, signing=True):
    for label, n in needles:
        c = data.count(n)
        if c:
            hits.append((name, label, c))
    if signing and not name.endswith((".so", ".dex", ".jpg", ".png", ".webp", ".ogg", ".mp3")):
        for label, rx in SIGNING:
            c = len(rx.findall(data))
            if c:
                hits.append((name, label, c))


def repo_files():
    p = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                       stdout=subprocess.PIPE)
    return [l for l in p.stdout.decode("utf-8", "replace").split("\n") if l.strip()]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", action="store_true")
    ap.add_argument("--apk", default="")
    ap.add_argument("--paths", nargs="*", default=[])
    a = ap.parse_args()
    needles = load_needles()
    hits = []
    scanned = 0
    # files allowed to name the private keystore folder (docs about where it lives, never its content)
    allowed_signing_mentions = {"port/android/app/build.gradle", "tests/tools/secret_scan.py"}
    # the upstream project's public sideload key (commit 367bee9ec, "sign every build with a fixed sideloading
    # key"): tracked before this port, not the private release keystore. Reported, not counted.
    known_public_keystores = {"port/android/keystore/debug.keystore"}
    if a.repo:
        for rel in repo_files():
            path = os.path.join(ROOT, rel)
            if not os.path.isfile(path):
                continue
            if rel.lower().endswith(KEYSTORE_EXT):
                if rel in known_public_keystores:
                    print("NOTE %s: upstream public sideload keystore (baseline, not private)" % rel)
                else:
                    hits.append((rel, "keystore file in the repository", 1))
            with open(path, "rb") as f:
                data = f.read()
            scan_blob(rel, data, needles, hits, signing=rel not in allowed_signing_mentions)
            scanned += 1
    for p in a.paths:
        for base, _, files in (os.walk(p) if os.path.isdir(p) else [(os.path.dirname(p), [], [os.path.basename(p)])]):
            for f in files:
                path = os.path.join(base, f)
                with open(path, "rb") as h:
                    scan_blob(path, h.read(), needles, hits)
                scanned += 1
    if a.apk:
        with zipfile.ZipFile(a.apk) as z:
            for info in z.infolist():
                data = z.read(info)
                # the vault library holds the secrets encrypted: only plaintext counts, which the needles find
                scan_blob("apk:" + info.filename, data, needles, hits, signing=False)
                if info.filename.lower().endswith(KEYSTORE_EXT):
                    hits.append(("apk:" + info.filename, "keystore file in the APK", 1))
                scanned += 1
    for name, label, c in hits:
        print("HIT %s: %s x%d" % (name, label, c))
    print("secret scan: %d files, %d hit(s)" % (scanned, len(hits)))
    sys.exit(1 if hits else 0)


if __name__ == "__main__":
    main()
