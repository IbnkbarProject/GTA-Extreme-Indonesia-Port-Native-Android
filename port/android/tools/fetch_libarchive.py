"""Fetch the pinned libarchive (BSD-2-Clause) and xz/liblzma (0BSD) sources for the mod installer, and zlib
(zlib licence) for the host test suites only (the APK links the NDK's system libz).

Usage: python -I port/android/tools/fetch_libarchive.py [libarchive-3.8.11.tar.gz xz-5.8.5.tar.gz zlib-1.3.2.tar.gz]

Pass the three archives for an offline build. Each is checked against its pinned SHA-256 before anything is
extracted; members are written only below port/android/third_party/<name>/ (no absolute paths, no "..", no links).
"""
import hashlib
import io
from pathlib import Path, PurePosixPath
import shutil
import sys
import tarfile
import urllib.request

PACKAGES = [
    ("libarchive", "libarchive-3.8.11",
     "https://github.com/libarchive/libarchive/releases/download/v3.8.11/libarchive-3.8.11.tar.gz",
     "900fe9fc7237c2b04f090f3c3648de8fe597525771f5035016537ce2d667d12b"),
    ("xz", "xz-5.8.5",
     "https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.gz",
     "7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789"),
    ("zlib", "zlib-1.3.2",
     "https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz",
     "bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16"),
]
# what the builds need: the C library sources and headers, and the licence texts
KEEP = {
    "libarchive": ("libarchive/", "contrib/android/", "COPYING", "NEWS"),
    "xz": ("src/liblzma/", "src/common/", "COPYING", "COPYING.0BSD", "AUTHORS", "NEWS"),
    "zlib": None,  # the top folder's C sources and headers, and LICENSE
}


def kept(name, rel):
    if KEEP[name] is None:
        return len(rel.parts) == 1 and (rel.suffix in (".c", ".h") or rel.name in ("LICENSE", "README"))
    return str(rel).startswith(KEEP[name])

def main():
    if len(sys.argv) not in (1, 1 + len(PACKAGES)):
        raise SystemExit(__doc__)
    third = Path(__file__).resolve().parents[1] / "third_party"
    for i, (name, top, url, digest) in enumerate(PACKAGES):
        if len(sys.argv) > 1:
            data = Path(sys.argv[1 + i]).read_bytes()
        else:
            req = urllib.request.Request(url, headers={"User-Agent": "gtaind-build"})
            data = urllib.request.urlopen(req, timeout=120).read()
        got = hashlib.sha256(data).hexdigest()
        if got != digest:
            raise SystemExit("%s archive SHA-256 mismatch: %s" % (name, got))
        root = third / name
        if root.exists():
            shutil.rmtree(root)
        root.mkdir(parents=True)
        written = 0
        with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as tar:
            for member in tar:
                path = PurePosixPath(member.name)
                if path.is_absolute() or ".." in path.parts or not path.parts or path.parts[0] != top:
                    raise SystemExit("%s: unexpected member %r" % (name, member.name))
                rel = PurePosixPath(*path.parts[1:])
                if not member.isfile() or not kept(name, rel):
                    continue
                out = root.joinpath(*rel.parts)
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(tar.extractfile(member).read())
                written += 1
        print("%s verified %s (%d files)" % (top, digest, written))

main()
