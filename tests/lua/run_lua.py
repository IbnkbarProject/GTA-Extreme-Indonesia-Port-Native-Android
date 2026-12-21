"""v1.1.0 (55) P10: the MoonLoader host suite (run_all.py's "lua" kind).

Builds moonloader.cpp with MOON_HOST against Lua 5.1.5 (port/android/third_party/lua, the APK's own copy) and
tests/lua/moon_host.cpp, with clang++ and g++ (C++98, -Wall -Wextra -Werror -pedantic for the C++ files), then plays
every fixture: tests/lua/fixtures/<NN_name>/ holds a game folder's moonloader/ and steps.txt (first line
"# REG-xxx: what it shows"). Each fixture runs in a fresh copy under --scratch.

  python -I tests/lua/run_lua.py --scratch <dir> [--filter text] [--platform <dir>]

--platform builds another copy of port/linux/platform (the mutation runner's); its moon_ui_lua.inc is then made from
its own moon_ui.lua first, and the generated-files check (which reads the repository) is skipped.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
PLATFORM = os.path.join(ROOT, "port", "linux", "platform")
LUA = os.path.join(ROOT, "port", "android", "third_party", "lua")
FIXTURES = os.path.join(HERE, "fixtures")
LUA_C = ["lapi.c", "lcode.c", "ldebug.c", "ldo.c", "ldump.c", "lfunc.c", "lgc.c", "llex.c", "lmem.c", "lobject.c",
         "lopcodes.c", "lparser.c", "lstate.c", "lstring.c", "ltable.c", "ltm.c", "lundump.c", "lvm.c", "lzio.c",
         "lauxlib.c", "lbaselib.c", "lstrlib.c", "ltablib.c", "lmathlib.c"]
CXXFLAGS = ["-std=c++98", "-Wall", "-Wextra", "-Werror", "-pedantic", "-Wno-long-long", "-Wno-c++11-long-long",
            "-DMOON_HOST", "-I" + LUA]


def run(cmd, env=None, cwd=None):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, cwd=cwd)
    return p.returncode, p.stdout.decode("utf-8", "replace")


def build(compiler, out_dir, platform):
    """The host binary for one compiler, or (None, why)."""
    cc = "clang" if compiler == "clang++" else "gcc"
    os.makedirs(out_dir, exist_ok=True)
    objects = []
    for name in LUA_C:
        obj = os.path.join(out_dir, name[:-2] + ".o")
        source = os.path.join(LUA, name)
        if name == "lgc.c":
            generated = os.path.join(out_dir, "lgc_port.c")
            code, text = run([sys.executable, "-I", os.path.join(ROOT, "port", "android", "tools",
                                                               "lua_gc_source.py"), source, generated])
            if code:
                return None, text
            source = generated
        code, text = run([cc, "-std=c99", "-O1", "-w", "-I" + LUA, "-c", source, "-o", obj])
        if code:
            return None, text
        objects.append(obj)
    exe = os.path.join(out_dir, "moon_host.exe" if os.name == "nt" else "moon_host")
    # -iquote: platform/limits.h must not stand for <limits.h>
    code, text = run([compiler] + CXXFLAGS + ["-iquote", platform, "-O1", os.path.join(platform, "moonloader.cpp"),
                                             os.path.join(HERE, "moon_host.cpp")] + objects + ["-o", exe])
    if code:
        return None, text
    return exe, ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scratch", required=True)
    ap.add_argument("--filter", default="")
    ap.add_argument("--platform", default=PLATFORM)
    args = ap.parse_args()
    platform = os.path.abspath(args.platform)
    own = os.path.normcase(platform) == os.path.normcase(os.path.abspath(PLATFORM))
    if not os.path.isfile(os.path.join(LUA, "lua.h")):
        print("Lua 5.1.5 sources missing at port/android/third_party/lua")
        return 1
    failed = 0
    # the embedded widgets must be what moon_ui.lua says
    if own:
        code, text = run([sys.executable, "-I", os.path.join(ROOT, "port", "android", "tools", "gen_moon_ui.py")])
        print("lua   gen_moon_ui (inc, asset, docs)   %s" % ("PASS" if code == 0 else "FAIL"))
        if code:
            print("    " + text.strip())
            failed += 1
    else:
        sys.path.insert(0, os.path.join(ROOT, "port", "android", "tools"))
        import gen_moon_ui
        with open(os.path.join(platform, "moon_ui.lua"), encoding="utf-8") as f:
            inc = gen_moon_ui.gen_inc(f.read().replace("\r\n", "\n"))
        with open(os.path.join(platform, "moon_ui_lua.inc"), "w", encoding="utf-8", newline="\n") as f:
            f.write(inc)
    fixtures = sorted(d for d in os.listdir(FIXTURES) if os.path.isdir(os.path.join(FIXTURES, d))
                      and (not args.filter or args.filter in d))
    if not fixtures:
        print("lua   no fixture matches %r" % args.filter)
        return 1
    for compiler in ("clang++", "g++"):
        exe, why = build(compiler, os.path.join(args.scratch, "build-" + compiler.replace("+", "p")), platform)
        if not exe:
            print("lua   build %-26s BUILD-FAIL" % compiler)
            print("    " + why.strip().replace("\n", "\n    ")[:4000])
            failed += 1
            continue
        for name in fixtures:
            src = os.path.join(FIXTURES, name)
            game = os.path.join(args.scratch, compiler.replace("+", "p"), name)
            if os.path.exists(game):
                shutil.rmtree(game)
            os.makedirs(game)
            if os.path.isdir(os.path.join(src, "moonloader")):
                shutil.copytree(os.path.join(src, "moonloader"), os.path.join(game, "moonloader"))
            else:
                os.makedirs(os.path.join(game, "moonloader"))
            if os.path.isdir(os.path.join(src, "modloader")):
                shutil.copytree(os.path.join(src, "modloader"), os.path.join(game, "modloader"))
            steps = os.path.join(src, "steps.txt")
            with open(steps, encoding="utf-8") as f:
                title = f.readline().strip().lstrip("#").strip()
            env = dict(os.environ)
            env.pop("GTASA_PORT_LUA_IMGUI", None)
            code, text = run([exe, game, steps], env=env)
            status = "PASS" if code == 0 else "FAIL"
            print("lua   %-30s %-8s %s  [%s]" % (name, compiler, status, title))
            if code:
                failed += 1
                for line in text.splitlines():
                    if line.startswith("FAIL") or "error" in line.lower():
                        print("    " + line)
    print("LUA %s" % ("PASS" if not failed else "FAIL (%d)" % failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
