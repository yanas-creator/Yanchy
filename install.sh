#!/bin/sh
# Release + flash script.
#
# Workflow (one command = one release on the wrist):
#   1. bump RELEASE in platformio.ini (patch/minor/major, default patch)
#   2. commit the bump
#   3. flash the watch (pio run --target upload)
#   4. tag the flashed commit (git tag -a vX.Y.Z) — "what is on the wrist"
#
# Usage:
#   ./install.sh            # patch bump (v1.7.2 -> v1.7.3) + flash + tag
#   ./install.sh minor      # minor bump (v1.7.2 -> v1.8.0)
#   ./install.sh major      # major bump (v1.7.2 -> v2.0.0)
#
# The tag is only created after a successful flash, so it always marks the
# firmware actually on the device (AGENTS.md versioning rule).

set -e

BUMP="${1:-patch}"

# --- 1. read current version from platformio.ini -------------------------
CURRENT=$(grep -oE 'RELEASE=v[0-9]+\.[0-9]+\.[0-9]+' platformio.ini | head -1 | cut -d= -f2)
if [ -z "$CURRENT" ]; then
    echo "ERROR: could not read RELEASE from platformio.ini" >&2
    exit 1
fi

MAJOR=$(echo "$CURRENT" | cut -d. -f1)
MINOR=$(echo "$CURRENT" | cut -d. -f2)
PATCH=$(echo "$CURRENT" | cut -d. -f3)

case "$BUMP" in
    patch) PATCH=$((PATCH + 1)) ;;
    minor) MINOR=$((MINOR + 1)); PATCH=0 ;;
    major) MAJOR=$((MAJOR + 1)); MINOR=0; PATCH=0 ;;
    *) echo "ERROR: unknown bump '$BUMP' (use patch|minor|major)" >&2; exit 1 ;;
esac

NEW="v${MAJOR}.${MINOR}.${PATCH}"

# --- 2. bump RELEASE in platformio.ini -----------------------------------
sed -i "s/RELEASE=v[0-9]*\.[0-9]*\.[0-9]*/RELEASE=${NEW}/" platformio.ini
echo "Bumped RELEASE: ${CURRENT} -> ${NEW}"

# --- 3. commit the bump ---------------------------------------------------
git add platformio.ini
git commit -m "chore: bump RELEASE to ${NEW}"

# --- 4. flash the watch ---------------------------------------------------
echo "flashing device..."
pio run --target upload -e esp32dev

# --- 5. tag the flashed commit -------------------------------------------
git tag -a "$NEW" -m "${NEW}: flashed to watch"
echo "Tagged ${NEW} (flashed to watch)"

# --- erase-flash helper (uncomment manually if needed) -------------------
#~/.platformio/packages/tool-esptool/esptool --port /dev/ttyACM0 erase-flash
