#!/usr/bin/env python3
"""Signs a firmware image and writes its manifest.json (ARCHITECTURE.md section 16).

  tools/make-manifest.py <firmware.bin> <private-key.pem> <manifest.json> [--version 1.3.0]

The signature is ECDSA P-256 over one line, "tama-fw <version> <size> <sha256>\\n", made with
`openssl dgst -sha256 -sign`. The version comes from version.txt unless --version is given.
The key is read by openssl only. This script never prints it.
"""
import argparse
import base64
import hashlib
import json
import pathlib
import subprocess
import sys

import fw_version

IMAGE_MAX = 0x1E0000  # one app slot, UPDATE_IMAGE_MAX in include/update.h


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("firmware")
    ap.add_argument("key")
    ap.add_argument("manifest")
    ap.add_argument("--version", help="MAJOR.MINOR.PATCH instead of version.txt (test vectors)")
    args = ap.parse_args()

    name, number = fw_version.parse(args.version) if args.version else fw_version.read()
    image = pathlib.Path(args.firmware).read_bytes()
    if not 0 < len(image) <= IMAGE_MAX:
        sys.exit(f"make-manifest: {args.firmware} is {len(image)} bytes, outside 1..{IMAGE_MAX}")
    sha = hashlib.sha256(image).hexdigest()
    line = f"tama-fw {number} {len(image)} {sha}\n".encode()

    signed = subprocess.run(["openssl", "dgst", "-sha256", "-sign", args.key], input=line, capture_output=True)
    if signed.returncode != 0 or not signed.stdout:
        sys.exit("make-manifest: openssl could not sign with the key (is it an EC P-256 private key?)")

    manifest = {"version": number, "name": name, "size": len(image), "sha256": sha,
                "sig": base64.b64encode(signed.stdout).decode()}
    pathlib.Path(args.manifest).write_text(json.dumps(manifest) + "\n")
    print(f"make-manifest: {name} ({number}), {len(image)} bytes, sha256 {sha}")


if __name__ == "__main__":
    main()
