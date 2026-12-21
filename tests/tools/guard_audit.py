#!/usr/bin/env python3
"""v1.1.0 (55): the src/ guard audit (AGENTS.md rule 1).

Every change under src/ must sit under #if defined(PLATFORM_LINUX) with the PC code intact in #else. This computes
the PC view of each changed src/ file (PLATFORM_LINUX undefined: Linux-only branches dropped, PC branches kept,
other conditionals passed through as text) at the baseline commit and in the working tree, and reports every line
where the two differ. Target: 0 unguarded lines.

Usage:
  python -I tests/tools/guard_audit.py [--base 616e5cb83]      audit the working tree
  python -I tests/tools/guard_audit.py --self-test             prove the audit catches unguarded edits
Exit 0 only with 0 unguarded lines (or a passing self-test).
"""
import argparse
import difflib
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BASE = "616e5cb83"

IF_LINUX = re.compile(r"^\s*#\s*(if\s+defined\s*\(?\s*PLATFORM_LINUX\s*\)?|ifdef\s+PLATFORM_LINUX)\s*(//.*|/\*.*)?$")
IF_NOT_LINUX = re.compile(r"^\s*#\s*(if\s+!\s*defined\s*\(?\s*PLATFORM_LINUX\s*\)?|ifndef\s+PLATFORM_LINUX)\s*(//.*|/\*.*)?$")
IF_LINUX_AND = re.compile(r"^\s*#\s*if\s+defined\s*\(?\s*PLATFORM_LINUX\s*\)?\s*&&")
IF_ANY = re.compile(r"^\s*#\s*if(n?def)?\b")
ELIF = re.compile(r"^\s*#\s*elif\b(.*)$")
ELSE = re.compile(r"^\s*#\s*else\b")
ENDIF = re.compile(r"^\s*#\s*endif\b")


def pc_view(text):
    """The lines a PC build compiles (directives of other conditionals kept as text)."""
    out = []
    # each frame: [kind, pcActiveNow] kind: 'linux' (drop the directive lines), 'pass' (keep them)
    stack = []

    def active():
        return all(f[1] for f in stack)

    for raw in text.replace("\r\n", "\n").split("\n"):
        line = raw.rstrip()
        if IF_LINUX.match(line) or IF_LINUX_AND.match(line):
            stack.append(["linux", False])
            continue
        if IF_NOT_LINUX.match(line):
            stack.append(["linux", True])
            continue
        if IF_ANY.match(line):
            if active():
                out.append(line)
            stack.append(["pass", True])
            continue
        m = ELIF.match(line)
        if m and stack:
            f = stack[-1]
            if f[0] == "linux":
                if f[1]:
                    # a PC branch already taken: the rest is not PC code
                    f[1] = False
                    f[0] = "linux-done"
                else:
                    # #if defined(PLATFORM_LINUX) ... #elif X: on PC this is #if X
                    f[0] = "pass-from-linux"
                    f[1] = True
                    if all(g[1] for g in stack[:-1]):
                        out.append("#if" + m.group(1))
            elif f[0] == "linux-done":
                pass
            else:
                if active() or all(g[1] for g in stack[:-1]):
                    out.append(line)
            continue
        if ELSE.match(line) and stack:
            f = stack[-1]
            if f[0] == "linux":
                f[1] = not f[1]
            elif f[0] == "linux-done":
                pass
            else:
                if all(g[1] for g in stack[:-1]):
                    out.append(line)
            continue
        if ENDIF.match(line) and stack:
            f = stack.pop()
            if f[0] in ("pass", "pass-from-linux") and active():
                out.append(line)
            continue
        if active():
            out.append(line)
    return out


