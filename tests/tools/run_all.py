#!/usr/bin/env python3
"""v1.1.0 (55): the permanent host regression runner.

Builds and runs every suite under tests/ in a scratch folder (never in the repository):

  cpp   tests/cpp/test_*.cpp with clang++ and g++, -std=c++98 -Wall -Wextra -Werror -pedantic
        (-Wno-long-long: the production headers use uint64_t / long long, which the game's gnu++98 build accepts)
  java  tests/java/**/*Test.java with javac/java 17, against the pure production classes they name
  lua   tests/lua (MOON_HOST build of moonloader.cpp), when the suite exists

Usage:
  python -I tests/tools/run_all.py --scratch <dir> [--only cpp,java] [--platform <dir>] [--java-src <dir>]
         [--filter name] [--json report.json]

--platform / --java-src point the suites at another copy of the production sources (the mutation runner's
scratch copies). Exit status 0 only when every suite built and passed.
"""
import argparse
import filecmp
import json
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TESTS = os.path.join(ROOT, "tests")
PLATFORM = os.path.join(ROOT, "port", "linux", "platform")
JAVA_SRC = os.path.join(ROOT, "port", "android", "app", "src", "main", "java")
GAME_SRC = os.path.join(ROOT, "src")
# v1.1.0 (56) P11B: the renderer's glue for a suite that checks it (mutate.py's "renderer" kind gives a copy)
RENDERER_SRC = os.path.join(ROOT, "port", "linux", "renderer")

CXX_FLAGS = ["-std=c++98", "-Wall", "-Wextra", "-Werror", "-pedantic", "-Wno-long-long", "-Wno-c++11-long-long"]
COMPILERS = ["clang++", "g++"]


def run(cmd, cwd=None, timeout=600):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    return p.returncode, p.stdout.decode("utf-8", "replace")


THIRD_PARTY = os.path.join(ROOT, "port", "android", "third_party")
LIBARCHIVE_LIST = os.path.join(ROOT, "port", "android", "tools", "libarchive_sources.txt")
HOST_ZLIB = os.path.join(THIRD_PARTY, "zlib")  # zlib 1.3.2, host suites only: the APK links the NDK's libz


