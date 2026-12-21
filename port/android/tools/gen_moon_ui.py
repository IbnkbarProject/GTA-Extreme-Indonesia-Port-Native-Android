"""v1.1.0 (55) P10: the MoonLoader files made from one source each.

  port/linux/platform/moon_ui.lua  -> port/linux/platform/moon_ui_lua.inc (one C string, kMoonUiLua)
  port/linux/platform/moon_api.def -> port/android/app/src/main/assets/moon_api.tsv (the launcher's LuaScanner)
                                   -> the API table of docs/MOONLOADER_COMPATIBILITY.md (between its markers)

  python -I port/android/tools/gen_moon_ui.py          check: exit 1 when a made file is not what its source gives
  python -I port/android/tools/gen_moon_ui.py --write  write them
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
LUA = os.path.join(ROOT, "port", "linux", "platform", "moon_ui.lua")
INC = os.path.join(ROOT, "port", "linux", "platform", "moon_ui_lua.inc")
DEF = os.path.join(ROOT, "port", "linux", "platform", "moon_api.def")
TSV = os.path.join(ROOT, "port", "android", "app", "src", "main", "assets", "moon_api.tsv")
DOC = os.path.join(ROOT, "docs", "MOONLOADER_COMPATIBILITY.md")
BEGIN = "<!-- BEGIN moon_api.def (gen_moon_ui.py --write) -->"
END = "<!-- END moon_api.def -->"
LINE = re.compile(r'^MOON_API\(([A-Za-z_][A-Za-z0-9_.]*), ([a-z]+), (ENGINE|RENDER|TOUCH|CORE|NONE), '
                  r'(SUPPORTED|PARTIAL|UNSUPPORTED), "((?:[^"\\]|\\.)*)"\)$')
GROUPS = ["script", "memory", "player", "vehicle", "world", "input", "render", "touch", "library"]


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n")


def entries():
    out, seen = [], set()
    for n, line in enumerate(read(DEF).split("\n"), 1):
        if not line.startswith("MOON_API("):
            continue
        m = LINE.match(line)
        if not m:
            raise SystemExit("moon_api.def:%d: not a MOON_API line this generator reads" % n)
        name, group, impl, status, note = m.groups()
        if name in seen:
            raise SystemExit("moon_api.def:%d: %s twice" % (n, name))
        if group not in GROUPS:
            raise SystemExit("moon_api.def:%d: unknown group %s" % (n, group))
        if (impl == "NONE") != (status == "UNSUPPORTED"):
            raise SystemExit("moon_api.def:%d: NONE goes with UNSUPPORTED, and only with it" % n)
        if status != "SUPPORTED" and not note:
            raise SystemExit("moon_api.def:%d: %s %s needs its reason" % (n, name, status))
        seen.add(name)
        out.append((name, group, impl, status, note.replace('\\"', '"').replace("\\\\", "\\")))
    return out


def gen_inc(text):
    out = ["// Generated from moon_ui.lua by port/android/tools/gen_moon_ui.py: edit the .lua, then run it with --write.",
           "static const char kMoonUiLua[] ="]
    for line in text.split("\n"):
        esc = line.replace("\\", "\\\\").replace('"', '\\"')
        out.append('    "' + esc + '\\n"')
    out[-1] += ";"
    return "\n".join(out) + "\n"


def gen_tsv(api):
    out = ["# Generated from port/linux/platform/moon_api.def by gen_moon_ui.py: name, group, impl, status, note "
           "(- for none)"]
    for e in api:
        out.append("\t".join(e[:4] + (e[4] or "-",)))
    return "\n".join(out) + "\n"


def gen_table(api):
    total = len(api)
    count = dict((s, sum(1 for e in api if e[3] == s)) for s in ("SUPPORTED", "PARTIAL", "UNSUPPORTED"))
    out = [BEGIN, "",
           "%d names: %d SUPPORTED, %d PARTIAL, %d UNSUPPORTED (of %d)." % (
               total, count["SUPPORTED"], count["PARTIAL"], count["UNSUPPORTED"], total)]
    for g in GROUPS:
        rows = [e for e in api if e[1] == g]
        if not rows:
            continue
        out += ["", "### " + g, "", "| Name | Impl | Status | Note |", "|---|---|---|---|"]
        for name, _, impl, status, note in rows:
            out.append("| `%s` | %s | %s | %s |" % (name, impl, status, note.replace("|", "\\|")))
    out += ["", END]
    return "\n".join(out)


def gen_doc(doc, api):
    a, b = doc.find(BEGIN), doc.find(END)
    if a < 0 or b < a:
        raise SystemExit("docs/MOONLOADER_COMPATIBILITY.md lacks its generated-table markers")
    return doc[:a] + gen_table(api) + doc[b + len(END):]


def main():
    api = entries()
    made = [(INC, gen_inc(read(LUA))), (TSV, gen_tsv(api)), (DOC, gen_doc(read(DOC), api))]
    if "--write" in sys.argv:
        for path, text in made:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
        return 0
    bad = 0
    for path, text in made:
        try:
            have = read(path)
        except OSError:
            have = ""
        if have != text:
            print(os.path.relpath(path, ROOT) + " is out of date: run gen_moon_ui.py --write")
            bad = 1
    return bad


if __name__ == "__main__":
    sys.exit(main())