def git(*args):
    p = subprocess.run(["git"] + list(args), cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return p.returncode, p.stdout.decode("utf-8", "replace")


def audit_pair(name, before, after):
    """Unguarded line differences between the PC views of before and after."""
    a = pc_view(before)
    b = pc_view(after)
    if before == "":
        # a new file: its PC view must be empty (blank lines aside)
        return [(name, l) for l in b if l.strip()]
    diff = []
    for d in difflib.unified_diff(a, b, lineterm="", n=0):
        if d.startswith(("---", "+++", "@@")):
            continue
        diff.append((name, d))
    return diff


def audit(base):
    code, names = git("diff", "--name-only", base, "--", "src/")
    if code != 0:
        sys.exit("git diff failed")
    files = [n for n in names.split("\n") if n.strip()]
    code, untracked = git("ls-files", "--others", "--exclude-standard", "--", "src/")
    files += [n for n in untracked.split("\n") if n.strip()]
    problems = []
    for name in sorted(set(files)):
        path = os.path.join(ROOT, name)
        code, before = git("show", "%s:%s" % (base, name))
        if code != 0:
            before = ""
        after = ""
        if os.path.isfile(path):
            with open(path, encoding="utf-8", errors="replace", newline="") as f:
                after = f.read()
        else:
            # a deleted src/ file changes the PC build: every line counts
            problems += [(name, "-" + l) for l in pc_view(before) if l.strip()]
            continue
        problems += audit_pair(name, before, after)
    print("guard audit vs %s: %d src/ files changed, %d unguarded line(s)" % (base, len(set(files)), len(problems)))
    for name, line in problems[:200]:
        print("  %s: %s" % (name, line))
    return len(problems)


def self_test():
    base = "int a;\n#if defined(PLATFORM_LINUX)\nint linux_only;\n#else\nint pc;\n#endif\nint b;\n"
    cases = [
        ("guarded addition", "int a;\n#if defined(PLATFORM_LINUX)\nint guarded;\n#endif\n"
         "#if defined(PLATFORM_LINUX)\nint linux_only;\n#else\nint pc;\n#endif\nint b;\n", 0),
        ("linux branch edited", base.replace("int linux_only;", "int linux_changed;"), 0),
        ("unguarded addition", base.replace("int b;", "int b;\nint added;"), 1),
        ("PC branch edited", base.replace("int pc;", "int pc_changed;"), 2),
        ("guard removed", base.replace("#if defined(PLATFORM_LINUX)\nint linux_only;\n#else\nint pc;\n#endif\n",
                                       "int linux_only;\n"), 2),
        ("ifndef keeps PC", base.replace("int b;", "#ifndef PLATFORM_LINUX\nint b;\n#endif"), 0),
        ("ifndef hides a PC line", base.replace("int b;", "#ifndef PLATFORM_LINUX\nint other;\n#endif"), 2),
        ("elif becomes PC if", "int a;\n#if defined(PLATFORM_LINUX)\nint l;\n#elif FOO\nint pc;\n#endif\nint b;\n", -1),
        ("&& condition dropped on PC", base.replace("int b;", "#if defined(PLATFORM_LINUX) && FOO\nint x;\n#endif\nint b;"), 0),
        ("other conditional passes through", base.replace("int b;", "#ifdef FOO\nint b;\n#endif"), 2),
    ]
    ok = True
    for name, after, want in cases:
        got = len(audit_pair("t", base, after))
        good = got == want if want >= 0 else got > 0
        print("%-34s %s (unguarded %d)" % (name, "ok" if good else "WRONG", got))
        ok &= good
    new_file = audit_pair("new", "", "#if defined(PLATFORM_LINUX)\nint x;\n#endif\n")
    ok &= len(new_file) == 0
    print("%-34s %s" % ("new file fully guarded", "ok" if not new_file else "WRONG"))
    new_bad = audit_pair("new", "", "int x;\n")
    ok &= len(new_bad) == 1
    print("%-34s %s" % ("new file unguarded", "ok" if new_bad else "WRONG"))
    print("SELF-TEST " + ("PASS" if ok else "FAIL"))
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default=BASE)
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        sys.exit(0 if self_test() else 1)
    sys.exit(0 if audit(a.base) == 0 else 1)


if __name__ == "__main__":
    main()
