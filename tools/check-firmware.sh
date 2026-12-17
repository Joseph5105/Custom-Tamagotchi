#!/usr/bin/env bash
# Check a built firmware image. Run after `pio run -e <env>`.
#   tools/check-firmware.sh <env> [firmware.bin]
# Fails if the image is over the flash budget, or if the serial test hook
# is in the wrong build (it must be in m5stick-c-test and nowhere else).
set -euo pipefail

env="${1:?usage: tools/check-firmware.sh <env> [firmware.bin]}"
bin="${2:-.pio/build/$env/firmware.bin}"
budget_pct=85

# The app0 slot's size, read from the partition table the build wrote (32-byte entries:
# magic 0x50AA, type 0 = app, subtype 0x10 = ota_0, offset, size).
app_slot=$(python3 -c '
import struct, sys
table = open(sys.argv[1], "rb").read()
for i in range(0, len(table), 32):
    magic, kind, sub, offset, size = struct.unpack_from("<HBBII", table, i)
    if magic == 0x50AA and kind == 0 and sub == 0x10:
        print(size)
        break
' "$(dirname "$bin")/partitions.bin")
[[ -n "$app_slot" ]] || { echo "FAIL: no app0 partition in $(dirname "$bin")/partitions.bin"; exit 1; }

size=$(wc -c < "$bin" | tr -d ' ')
pct=$(( size * 100 / app_slot ))
hooks=$(LC_ALL=C grep -c -a '\[hook\]' "$bin" || true)

fail=0
report="$env: firmware.bin $size bytes, ${pct}% of the $app_slot-byte app slot (budget ${budget_pct}%), [hook] strings: $hooks"

if (( pct > budget_pct )); then
  echo "FAIL: $env is over the flash budget"; fail=1
fi
if [[ "$env" == "m5stick-c-test" ]]; then
  (( hooks > 0 )) || { echo "FAIL: test build is missing the serial test hook"; fail=1; }
else
  (( hooks == 0 )) || { echo "FAIL: $env contains the serial test hook (TAMA_TEST_HOOK leaked)"; fail=1; }
fi

echo "$report"
if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
  echo "- $( ((fail)) && echo '❌' || echo '✅' ) $report" >> "$GITHUB_STEP_SUMMARY"
fi
exit $fail
