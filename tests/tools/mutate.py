#!/usr/bin/env python3
"""v1.1.0 (55): the mutation runner. Proves the regression suites fail when a fix is deliberately broken.

Each entry of tests/mutations/*.json is
  {"id": "M-...", "covers": "REG-...", "file": "<repo-relative path>", "find": "<text>", "replace": "<text>",
   "suite": "<run_all.py --filter>", "kind": "cpp" | "java" | "cppsrc" | "lua" | "renderer"}

"lua" mutates port/linux/platform like "cpp" and plays the MoonLoader fixtures whose names contain "suite".

For each one the production tree the suite reads (port/linux/platform or the Java sources) is copied to
<scratch>/<id>/, the find text (which must occur exactly once) is replaced in the copy, and run_all.py runs the
suite against the copy. A mutation is CAUGHT when the suite fails. The repository is never modified.

Usage: python -I tests/tools/mutate.py --scratch <dir> [--only <id prefix>] [--file tests/mutations/x.json]
Exit 0 only when every mutation was caught.
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TREES = {
    "cpp": os.path.join("port", "linux", "platform"),
    "java": os.path.join("port", "android", "app", "src", "main", "java"),
    # the game's own source, for a C++ suite that checks a guard's contract in it (only the mutated file's folder is
    # copied: the suite reads it through --game-src)
    "cppsrc": "src",
    "lua": os.path.join("port", "linux", "platform"),
    # v1.1.0 (56) P11B: the renderer's glue (rwmbr_gl.cpp, rwmbr_os.cpp), read through --renderer-src; only the
    # mutated file's folder is copied, as for "cppsrc"
    "renderer": os.path.join("port", "linux", "renderer"),
}
PARTIAL = ("cppsrc", "renderer")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scratch", required=True)
    ap.add_argument("--only", default="")
    ap.add_argument("--file", default="")
    a = ap.parse_args()
    scratch = os.path.abspath(a.scratch)
    if os.path.commonpath([scratch, ROOT]) == ROOT:
        sys.exit("the scratch folder must be outside the repository")
    files = [a.file] if a.file else sorted(glob.glob(os.path.join(ROOT, "tests", "mutations", "*.json")))
    entries = []
    for f in files:
        with open(f, encoding="utf-8") as h:
            entries.extend(json.load(h))
    if a.only:
        entries = [e for e in entries if e["id"].startswith(a.only)]
    caught, survived, broken = [], [], []
    for e in entries:
        tree = TREES[e["kind"]]
        work = os.path.join(scratch, e["id"])
        if os.path.exists(work):
            sys.exit("scratch entry exists already (not overwriting): " + work)
        copy = os.path.join(work, "src")
        if e["kind"] in PARTIAL:
            folder = os.path.dirname(os.path.relpath(os.path.join(ROOT, e["file"]), os.path.join(ROOT, tree)))
            shutil.copytree(os.path.join(ROOT, tree, folder), os.path.join(copy, folder))
        else:
            shutil.copytree(os.path.join(ROOT, tree), copy)
        rel = os.path.relpath(os.path.join(ROOT, e["file"]), os.path.join(ROOT, tree))
        target = os.path.join(copy, rel)
        with open(target, encoding="utf-8", newline="") as h:
            text = h.read()
        find, replace = e["find"], e["replace"]
        if text.count(find) == 0 and "\r\n" in text:
            # a CRLF working copy (core.autocrlf): the entries are written with LF
            find, replace = find.replace("\n", "\r\n"), replace.replace("\n", "\r\n")
        n = text.count(find)
        if n != 1:
            broken.append((e["id"], "find text occurs %d times" % n))
            continue
        with open(target, "w", encoding="utf-8", newline="") as h:
            h.write(text.replace(find, replace))
        kind = "cpp" if e["kind"] in PARTIAL else e["kind"]
        cmd = [sys.executable, "-I", os.path.join(ROOT, "tests", "tools", "run_all.py"), "--scratch",
               os.path.join(work, "run"), "--only", kind, "--filter", e["suite"], "--quiet"]
        if e["kind"] == "cppsrc":
            cmd += ["--game-src", copy]
        elif e["kind"] == "renderer":
            cmd += ["--renderer-src", copy]
        else:
            cmd += ["--platform", copy] if e["kind"] in ("cpp", "lua") else ["--java-src", copy]
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        out = p.stdout.decode("utf-8", "replace")
        ran = "TOTAL 0 runs" not in out
        if not ran:
            broken.append((e["id"], "no suite matched " + e["suite"]))
        elif p.returncode != 0:
            caught.append(e["id"])
        else:
            survived.append(e["id"])
        print("%-34s %-9s %s" % (e["id"], "CAUGHT" if p.returncode != 0 and ran else "SURVIVED" if ran else "BROKEN",
                                 e.get("covers", "")))
    for i, why in broken:
        print("BROKEN %s: %s" % (i, why))
    print("MUTATIONS %d: %d caught, %d survived, %d broken" % (len(entries), len(caught), len(survived), len(broken)))
    sys.exit(0 if not survived and not broken and entries else 1)


if __name__ == "__main__":
    main()
