#!/usr/bin/env python3
"""Builds the launcher vault's data, app/src/main/cpp/vault/vault_blob.inc.

The community link, the donation QRIS image, (Phase 7E) the YouTube channel link and (v1.0.0) the Telegram bot token
and chat id that port.log reports go to (LogReporter.java) are encrypted with ChaCha20 (RFC 8439). Each item's key and nonce are
SHA-256(salt || SHA-256(signing certificate DER) || application id || tag), so only an APK signed with that
certificate, under that application id, can open them (vault_core.cpp). Only ciphertext, a salt split over two
masked tables and the masked SHA-256 of each plaintext go into the library; nothing in res/, assets/ or classes.dex.

Run it again whenever the signing key, the link or the image changes:

    python port/android/tools/gen_vault.py --props <keystore.properties> --qris <qris.jpg> --link <url> \
        --youtube <url> --report-props <telegram_report.properties>
    python port/android/tools/gen_vault.py --props <keystore.properties> --check-apk <app.apk>   # cert matches?

keystore.properties has storeFile, storePassword, keyAlias and keyPassword (the build's own, app/build.gradle).
telegram_report.properties has botToken= and chatId=; it is kept outside the repository, like the keystore. The
script never prints either value (only their lengths go into the generated file's header).
The certificate is `keytool -exportcert`'s DER, which is what Android's Signature.toByteArray() returns.
"""
import argparse
import hashlib
import os
import secrets
import struct
import subprocess
import sys
import tempfile

APP_ID = b"mu.alma.gtasa.gtaind"
ITEM_LINK, ITEM_QRIS, ITEM_YOUTUBE, ITEM_REPORT_BOT_TOKEN, ITEM_REPORT_CHAT_ID = 0, 1, 2, 3, 4
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "src", "main", "cpp", "vault",
                   "vault_blob.inc")


def read_props(path):
    props = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#") and "=" in line:
                k, v = line.split("=", 1)
                props[k.strip()] = v.strip().replace("\\:", ":")
    return props


