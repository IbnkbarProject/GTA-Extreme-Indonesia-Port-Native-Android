"""Fetch the pinned Lua runtime. Pass a local archive for an offline build."""
import hashlib
import io
from pathlib import Path
import sys
import tarfile
import urllib.request

url = "https://www.lua.org/ftp/lua-5.1.5.tar.gz"
digest = "2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333"
data = Path(sys.argv[1]).read_bytes() if len(sys.argv) > 1 else urllib.request.urlopen(url, timeout=60).read()
if hashlib.sha256(data).hexdigest() != digest:
    raise SystemExit("Lua archive SHA-256 mismatch")
root = Path(__file__).resolve().parents[1] / "third_party/lua"
root.mkdir(exist_ok=True, parents=True)
with tarfile.open(fileobj=io.BytesIO(data)) as tar:
    for file in tar:
        name = Path(file.name).name
        if file.isfile() and (name == "COPYRIGHT" or (file.name.startswith("lua-5.1.5/src/") and name.endswith((".h", ".c")))):
            (root / name).write_bytes(tar.extractfile(file).read())
print("Lua 5.1.5 verified", digest)
