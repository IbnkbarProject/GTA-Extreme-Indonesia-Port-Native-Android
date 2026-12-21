"""Pinned Java instruction decoder for Android and host tests (MIT)."""
import hashlib
from pathlib import Path
from urllib.request import urlopen

folder = Path(__file__).resolve().parents[1] / "third_party" / "iced"
folder.mkdir(exist_ok=True, parents=True)
for url, checksum in [
    ("https://repo.maven.apache.org/maven2/io/github/icedland/iced/iced-x86/1.21.0/iced-x86-1.21.0.jar",
     "7e3bd186a4a96a20c980c67f75fd522c23fbedb51ee817eb7c5117e4815cc7d7"),
    ("https://raw.githubusercontent.com/icedland/iced/v1.21.0/LICENSE.txt",
     "93a47598376fd3f276b631e75149340087153c6ff1635a53c5790249e9124e2d"),
]:
    dest = folder / url.split("/")[-1]
    if dest.exists() and hashlib.sha256(dest.read_bytes()).hexdigest() == checksum:
        continue
    with urlopen(url, timeout=30) as response:
        data = response.read(2000000)
    if hashlib.sha256(data).hexdigest() != checksum:
        raise SystemExit("unexpected hash for " + dest.name)
    dest.write_bytes(data)
