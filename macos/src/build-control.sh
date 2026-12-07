#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE[0]")/../.." && pwd)"
OUT="$ROOT/macos/build"
SDK="$(xcrun --show-sdk-path)"
RESOURCE="$(clang -print-resource-dir)/include"
[ "$(uname -s)" = "Darwin" ] || { echo "Build this client on macOS." >&2; exit 1; }
command -v lipo >/dev/null 2>&1 || { echo "Missing tool: lipo" >&2; exit 1; }
mkdir -p "$OUT"
TMP="$(/usr/bin/mktemp -d "$OUT/control-universal.XXXXXX")"
trap '/bin/rm -rf "$TMP"' EXIT
for ARCH in x86_64 arm64; do
  clang -arch "$ARCH" -nostdinc -isystem "$SDK/usr/include" -isystem "$RESOURCE" -iframework "$SDK/System/Library/Frameworks" \
    -Wall -Wextra -Wpedantic -Werror -fblocks -O2 \
    "$ROOT/macos/src/agent/power_guard_control.c" -o "$TMP/power_guardctl-$ARCH"
done
lipo -create "$TMP/power_guardctl-x86_64" "$TMP/power_guardctl-arm64" -output "$OUT/power_guardctl"
echo "Built universal XPC control client: $OUT/power_guardctl ($(lipo -archs "$OUT/power_guardctl"))"
