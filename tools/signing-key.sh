#!/usr/bin/env bash
# Writes the FW_SIGNING_KEY secret to a file only this user can read, for release.yml.
#   FW_SIGNING_KEY="$(cat key.pem)" tools/signing-key.sh <out.pem>
# Fails with a clear message if the secret is empty or is not an EC P-256 private key.
# Never prints the key.
set -euo pipefail

out="${1:?usage: tools/signing-key.sh <out.pem>}"
if [[ -z "${FW_SIGNING_KEY:-}" ]]; then
  echo "::error::The FW_SIGNING_KEY secret is not set, so this release cannot be signed. Add it under Settings > Secrets and variables > Actions (ARCHITECTURE.md, the 12a block)."
  exit 1
fi
umask 077
printf '%s\n' "$FW_SIGNING_KEY" > "$out"
if ! openssl pkey -in "$out" -noout 2>/dev/null || ! openssl pkey -in "$out" -text_pub -noout 2>/dev/null | grep -q prime256v1; then
  rm -f "$out"
  echo "::error::FW_SIGNING_KEY is not an EC P-256 (prime256v1) private key in PEM form."
  exit 1
fi
echo "signing-key: FW_SIGNING_KEY is a P-256 key"
