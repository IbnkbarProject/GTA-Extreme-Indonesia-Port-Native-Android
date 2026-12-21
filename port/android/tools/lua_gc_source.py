"""Generate only lgc.c from pinned Lua 5.1.5 for both host tests and Android."""
from pathlib import Path
import sys


def generate(source, dest):
    # TString stores payload after its header. Clang sees zero bytes available
    # at (ts+1) and lowers strchr to __strchr_chk(..., 0) on Android. Respect
    # the stored length and the original first-NUL semantics, with FORTIFY on.
    old = """    weakkey = (strchr(svalue(mode), 'k') != NULL);
    weakvalue = (strchr(svalue(mode), 'v') != NULL);"""
    new = """    size_t n;
    const char *bytes = svalue(mode);
    const size_t len = rawtsvalue(mode)->tsv.len;
    for (n = 0; n < len && bytes[n] != 0; ++n) {
      if (bytes[n] == 'k') weakkey = 1;
      if (bytes[n] == 'v') weakvalue = 1;
      if (weakkey && weakvalue) break;
    }"""
    text = Path(source).read_text(encoding="utf-8")
    if text.count(old) != 1:
        raise ValueError("Unexpected Lua GC weak table source. Check pinned Lua 5.1.5")
    output = text.replace(old, new).encode("utf-8")
    path = Path(dest)
    if not path.exists() or path.read_bytes() != output:
        path.write_bytes(output)


if __name__ == "__main__":
    generate(*sys.argv[1:])
