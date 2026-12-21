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
#   ./install.sh              # auto-detect the bump from the last commit
#   ./install.sh patch        # force the bump (patch | minor | major)
#   ./install.sh --dry        # show the plan, change nothing
#   ./install.sh --push       # push master + tags after tagging
#   ./install.sh --yes        # skip the confirmation prompt
#
# Environment:
#   PORT   serial port to flash (default /dev/ttyACM0; probed before flashing)
#
# Guards, all checked before touching the repo: pio installed, clean working
# tree, tag not already existing, serial port present. The tag is only created
# after a successful flash, so it always marks the firmware actually on the
# device (AGENTS.md versioning rule).

set -e

PORT="${PORT:-/dev/ttyACM0}"
BUMP=""
DRY=0
PUSH=0
YES=0

for ARG in "$@"; do
    case "$ARG" in
        patch | minor | major) BUMP="$ARG" ;;
        --dry) DRY=1 ;;
        --push) PUSH=1 ;;
        --yes | -y) YES=1 ;;
        *)
            echo "ERROR: unknown argument '$ARG' (patch|minor|major|--dry|--push|--yes)" >&2
            exit 1
            ;;
    esac
done

die() {
    echo "ERROR: $*" >&2
    exit 1
}

# --- 1. read current version from platformio.ini -------------------------
CURRENT=$(grep -oE 'RELEASE=v[0-9]+\.[0-9]+\.[0-9]+' platformio.ini | head -1 | cut -d= -f2 | sed 's/^v//')
[ -n "$CURRENT" ] || die "could not read RELEASE from platformio.ini"

MAJOR=$(echo "$CURRENT" | cut -d. -f1)
MINOR=$(echo "$CURRENT" | cut -d. -f2)
PATCH=$(echo "$CURRENT" | cut -d. -f3)

# --- 2. detect / validate the bump type ----------------------------------
if [ -z "$BUMP" ]; then
    LAST=$(git log -1 --format=%B)
    case "$LAST" in
        *"BREAKING CHANGE"* | *"feat!"* | *"fix!"* | *"refactor!"* | *"perf!"* | *"feat("*"!"* | *"fix("*"!"* | *"refactor("*"!"* | *"perf("*"!"*)
            BUMP=major ;;
        *"feat:"* | *"feat("*)
            BUMP=minor ;;
        *)
            BUMP=patch ;;
    esac
    echo "Last commit suggests: ${BUMP} bump"
fi

case "$BUMP" in
    patch) PATCH=$((PATCH + 1)) ;;
    minor) MINOR=$((MINOR + 1)); PATCH=0 ;;
    major) MAJOR=$((MAJOR + 1)); MINOR=0; PATCH=0 ;;
    *) die "unknown bump '$BUMP' (use patch|minor|major)" ;;
esac

NEW="v${MAJOR}.${MINOR}.${PATCH}"

# --- 3. guards (before anything is mutated) ------------------------------
command -v pio >/dev/null 2>&1 || die "pio not found in PATH (install PlatformIO first)"

# A dirty tree would flash working-tree code the tag does not contain: the tag
# must mark exactly what is on the wrist, so require a clean tree.
if [ -n "$(git status --porcelain)" ]; then
    die "working tree not clean — commit or stash first (the tag must match the flashed code)"
fi

if git tag -l "$NEW" | grep -q .; then
    die "tag $NEW already exists"
fi

# --- 4. dry run (preview, change nothing) ---------------------------------
if [ "$DRY" -eq 1 ]; then
    echo "Dry run: would bump RELEASE ${CURRENT} -> ${NEW} (${BUMP}), commit the bump,"
    echo "flash $PORT, then tag $NEW. Nothing was changed."
    exit 0
fi

[ -e "$PORT" ] || die "serial port $PORT not found (override with PORT=/dev/ttyXXX)"

# --- 5. confirm (guardrail) ----------------------------------------------
if [ "$YES" -eq 0 ]; then
    printf "Release %s -> %s (%s bump). Flash and tag? [Y/n] " "$CURRENT" "$NEW" "$BUMP"
    read -r REPLY || die "confirmation required; pass --yes for non-interactive runs"
    case "$REPLY" in
        n | N | no | No | NO) echo "Aborted."; exit 0 ;;
    esac
fi

# --- 6. bump RELEASE in platformio.ini -----------------------------------
sed -i "s/RELEASE=v[0-9]*\.[0-9]*\.[0-9]*/RELEASE=${NEW}/" platformio.ini
echo "Bumped RELEASE: ${CURRENT} -> ${NEW}"

# --- 7. commit the bump ---------------------------------------------------
git add platformio.ini
git commit -m "chore: bump RELEASE to ${NEW}"

# --- 8. flash the watch ---------------------------------------------------
echo "flashing device on $PORT..."
if ! pio run --target upload -e esp32dev; then
    echo "ERROR: flash failed. $NEW was NOT tagged; the bump commit ${NEW} is left" >&2
    echo "in history untagged — fix the connection and re-run, or reset it manually." >&2
    exit 1
fi

# --- 9. tag the flashed commit -------------------------------------------
git tag -a "$NEW" -m "${NEW}: flashed to watch"
echo "Tagged ${NEW} (flashed to watch)"

if [ "$PUSH" -eq 1 ]; then
    git push origin master --follow-tags
    echo "Pushed master + tags"
else
    echo "Reminder: git push origin master --follow-tags"
fi

# --- erase-flash helper (uncomment manually if needed) -------------------
#~/.platformio/packages/tool-esptool/esptool --port /dev/ttyACM0 erase-flash