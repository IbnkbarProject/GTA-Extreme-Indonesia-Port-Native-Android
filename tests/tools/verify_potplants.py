"""Read-only check for the mixed palm assets shipped in GTA EI v7.1.

Usage: python -I tests/tools/verify_potplants.py <path-to-gta3.img>
Verifies name resolution, not GPU output. The reference archive is not distributed.
"""
import argparse
from pathlib import Path
import struct


def chunks(buf):
    offset = 0
    while offset + 12 <= len(buf):
        tag, size, version = struct.unpack_from("<III", buf, offset)
        if not tag and not size:
            break  # sector padding
        offset += 12
        if size > len(buf) - offset:
            raise ValueError("RenderWare chunk exceeds container")
        yield tag, buf[offset:offset + size]
        offset += size


def name(raw):
    return raw.split(b"\0", 1)[0].lower()


def materials(buf, depth=0):
    if depth > 10:
        raise ValueError("Unexpected DFF nesting")
    for tag, payload in chunks(buf):
        if tag == 6:  # texture, first string is the name, second is the mask
            yield next(name(b) for t, b in chunks(payload) if t == 2)
        elif tag in (16, 26, 15, 8, 7):
            yield from materials(payload, depth + 1)


def dictionary(buf):
    kind, entries = next(chunks(buf))
    assert kind == 22
    for tag, payload in chunks(entries):
        if tag == 21:  # native PC texture
            struct_tag, header = next(chunks(payload))
            assert struct_tag == 1 and len(header) >= 88
            yield name(header[8:40])


def verify(stream):
    magic, count = struct.unpack("<4sI", stream.read(8))
    assert magic == b"VER2" and count < 1000000
    toc = {name(f): (o, a or b) for o, a, b, f in
           struct.iter_unpack("<IHH24s", stream.read(count * 32))}

    def read(filename):
        sector, size = toc[filename]
        assert 0 < size <= 8192
        stream.seek(sector * 2048)
        return stream.read(size * 2048)

    local = set(dictionary(read(b"gta_potplants.txd")))
    parent = set(dictionary(read(b"gta_tree_palm.txd")))
    assert b"kb_teracota_pot64" in local & parent
    assert b"palm3" in parent - local
    for model in (b"veg_palmkb1.dff", b"veg_palmkb7.dff"):
        needs = set(materials(read(model)))
        missing = needs - local
        assert missing == {b"palm3", b"dirtgaz64b", b"kbbark_test1"}
        assert not missing - parent
        print(model.decode(), "missing before:", sorted(missing), "unresolved with parent: 0")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    with parser.parse_args().archive.open("rb") as archive:
        verify(archive)
