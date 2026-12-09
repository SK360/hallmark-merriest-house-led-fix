#!/bin/bash
# Flash the ornament through the hold-button-at-boot fallback (macOS or Linux, needs arduino-cli).
# Use when a normal `arduino-cli upload` can't reset the board (e.g. a bad sketch broke USB).
#
#   tools/recover-upload.sh [sketch dir]      (default: OrnamentTwinkle)
#
# Steps it walks you through: unplug all power, then hold the ornament's button while
# plugging in USB. The LEDs turn blue, the bootloader opens for ~8 s, and this script
# uploads as soon as the port appears.
set -euo pipefail
cd "$(dirname "$0")/.."
SKETCH=${1:-OrnamentTwinkle}
FQBN=arduino:avr:leonardo

arduino-cli compile --fqbn "$FQBN" "$SKETCH"

port() { ls /dev/cu.usbmodem* /dev/ttyACM* 2>/dev/null | head -1 || true; }   # macOS, Linux

if [ -n "$(port)" ]; then
  echo ">>> Unplug the ornament's USB (and the power cord) ..."
  while [ -n "$(port)" ]; do sleep 0.2; done
fi
echo ">>> Now HOLD the button and plug in USB. Keep holding until the LEDs turn blue, then let go."
until P=$(port); [ -n "$P" ]; do sleep 0.1; done
echo ">>> Port $P appeared, uploading ..."
sleep 0.5
arduino-cli upload -p "$P" --fqbn "$FQBN" \
  --upload-property upload.use_1200bps_touch=false \
  --upload-property upload.wait_for_upload_port=false \
  "$SKETCH" || { echo ">>> Upload failed. Were the LEDs blue? If not, the button wasn't held long enough at power-up."; exit 1; }
echo ">>> Done."
