#!/usr/bin/env python3
"""Writes test/test_update/vectors.h: manifests signed by two throwaway P-256 test keys.

  test/test_update/make_vectors.py <test-key.pem> <other-key.pem>

Signs through tools/make-manifest.py, the release workflow's own signer. Only the public halves
and the signed manifests are written. The keys were deleted after the run on 2026-12-17, so
new vectors need two new keys, and include/update_key.h is not touched.
"""
import base64
import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
TOOLS = HERE.parent.parent / "tools"
IMAGE = b"".join(f"tama test image line {i:04d}\n".encode() for i in range(1024))


def point(pem):
    out = subprocess.run([sys.executable, TOOLS / "update-key-header.py", "point", pem],
                         capture_output=True, text=True, check=True)
    return bytes.fromhex(out.stdout.strip())


def manifest(image_path, key, version, tmp):
    out = pathlib.Path(tmp) / "m.json"
    subprocess.run([sys.executable, TOOLS / "make-manifest.py", image_path, key, out, "--version", version],
                   check=True, capture_output=True)
    return out.read_text().strip()


def c_bytes(name, data):
    rows = ",\n".join("  " + ", ".join(f"0x{b:02x}" for b in data[i:i + 13]) for i in range(0, len(data), 13))
    return f"constexpr uint8_t {name}[{len(data)}] = {{\n{rows},\n}};\n"


def c_string(name, text):
    return f"constexpr char {name}[] = {json.dumps(text)};\n"


def main():
    test_key, other_key = sys.argv[1:3]
    with tempfile.TemporaryDirectory() as tmp:
        image = pathlib.Path(tmp) / "image.bin"
        image.write_bytes(IMAGE)
        # ECDSA signs with a random nonce. Retry until r and s both have their top bit clear, so
        # GOOD's DER is 70 bytes and the DER tests have room to add 2 bytes under the 72-byte limit.
        for _ in range(64):
            good = manifest(image, test_key, "1.3.0", tmp)
            if len(base64.b64decode(json.loads(good)["sig"])) == 70:
                break
        else:
            sys.exit("no 70-byte signature in 64 tries")
        other = manifest(image, other_key, "1.3.0", tmp)
        old = manifest(image, test_key, "1.1.0", tmp)
        top = manifest(image, test_key, "99.99.99", tmp)
    fields = json.loads(good)
    out = ["// Written by make_vectors.py. Do not edit. The keys that signed these are deleted.\n",
           "#pragma once\n#include <stdint.h>\n\n",
           "// The image every manifest describes: 1,024 lines of \"tama test image line NNNN\\n\".\n",
           f"constexpr uint32_t IMAGE_SIZE = {len(IMAGE)};\n",
           c_bytes("IMAGE_SHA256", hashlib.sha256(IMAGE).digest()),
           "\n// The public halves of the two test keys.\n",
           c_bytes("TEST_PUBLIC_KEY", point(test_key)),
           c_bytes("OTHER_PUBLIC_KEY", point(other_key)),
           "\n// 1.3.0 signed by the test key, as tools/make-manifest.py writes it. Its DER is 70 bytes.\n",
           c_string("GOOD", good),
           c_string("GOOD_SHA256_HEX", fields["sha256"]),
           c_string("GOOD_SIG_B64", fields["sig"]),
           "// The same, signed by the other key.\n",
           c_string("OTHER_KEY", other),
           "// 1.1.0, validly signed by the test key: a replay of an old release.\n",
           c_string("OLD", old),
           "// 99.99.99, the highest version, signed by the test key.\n",
           c_string("TOP", top)]
    (HERE / "vectors.h").write_text("".join(out))
    print("wrote vectors.h")


if __name__ == "__main__":
    main()
