#!/usr/bin/env python3
"""
RetroRadio – Release-Werkzeug für Online-Updates

Einmalig:
    pip install cryptography
    python tools/release.py keygen
        -> erzeugt  tools/update_private_key.pem   (GEHEIM halten, nie hochladen!)
        -> schreibt update_key.h (öffentlicher Schlüssel) in den Sketch-Ordner
        Danach den Sketch einmal neu flashen (per USB oder Web-Upload),
        damit das Radio den Schlüssel kennt.

Für jede neue Version:
    1. FW_VERSION in RetroRadio.ino erhöhen (z. B. "1.4")
    2. Arduino-IDE: Sketch -> Kompilierte Binärdatei exportieren
    3. python tools/release.py build --url-base https://github.com/NAME/REPO/releases/latest/download/
       -> legt im Ordner release/ an:  RetroRadio.bin  und  manifest.json
    4. Beide Dateien als Assets an ein neues GitHub-Release hängen
       (oder auf einen eigenen Webserver kopieren).

Im Radio (Web-Oberfläche -> Online-Update) als Adresse eintragen:
    https://github.com/NAME/REPO/releases/latest/download/manifest.json
"""
import argparse, base64, glob, hashlib, json, os, re, shutil, sys

HERE   = os.path.dirname(os.path.abspath(__file__))
SKETCH = os.path.dirname(HERE)
KEY    = os.path.join(HERE, "update_private_key.pem")
KEYH   = os.path.join(SKETCH, "update_key.h")


def need_crypto():
    try:
        from cryptography.hazmat.primitives import hashes, serialization   # noqa
        from cryptography.hazmat.primitives.asymmetric import ec            # noqa
    except ImportError:
        sys.exit("Bitte zuerst installieren:  pip install cryptography")


def keygen(args):
    need_crypto()
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    if os.path.exists(KEY) and not args.force:
        sys.exit(f"Schlüssel existiert schon: {KEY}\n"
                 "Mit --force neu erzeugen. ACHTUNG: Radios mit dem alten Schlüssel "
                 "akzeptieren dann keine Updates mehr, bis sie einmal per USB/Web neu geflasht sind.")
    key = ec.generate_private_key(ec.SECP256R1())
    with open(KEY, "wb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                  serialization.NoEncryption()))
    write_header(key.public_key())
    print(f"Privater Schlüssel: {KEY}  (geheim halten, sichern, NICHT hochladen)")
    print(f"Öffentlicher Schlüssel geschrieben nach: {KEYH}")
    print("-> Sketch jetzt neu kompilieren und einmal flashen.")


def write_header(pub):
    from cryptography.hazmat.primitives import serialization
    pem = pub.public_bytes(serialization.Encoding.PEM,
                           serialization.PublicFormat.SubjectPublicKeyInfo).decode()
    lines = "".join(f'  "{l}\\n"\n' for l in pem.strip().splitlines())
    with open(KEYH, "w", encoding="utf-8") as f:
        f.write("// RetroRadio – öffentlicher Schlüssel für signierte Online-Updates\n"
                "// Erzeugt mit tools/release.py keygen. Updates werden nur installiert,\n"
                "// wenn ihre Signatur zu diesem Schlüssel passt.\n"
                "#pragma once\n\n"
                "static const char UPDATE_PUBKEY[] =\n" + lines + ";\n")


def sketch_version():
    ino = os.path.join(SKETCH, "RetroRadio.ino")
    m = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', open(ino, encoding="utf-8").read())
    if not m:
        sys.exit("FW_VERSION nicht in RetroRadio.ino gefunden")
    return m.group(1)


def find_bin():
    cands = [p for p in glob.glob(os.path.join(SKETCH, "build", "**", "*.bin"), recursive=True)
             if p.endswith(".ino.bin") and "merged" not in p and "bootloader" not in p
             and "partitions" not in p]
    if not cands:
        sys.exit("Keine .ino.bin gefunden. In der Arduino-IDE: Sketch -> Kompilierte Binärdatei "
                 "exportieren, oder --bin angeben.")
    return max(cands, key=os.path.getmtime)


def build(args):
    version = args.version or sketch_version()
    src = args.bin or find_bin()
    data = open(src, "rb").read()
    if not data or data[0] != 0xE9:
        sys.exit(f"{src} ist keine ESP32-App-Firmware (erstes Byte muss 0xE9 sein). "
                 "Nicht die *.merged.bin verwenden!")
    if not re.search(rb"RetroRadio", data):
        print("Warnung: Der Text 'RetroRadio' kommt in der Datei nicht vor – richtige Firmware?")
    digest = hashlib.sha256(data).hexdigest()

    sig = ""
    if os.path.exists(KEY):
        need_crypto()
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import ec
        key = serialization.load_pem_private_key(open(KEY, "rb").read(), password=None)
        sig = base64.b64encode(key.sign(data, ec.ECDSA(hashes.SHA256()))).decode()
        # Gegenprobe mit dem öffentlichen Schlüssel
        key.public_key().verify(base64.b64decode(sig), data, ec.ECDSA(hashes.SHA256()))
    else:
        print("Hinweis: kein privater Schlüssel gefunden -> Update wird NICHT signiert "
              "(nur SHA-256). Radios mit Schlüssel in update_key.h lehnen es ab.")

    out = os.path.join(SKETCH, "release")
    os.makedirs(out, exist_ok=True)
    binname = "RetroRadio.bin"
    shutil.copyfile(src, os.path.join(out, binname))
    base = args.url_base.rstrip("/") + "/"
    manifest = {"version": version, "url": base + binname, "size": len(data),
                "sha256": digest, "sig": sig, "notes": args.notes or ""}
    with open(os.path.join(out, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
    print(f"Version   : {version}")
    print(f"Firmware  : {src}  ({len(data)} Bytes)")
    print(f"SHA-256   : {digest}")
    print(f"Signiert  : {'ja' if sig else 'NEIN'}")
    print(f"Erzeugt   : {out}{os.sep}{binname}  und  manifest.json")
    print("-> Beide Dateien an ein neues GitHub-Release anhängen (Tag z. B. v" + version + ").")


def main():
    ap = argparse.ArgumentParser(description="RetroRadio Release-Werkzeug")
    sub = ap.add_subparsers(dest="cmd", required=True)
    k = sub.add_parser("keygen", help="Schlüsselpaar erzeugen (einmalig)")
    k.add_argument("--force", action="store_true")
    b = sub.add_parser("build", help="Release-Dateien bauen")
    b.add_argument("--url-base", required=True,
                   help="Ordner-URL, unter der RetroRadio.bin liegen wird, z. B. "
                        "https://github.com/NAME/REPO/releases/latest/download/")
    b.add_argument("--bin", help="Pfad zur .ino.bin (sonst neueste aus build/)")
    b.add_argument("--version", help="Version (sonst FW_VERSION aus dem Sketch)")
    b.add_argument("--notes", help="Kurzer Änderungstext für die Web-Oberfläche")
    a = ap.parse_args()
    keygen(a) if a.cmd == "keygen" else build(a)


if __name__ == "__main__":
    main()