def cert_der(props):
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "cert.der")
        subprocess.run(["keytool", "-exportcert", "-alias", props["keyAlias"], "-keystore", props["storeFile"],
                        "-storepass", props["storePassword"], "-file", out],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        with open(out, "rb") as f:
            return f.read()


def rotl(x, n):
    return ((x << n) | (x >> (32 - n))) & 0xFFFFFFFF


def chacha20(key, nonce, counter, data):
    const = [0x61707865, 0x3320646e, 0x79622d32, 0x6b206574]
    k = list(struct.unpack("<8I", key))
    n = list(struct.unpack("<3I", nonce))
    out = bytearray(len(data))
    for block in range((len(data) + 63) // 64):
        s = const + k + [(counter + block) & 0xFFFFFFFF] + n
        x = s[:]
        for _ in range(10):
            for a, b, c, d in ((0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),
                               (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)):
                x[a] = (x[a] + x[b]) & 0xFFFFFFFF; x[d] = rotl(x[d] ^ x[a], 16)
                x[c] = (x[c] + x[d]) & 0xFFFFFFFF; x[b] = rotl(x[b] ^ x[c], 12)
                x[a] = (x[a] + x[b]) & 0xFFFFFFFF; x[d] = rotl(x[d] ^ x[a], 8)
                x[c] = (x[c] + x[d]) & 0xFFFFFFFF; x[b] = rotl(x[b] ^ x[c], 7)
        stream = struct.pack("<16I", *[(x[i] + s[i]) & 0xFFFFFFFF for i in range(16)])
        chunk = data[block * 64:block * 64 + 64]
        out[block * 64:block * 64 + len(chunk)] = bytes(p ^ q for p, q in zip(chunk, stream))
    return bytes(out)


def self_test():
    # RFC 8439 §2.4.2
    key = bytes(range(32))
    nonce = bytes.fromhex("000000000000004a00000000")
    text = (b"Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, "
            b"sunscreen would be it.")
    ct = chacha20(key, nonce, 1, text)
    assert ct[:16].hex() == "6e2e359a2568f98041ba0728dd0d6981", ct[:16].hex()


def salt_mask(i):
    return ((i * 0x3B + 0xA7) ^ (i << 3)) & 0xFF


def salt_tables(salt):
    table = bytearray(secrets.token_bytes(64))  # filler where no salt byte goes
    for i in range(32):
        table[(i * 13 + 5) & 63] = salt[i] ^ salt_mask(i)
    return bytes(table[:32]), bytes(table[32:])


def derive(salt, cert_sha, kind, item):
    return hashlib.sha256(salt + cert_sha + APP_ID + bytes([ord(kind), item])).digest()


def masked_digest(plain, salt):
    d = hashlib.sha256(plain).digest()
    return bytes(d[i] ^ salt[(i * 5 + 1) & 31] ^ ((0x5A + i * 0x11) & 0xFF) for i in range(32))


def c_array(name, data):
    lines = ["static const uint8_t %s[%d] = {" % (name, len(data))]
    for i in range(0, len(data), 24):
        lines.append("    " + ",".join("0x%02x" % b for b in data[i:i + 24]) + ",")
    lines.append("};")
    return "\n".join(lines)


def apk_cert_sha256(apk):
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT") or \
        os.path.join(os.environ.get("LOCALAPPDATA", ""), "Android", "Sdk")
    tools = os.path.join(sdk, "build-tools")
    versions = sorted(os.listdir(tools)) if os.path.isdir(tools) else []
    for v in reversed(versions):
        for name in ("apksigner.bat", "apksigner"):
            exe = os.path.join(tools, v, name)
            if os.path.exists(exe):
                out = subprocess.run([exe, "verify", "--print-certs", apk], check=True, capture_output=True,
                                     text=True, shell=name.endswith(".bat")).stdout
                for line in out.splitlines():
                    if "certificate SHA-256 digest:" in line:
                        return line.split(":")[-1].strip()
    raise SystemExit("apksigner not found under " + tools)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--props", required=True, help="the signing key's keystore.properties")
    ap.add_argument("--qris", help="the QRIS JPEG, stored byte for byte")
    ap.add_argument("--link", help="the community link")
    ap.add_argument("--youtube", help="the YouTube channel link")
    ap.add_argument("--report-props", help="telegram_report.properties: botToken= and chatId= (v1.0.0)")
    ap.add_argument("--check-apk", help="only check that this APK is signed with the key")
    args = ap.parse_args()

    self_test()
    der = cert_der(read_props(args.props))
    cert_sha = hashlib.sha256(der).digest()
    if args.check_apk:
        got = apk_cert_sha256(args.check_apk)
        print("keystore cert SHA-256", cert_sha.hex())
        print("APK      cert SHA-256", got)
        sys.exit(0 if got.lower() == cert_sha.hex() else 1)
    if not args.qris or not args.link or not args.youtube or not args.report_props:
        ap.error("--qris, --link, --youtube and --report-props are needed to build the vault")
    report = read_props(args.report_props)
    token = report.get("botToken", "").encode("utf-8")
    chat = report.get("chatId", "").encode("utf-8")
    if not token or not chat:
        ap.error("--report-props needs botToken= and chatId= (the values are not printed)")

    with open(args.qris, "rb") as f:
        qris = f.read()
    link = args.link.encode("utf-8")
    youtube = args.youtube.encode("utf-8")
    salt = secrets.token_bytes(32)
    lo, hi = salt_tables(salt)

    items = {}
    for item, plain in ((ITEM_LINK, link), (ITEM_QRIS, qris), (ITEM_YOUTUBE, youtube),
                        (ITEM_REPORT_BOT_TOKEN, token), (ITEM_REPORT_CHAT_ID, chat)):
        key = derive(salt, cert_sha, "K", item)
        nonce = derive(salt, cert_sha, "N", item)[:12]
        ct = chacha20(key, nonce, 1, plain)
        assert chacha20(key, nonce, 1, ct) == plain
        items[item] = (ct, masked_digest(plain, salt))

    text = "\n\n".join([
        "// Generated by port/android/tools/gen_vault.py: do not edit. Signing certificate SHA-256 %s,\n"
        "// application id %s, link %d bytes, QRIS %d bytes (SHA-256 %s), YouTube link %d bytes,\n"
        "// report bot token %d bytes, report chat id %d bytes" % (
            cert_sha.hex(), APP_ID.decode(), len(link), len(qris), hashlib.sha256(qris).hexdigest(), len(youtube),
            len(token), len(chat)),
        c_array("kSaltLo", lo),
        c_array("kCtLink", items[ITEM_LINK][0]),
        c_array("kDigestYoutube", items[ITEM_YOUTUBE][1]),
        c_array("kDigestQris", items[ITEM_QRIS][1]),
        c_array("kCtQris", items[ITEM_QRIS][0]),
        c_array("kDigestLink", items[ITEM_LINK][1]),
        c_array("kCtYoutube", items[ITEM_YOUTUBE][0]),
        c_array("kDigestReportChat", items[ITEM_REPORT_CHAT_ID][1]),
        c_array("kCtReportToken", items[ITEM_REPORT_BOT_TOKEN][0]),
        c_array("kDigestReportToken", items[ITEM_REPORT_BOT_TOKEN][1]),
        c_array("kCtReportChat", items[ITEM_REPORT_CHAT_ID][0]),
        c_array("kSaltHi", hi),
    ]) + "\n"
    with open(OUT, "w", encoding="ascii", newline="\n") as f:
        f.write(text)
    print("wrote", os.path.normpath(OUT))
    print("cert SHA-256", cert_sha.hex())
    print("QRIS", len(qris), "bytes, SHA-256", hashlib.sha256(qris).hexdigest())
    print("report items: 2 (values not printed)")


if __name__ == "__main__":
    main()
