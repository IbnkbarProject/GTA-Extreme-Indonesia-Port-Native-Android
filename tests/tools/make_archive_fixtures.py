#!/usr/bin/env python3
"""v1.1.0 (55) P06: regenerates tests/fixtures/archives/ (small archives the installer suites read).

Usage: python -I tests/tools/make_archive_fixtures.py [--7z "C:/Program Files/7-Zip/7z.exe"]

ZIP files come from Python's zipfile (names and attributes set by hand where a fixture needs a hostile entry).
7z files come from 7-Zip, run on a temporary folder of synthetic files. The committed fixtures are the ones the
suites check; this script is how they were made. RAR fixtures are not made here: the suites decode libarchive's
own RAR / RAR5 test archives from port/android/third_party/libarchive/libarchive/test at run time.
"""
import argparse
import os
import shutil
import subprocess
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "tests", "fixtures", "archives")

CS = bytes([0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x93, 0x0A])  # a tiny CLEO script: WAIT 0, TERMINATE
TEXT = "Pasang ke folder CLEO.\r\n".encode("ascii")


def info(name, mode=0o100644, method=zipfile.ZIP_DEFLATED):
    zi = zipfile.ZipInfo(name, date_time=(2026, 12, 19, 0, 0, 0))
    zi.compress_type = method
    zi.create_system = 3  # Unix, so external_attr carries the mode
    zi.external_attr = mode << 16
    return zi


def write_zip(path, entries):
    with zipfile.ZipFile(path, "w") as z:
        for zi, data in entries:
            z.writestr(zi, data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--7z", dest="seven", default="C:/Program Files/7-Zip/7z.exe")
    args = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)

    write_zip(os.path.join(OUT, "cleo_mod.zip"), [
        (info("Lampu Mod/", 0o40755), b""),
        (info("Lampu Mod/cleo/", 0o40755), b""),
        (info("Lampu Mod/cleo/sein.cs"), CS),
        (info("Lampu Mod/cleo/cleo_text/sein.txt"), b"[SEIN]\r\nKiri\r\n"),
        (info("Lampu Mod/Cara Instal.txt"), TEXT),
    ])
    write_zip(os.path.join(OUT, "stored.zip"), [
        (info("moonloader/hello.lua", method=zipfile.ZIP_STORED), b"print('halo')\n"),
    ])
    write_zip(os.path.join(OUT, "hostile_names.zip"), [
        (info("../evil.cs"), CS),
        (info("/abs.cs"), CS),
        (info("C:/drive.cs"), CS),
        (info("ok/..\\..\\back.cs"), CS),
        (info("ok/file.txt"), TEXT),
    ])
    write_zip(os.path.join(OUT, "symlink.zip"), [
        (info("cleo/link.cs", 0o120777), b"../../../../etc/hosts"),
        (info("cleo/real.cs"), CS),
    ])
    write_zip(os.path.join(OUT, "bomb.zip"), [
        (info("models/big.dff"), b"\0" * (3 * 1024 * 1024)),
    ])
    # a stored entry with one data byte changed: the CRC no longer matches
    with open(os.path.join(OUT, "stored.zip"), "rb") as f:
        whole = bytearray(f.read())
    at = whole.find(b"print('halo')")
    whole[at] ^= 0x20
    with open(os.path.join(OUT, "crc_bad.zip"), "wb") as f:
        f.write(whole)
    with open(os.path.join(OUT, "not_an_archive.bin"), "wb") as f:
        f.write(b"Ini bukan arsip. " * 8)

    tmp = tempfile.mkdtemp(prefix="gtaind_fixtures_")
    try:
        src = os.path.join(tmp, "src")
        os.makedirs(os.path.join(src, "modloader", "Mobil Baru"))
        os.makedirs(os.path.join(src, "cleo"))
        with open(os.path.join(src, "modloader", "Mobil Baru", "infernus.dff"), "wb") as f:
            f.write(bytes(range(256)) * 64)
        with open(os.path.join(src, "modloader", "Mobil Baru", "infernus.txd"), "wb") as f:
            f.write(b"TXD" * 4000)
        with open(os.path.join(src, "cleo", "mobil.cs"), "wb") as f:
            f.write(CS)

        def seven(name, *opts):
            out = os.path.join(OUT, name)
            if os.path.exists(out):
                os.remove(out)
            subprocess.run([args.seven, "a", "-bd", "-y"] + list(opts) + [out, "modloader", "cleo"], cwd=src,
                           check=True, stdout=subprocess.DEVNULL)

        seven("solid_lzma2.7z", "-t7z", "-m0=LZMA2", "-ms=on")
        seven("lzma_bcj.7z", "-t7z", "-m0=BCJ", "-m1=LZMA", "-ms=on")
        seven("ppmd.7z", "-t7z", "-m0=PPMd")
        seven("bzip2.7z", "-t7z", "-m0=BZip2")
        seven("encrypted.7z", "-t7z", "-pgtaind", "-mhe=off")
        seven("encrypted_headers.7z", "-t7z", "-pgtaind", "-mhe=on")
        seven("zip_aes.zip", "-tzip", "-pgtaind", "-mem=AES256")
        seven("zip_deflate64.zip", "-tzip", "-mm=Deflate64")
        # 7z keeps its header at the end: half the file has data but no directory
        with open(os.path.join(OUT, "solid_lzma2.7z"), "rb") as f:
            whole = f.read()
        with open(os.path.join(OUT, "truncated.7z"), "wb") as f:
            f.write(whole[: len(whole) // 2])
    finally:
        shutil.rmtree(tmp)
    for name in sorted(os.listdir(OUT)):
        print("%-24s %7d" % (name, os.path.getsize(os.path.join(OUT, name))))


main()
