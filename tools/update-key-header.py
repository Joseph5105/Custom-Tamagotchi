#!/usr/bin/env python3
"""The firmware signing key's public half in include/update_key.h (ARCHITECTURE.md section 16).

  tools/update-key-header.py write <key.pem> [--test]  rewrite include/update_key.h from a public
                                                       or private P-256 key (only the public half
                                                       is written)
  tools/update-key-header.py check <key.pem>           exit 1 unless include/update_key.h holds this
                                                       key's public half and is not a test key
  tools/update-key-header.py point <key.pem>           print the public point as 130 hex digits

openssl reads the key file. This script never prints or stores a private key.
"""
import argparse
import pathlib
import re
import subprocess
import sys

HEADER = pathlib.Path(__file__).resolve().parent.parent / "include/update_key.h"
# A P-256 SubjectPublicKeyInfo, up to the point's 65 bytes.
SPKI_PREFIX = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200")


def public_point(pem):
    for extra in ([], ["-pubin"]):
        out = subprocess.run(["openssl", "pkey", *extra, "-in", pem, "-pubout", "-outform", "DER"],
                             capture_output=True)
        if out.returncode == 0:
            der = out.stdout
            if len(der) != len(SPKI_PREFIX) + 65 or not der.startswith(SPKI_PREFIX):
                sys.exit("update-key-header: the key is not an EC P-256 (prime256v1) key")
            return der[len(SPKI_PREFIX):]
    sys.exit(f"update-key-header: openssl could not read a key from {pem}")


def header_text(point, test):
    rows = ",\n".join("  " + ", ".join(f"0x{b:02x}" for b in point[i:i + 13]) for i in range(0, 65, 13))
    note = ("// TEST KEY. Its private half was deleted once the test vectors were signed, so nothing can\n"
            "// be signed for it, and release.yml refuses to publish a build that holds it. Before the\n"
            "// first release, replace it with your own key (ARCHITECTURE.md, the 12a block).\n"
            if test else
            "// The real key. Its private half is the FW_SIGNING_KEY repo secret and your offline copy.\n")
    return ("#pragma once\n#include <stdint.h>\n\n"
            "// The public half of the firmware signing key (ARCHITECTURE.md section 16): an update installs\n"
            "// only if its manifest's signature verifies against this point (0x04, X, Y). Written by\n"
            "// tools/update-key-header.py. Changing keys is a rewrite of this file and nothing else.\n"
            f"{note}"
            f"constexpr bool UPDATE_KEY_IS_TEST = {'true' if test else 'false'};\n"
            f"constexpr uint8_t UPDATE_PUBLIC_KEY[65] = {{\n{rows},\n}};\n")


def header_point():
    text = HEADER.read_text()
    test = re.search(r"UPDATE_KEY_IS_TEST\s*=\s*(true|false)", text)
    body = re.search(r"UPDATE_PUBLIC_KEY\[65\]\s*=\s*\{([^}]*)\}", text)
    if not test or not body:
        sys.exit(f"update-key-header: {HEADER} is not in the expected form")
    point = bytes(int(b, 16) for b in re.findall(r"0x([0-9a-fA-F]{2})", body.group(1)))
    if len(point) != 65:
        sys.exit(f"update-key-header: {HEADER} holds {len(point)} bytes, not 65")
    return point, test.group(1) == "true"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["write", "check", "point"])
    ap.add_argument("key")
    ap.add_argument("--test", action="store_true", help="mark the key as a test key (write only)")
    args = ap.parse_args()

    point = public_point(args.key)
    if args.command == "write":
        HEADER.write_text(header_text(point, args.test))
        print(f"update-key-header: wrote {HEADER.name} ({'test' if args.test else 'real'} key)")
    elif args.command == "point":
        print(point.hex())
    else:
        built, test = header_point()
        if test:
            sys.exit("update-key-header: include/update_key.h still holds the TEST key. "
                     "Replace it with the real public key first (ARCHITECTURE.md, 12a).")
        if built != point:
            sys.exit("update-key-header: FW_SIGNING_KEY does not match the public key in include/update_key.h")
        print("update-key-header: the key matches include/update_key.h")


if __name__ == "__main__":
    main()
