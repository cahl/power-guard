#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE")/../.." && pwd)"
OUT="$ROOT/macos/build"
SDK="$(xcrun --show-sdk-path)"
RESOURCE="$(clang -print-resource-dir)/include"

[ "$(uname -s)" = "Darwin" ] || { echo "Build this client on macOS." >&2; exit 1; }
mkdir -p "$OUT"

# Keep the compiler invocation on one physical line: this avoids shell
# continuation/whitespace issues when the script is edited across platforms.
clang -nostdinc -isystem "$SDK/usr/include" -isystem "$RESOURCE" -iframework "$SDK/System/Library/Frameworks" -Wall -Wextra -Wpedantic -Werror -fblocks -O2 "$ROOT/macos/src/agent/power_guard_control.c" -o "$OUT/power_guardctl"

echo "Built XPC control client: $OUT/power_guardctl"
