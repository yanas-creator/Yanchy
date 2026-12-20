#!/usr/bin/env bash
#
# Legacy entry point for resource generation.
# Delegates to tools/resources.sh (the modern generator). Kept so that
# "cd resources && ./generate.sh" keeps working; prefer ./tools/resources.sh.
#
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "$SCRIPT_DIR/../tools/resources.sh" "$@"