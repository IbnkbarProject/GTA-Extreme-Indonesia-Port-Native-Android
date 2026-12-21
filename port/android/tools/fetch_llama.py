"""Fetch the pinned llama.cpp (MIT) source for the optional ARM64 offline ASI AI runtime (libgtaind_asi_ai.so).

Usage: python -I port/android/tools/fetch_llama.py [llama.cpp-b13540.tar.gz]

Pass the tarball for an offline build. Checked against its pinned SHA-256 before extraction; members are written
only below port/android/third_party/llama.cpp/ (no absolute paths, no "..", no symlinks). Copies LICENSE to
port/android/app/src/main/assets/llama-LICENSE.txt.
"""
import hashlib
import io
from pathlib import Path, PurePosixPath
import shutil
import sys
import tarfile
import urllib.request

TAG = "b13540"
TOP = "llama.cpp-" + TAG
URL = "https://github.com/ggml-org/llama.cpp/archive/refs/tags/" + TAG + ".tar.gz"
SHA256 = "40a9ff079b3ea4b0f96b3268032ae9ba768858cd0a073b6c1831e7e1f2a18dda"

KEEP_PREFIXES = (
    "include/",
    "src/",
    "ggml/CMakeLists.txt",
    "ggml/cmake/",
    "ggml/include/",
    "ggml/src/",
    "vendor/",
    "cmake/",
    "CMakeLists.txt",
    "LICENSE",
)

SKIP_PARTS = (
    "ggml/src/ggml-cuda/",
    "ggml/src/ggml-vulkan/",
    "ggml/src/ggml-metal/",
    "ggml/src/ggml-sycl/",
    "ggml/src/ggml-opencl/",
    "ggml/src/ggml-cann/",
    "ggml/src/ggml-hip/",
    "ggml/src/ggml-musa/",
    "ggml/src/ggml-kompute/",
    "ggml/src/ggml-rpc/",
    "ggml/src/ggml-webgpu/",
    "ggml/src/ggml-hexagon/",
    "ggml/src/ggml-zdnn/",
)


def kept(rel):
    s = str(rel).replace("\\", "/")
    if any(s.startswith(p) for p in SKIP_PARTS):
        return False
    return any(s == p or s.startswith(p) for p in KEEP_PREFIXES)


def main():
    if len(sys.argv) not in (1, 2):
        raise SystemExit(__doc__)
    android_dir = Path(__file__).resolve().parents[1]
    third = android_dir / "third_party"
    assets = android_dir / "app" / "src" / "main" / "assets"
    if len(sys.argv) == 2:
        data = Path(sys.argv[1]).read_bytes()
    else:
        req = urllib.request.Request(URL, headers={"User-Agent": "gtaind-build"})
        data = urllib.request.urlopen(req, timeout=180).read()
    got = hashlib.sha256(data).hexdigest()
    if got != SHA256:
        raise SystemExit("llama.cpp archive SHA-256 mismatch: " + got)
    root = third / "llama.cpp"
    if root.exists():
        shutil.rmtree(root)
    root.mkdir(parents=True)
    written = 0
    license_bytes = None
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as tar:
        for member in tar:
            if not member.isfile():
                continue
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or not path.parts or path.parts[0] != TOP:
                raise SystemExit("llama.cpp: unexpected member " + repr(member.name))
            rel = PurePosixPath(*path.parts[1:])
            if not kept(rel):
                continue
            content = tar.extractfile(member).read()
            if str(rel) == "LICENSE":
                license_bytes = content
            out = root.joinpath(*rel.parts)
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(content)
            written += 1
    if license_bytes is None:
        raise SystemExit("llama.cpp: LICENSE missing in archive")
    assets.mkdir(parents=True, exist_ok=True)
    (assets / "llama-LICENSE.txt").write_bytes(license_bytes)
    print("%s verified %s (%d files)" % (TOP, got, written))


if __name__ == "__main__":
    main()
