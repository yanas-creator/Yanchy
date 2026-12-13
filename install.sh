#!/bin/sh
# Release + flash script.
#
# Workflow (one command = one release on the wrist):
#   1. detect the bump type from the last commit (conventional-commit prefixes)
#   2. bump RELEASE in platformio.ini (patch/minor/major)
#   3. commit the bump
#   4. flash the watch (pio run --target upload)
#   5. tag the flashed commit (git tag -a vX.Y.Z) — "what is on the wrist"
#
# Bump detection (from the last commit message):
#   - "BREAKING CHANGE" / "!:" (feat!/fix!/...)  -> major
#   - "feat:" / "feat(...)"                      -> minor
#   - everything else (fix/refactor/perf/docs/chore) -> patch
#
# Usage:
#   ./install.sh            # auto-detect the bump from the last commit
#   ./install.sh patch      # force patch
#   ./install.sh minor      # force minor
#   ./install.sh major      # force major
#
# The tag is only created after a successful flash, so it always marks the
# firmware actually on the device (AGENTS.md versioning rule).

set -e

# --- 1. detect the bump type ---------------------------------------------
if [ -n "$1" ]; then
    BUMP="$1"
else
    LAST=$(git log -1 --format=%B)
    case "$LAST" in
        *"BREAKING CHANGE"*|*"feat!"*|*"fix!"*|*"refactor!"*|*"perf!"*|*"feat("*"!"*|*"fix("*"!"*|*"refactor("*"!"*|*"perf("*"!"*)
            BUMP=major ;;
        *"feat:"*|*"feat("*)
            BUMP=minor ;;
        *)
            BUMP=patch ;;
    esac
    echo "Last commit suggests: ${BUMP} bump"
fi

# --- 2. read current version from platformio.ini -------------------------
CURRENT=$(grep -oE 'RELEASE=v[0-9]+\.[0-9]+\.[0-9]+' platformio.ini | head -1 | cut -d= -f2 | sed 's/^v//')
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

# --- 3. confirm (guardrail) ----------------------------------------------
printf "Release %s -> %s (%s bump). Flash and tag? [Y/n] " "$CURRENT" "$NEW" "$BUMP"
read -r REPLY
case "$REPLY" in
    n|N|no|No|NO) echo "Aborted."; exit 0 ;;
esac

# --- 4. bump RELEASE in platformio.ini -----------------------------------
sed -i "s/RELEASE=v[0-9]*\.[0-9]*\.[0-9]*/RELEASE=${NEW}/" platformio.ini
echo "Bumped RELEASE: ${CURRENT} -> ${NEW}"

# --- 5. commit the bump ---------------------------------------------------
git add platformio.ini
git commit -m "chore: bump RELEASE to ${NEW}"

# --- 6. flash the watch ---------------------------------------------------
echo "flashing device..."
pio run --target upload -e esp32dev

# --- 7. tag the flashed commit -------------------------------------------
git tag -a "$NEW" -m "${NEW}: flashed to watch"
echo "Tagged ${NEW} (flashed to watch)"

# --- erase-flash helper (uncomment manually if needed) -------------------
#~/.platformio/packages/tool-esptool/esptool --port /dev/ttyACM0 erase-flash
