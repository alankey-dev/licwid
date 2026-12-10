#!/bin/sh
# Build and install over Wi-Fi: LICWID_CODE=xxxxxxxx tools/ota.sh [host]
set -e
cd "$(dirname "$0")/.."
: "${LICWID_CODE:?set it to the update code from the Wi-Fi screen on the timer}"
pio run
curl --fail-with-body --show-error --max-time 180 \
  -H "X-Update-Code: $LICWID_CODE" \
  -F "firmware=@.pio/build/amoled175c/firmware.bin" \
  "http://${1:-licwid.local}/api/update"
echo