def libarchive_objects(scratch, cc, platform):
    """v1.1.0 (55) P06: libarchive + liblzma from the shared source list (and, on this Windows host, the game's
    pinned zlib, standing in for the NDK's system libz), compiled once per compiler and run. Returns
    (objects, include flags) or (None, error text)."""
    if not all(os.path.isdir(os.path.join(THIRD_PARTY, n)) for n in ("libarchive", "xz", "zlib")):
        return None, "libarchive / xz sources missing: run python -I port/android/tools/fetch_libarchive.py"
    c = {"clang++": "clang", "g++": "gcc"}[cc]
    out = os.path.join(scratch, "cpp", "libarchive-" + c)
    cfg = os.path.join(platform, "archive_config")
    # Within a sequential installer mutation batch, share only the unchanged third-party C
    # objects. Compile the mutated adapter and the two test executables independently.
    mutant = os.path.dirname(scratch)
    original = os.path.join(PLATFORM, "archive_config")
    if (os.path.basename(scratch) == "run" and os.path.basename(mutant).startswith("M06-")
            and os.path.abspath(platform) == os.path.join(mutant, "src")
            and set(os.listdir(cfg)) == set(os.listdir(original))
            and all(filecmp.cmp(os.path.join(cfg, n), os.path.join(original, n), shallow=False)
                    for n in os.listdir(cfg))):
        out = os.path.join(os.path.dirname(mutant), "archive-objects-" + c)
    lz = os.path.join(THIRD_PARTY, "xz", "src", "liblzma")
    inc = ["-I" + os.path.join(lz, d) for d in ("api", "common", "check", "lz", "rangecoder", "lzma", "delta", "simple")]
    inc += ["-I" + os.path.join(THIRD_PARTY, "xz", "src", "common"), "-I" + HOST_ZLIB]
    sources = []
    with open(LIBARCHIVE_LIST, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if line.startswith("@windows "):
                if os.name != "nt":
                    continue
                line = line[len("@windows "):]
            sources.append(os.path.join(THIRD_PARTY, line))
    sources += [os.path.join(HOST_ZLIB, n) for n in sorted(os.listdir(HOST_ZLIB))
                if n.endswith(".c")]
    os.makedirs(out, exist_ok=True)
    objects = []
    for src in sources:
        obj = os.path.join(out, os.path.relpath(src, ROOT).replace(os.sep, "_").replace("/", "_")[:-2] + ".o")
        objects.append(obj)
        if os.path.exists(obj):
            continue
        if "libarchive" in src:
            flags = ['-DPLATFORM_CONFIG_H="gtaind_archive_config.h"', "-DLIBARCHIVE_STATIC", "-I" + cfg]
        elif "xz" in src:
            flags = ["-DHAVE_CONFIG_H", "-I" + cfg]
        else:
            flags = []
        code, text = run([c, "-std=gnu99", "-O1", "-w"] + flags + inc + ["-c", src, "-o", obj + ".tmp"])
        if code != 0:
            return None, text[-4000:]
        os.replace(obj + ".tmp", obj)
    headers = ["-isystem", os.path.join(THIRD_PARTY, "libarchive", "libarchive"), "-DLIBARCHIVE_STATIC"]
    if os.name == "nt":
        objects = objects + ["-lbcrypt"]  # libarchive's Windows random source
    return objects, headers


def cpp_suites(scratch, platform, name_filter, results, game_src=GAME_SRC, renderer_src=RENDERER_SRC):
    out_dir = os.path.join(scratch, "cpp")
    os.makedirs(out_dir, exist_ok=True)
    cpp_dir = os.path.join(TESTS, "cpp")
    for name in sorted(os.listdir(cpp_dir)):
        if not (name.startswith("test_") and name.endswith(".cpp")):
            continue
        suite = name[5:-4]
        if name_filter and name_filter not in suite:
            continue
        for cc in COMPILERS:
            exe = os.path.join(out_dir, "%s-%s.exe" % (suite, cc.replace("+", "p")))
            cmd = [cc] + CXX_FLAGS + ["-iquote", cpp_dir, "-iquote", platform, os.path.join(cpp_dir, name), "-o", exe]
            # a suite may need extra production sources: a line "// BUILD-WITH: <path under the platform dir>"
            libarchive = False
            with open(os.path.join(cpp_dir, name), encoding="utf-8") as f:
                for line in f:
                    if line.startswith("// BUILD-WITH:"):
                        cmd.insert(-2, os.path.join(platform, line.split(":", 1)[1].strip()))
                    elif line.startswith("// BUILD-WITH-LIBARCHIVE"):
                        libarchive = True
            if libarchive:
                objects, extra = libarchive_objects(scratch, cc, platform)
                if objects is None:
                    results.append({"kind": "cpp", "suite": suite, "compiler": cc, "status": "BUILD-FAIL",
                                    "output": extra})
                    continue
                cmd = cmd[:1] + extra + cmd[1:-2] + objects + cmd[-2:]
            code, text = run(cmd)
            entry = {"kind": "cpp", "suite": suite, "compiler": cc}
            if code != 0:
                entry.update(status="BUILD-FAIL", output=text[-4000:])
            else:
                # a suite that reads the game's source (a guard's contract) finds it here
                os.environ["GTAIND_GAME_SRC"] = game_src
                os.environ["GTAIND_RENDERER_SRC"] = renderer_src
                # v1.1.0 (55) P05: and the platform sources it was built from (a loader's wiring contract)
                os.environ["GTAIND_PLATFORM_SRC"] = os.path.abspath(platform)
                code, text = run([exe], cwd=out_dir)
                entry.update(status="PASS" if code == 0 else "FAIL", output=text[-4000:])
            results.append(entry)


def java_suites(scratch, java_src, name_filter, results):
    jdir = os.path.join(TESTS, "java")
    if not os.path.isdir(jdir):
        return
    out_dir = os.path.join(scratch, "java-classes")
    os.makedirs(out_dir, exist_ok=True)
    test_files = []
    for base, _, files in os.walk(jdir):
        for f in files:
            if f.endswith(".java"):
                test_files.append(os.path.join(base, f))
    # Filtered mutations only need their test and helpers. Keep the full compile as a
    # fallback for suites which rely on another suite's production declarations.
    all_tests = test_files
    if name_filter:
        test_files = [p for p in all_tests if not p.endswith("Test.java") or name_filter in os.path.basename(p)[:-5]]
    # the production classes a test needs: "// PRODUCTION: Name.java Other.java" lines
    production = set()
    for path in test_files:
        with open(path, encoding="utf-8") as f:
            for line in f:
                if line.startswith("// PRODUCTION:"):
                    for n in line.split(":", 1)[1].split():
                        production.add(n)
    pkg = os.path.join(java_src, "mu", "alma", "gtasa", "port")
    sources = [os.path.join(pkg, n) for n in sorted(production)] + sorted(test_files)
    iced = os.path.join(ROOT, "port", "android", "third_party", "iced", "iced-x86-1.21.0.jar")
    javac = ["javac", "-encoding", "UTF-8", "-cp", iced, "-d", out_dir]
    if name_filter:
        javac += ["-J-XX:TieredStopAtLevel=1", "-J-XX:ActiveProcessorCount=1"]
    code, text = run(javac + sources)
    if code != 0 and name_filter:
        for path in all_tests:
            with open(path, encoding="utf-8") as f:
                for line in f:
                    if line.startswith("// PRODUCTION:"):
                        production.update(line.split(":", 1)[1].split())
        code, text = run(javac + [os.path.join(pkg, n) for n in sorted(production)] + sorted(all_tests))
    if code != 0:
        results.append({"kind": "java", "suite": "javac", "status": "BUILD-FAIL", "output": text[-4000:]})
        return
    for path in sorted(test_files):
        cls = os.path.basename(path)[:-5]
        if not cls.endswith("Test"):
            continue
        if name_filter and name_filter not in cls:
            continue
        code, text = run(["java", "-Dgtaind.javasrc=" + java_src, "-cp", out_dir + os.pathsep + iced, "mu.alma.gtasa.port." + cls],
                         cwd=ROOT)
        results.append({"kind": "java", "suite": cls, "status": "PASS" if code == 0 else "FAIL",
                        "output": text[-4000:]})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scratch", required=True)
    ap.add_argument("--only", default="cpp,java,lua")
    ap.add_argument("--platform", default=PLATFORM)
    ap.add_argument("--java-src", default=JAVA_SRC)
    ap.add_argument("--game-src", default=GAME_SRC)
    ap.add_argument("--renderer-src", default=RENDERER_SRC)
    ap.add_argument("--filter", default="")
    ap.add_argument("--json", default="")
    ap.add_argument("--quiet", action="store_true")
    a = ap.parse_args()

    scratch = os.path.abspath(a.scratch)
    if os.path.commonpath([scratch, ROOT]) == ROOT:
        sys.exit("the scratch folder must be outside the repository")
    os.makedirs(scratch, exist_ok=True)
    kinds = set(a.only.split(","))
    results = []
    t0 = time.time()
    if "cpp" in kinds:
        cpp_suites(scratch, a.platform, a.filter, results, os.path.abspath(a.game_src),
                   os.path.abspath(a.renderer_src))
    if "java" in kinds:
        java_suites(scratch, a.java_src, a.filter, results)
    if "lua" in kinds:
        lua_runner = os.path.join(TESTS, "lua", "run_lua.py")
        if os.path.isfile(lua_runner):
            cmd = [sys.executable, "-I", lua_runner, "--scratch", os.path.join(scratch, "lua"), "--platform",
                   os.path.abspath(a.platform)]
            if a.filter and kinds == {"lua"}:
                cmd += ["--filter", a.filter]  # a fixture's name (the mutation runner); a mixed run plays them all
            code, text = run(cmd)
            # the fixtures that did not pass (and their FAIL lines) first: a long run's tail would hide them
            not_passed = "\n".join(l for l in text.splitlines() if " PASS " not in l)
            results.append({"kind": "lua", "suite": "moonloader", "status": "PASS" if code == 0 else "FAIL",
                            "output": not_passed[-4000:]})

    failed = [r for r in results if r["status"] != "PASS"]
    for r in results:
        line = "%-5s %-28s %-8s %s" % (r["kind"], r["suite"], r.get("compiler", ""), r["status"])
        if not a.quiet or r["status"] != "PASS":
            print(line)
        if r["status"] != "PASS" and not a.quiet:
            print("    " + r["output"].strip().replace("\n", "\n    ")[-3000:])
    print("TOTAL %d runs, %d failed, %.1f s" % (len(results), len(failed), time.time() - t0))
    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump({"results": results, "failed": len(failed)}, f, indent=1)
    sys.exit(1 if failed or not results else 0)


if __name__ == "__main__":
    main()
