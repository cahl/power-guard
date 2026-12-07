#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE")/../.." && pwd)"
OUT="$ROOT/macos/build"
[ "$(uname -s)" = "Darwin" ] || { echo "Build this client on macOS." >&2; exit 1; }
mkdir -p "$OUT"
clang -Wall -Wextra -Wpedantic -Werror -O2 "$ROOT/macos/src/agent/power_guard_control.c" -o "$OUT/power_guardctl"
echo "Built XPC control client: $OUT/power_guardctl"
