#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE[0]")/../.." && pwd)"
OUT="$ROOT/macos/build"
SDK="$(xcrun --show-sdk-path)"
RESOURCE="$(clang -print-resource-dir)/include"
[ "$(uname -s)" = "Darwin" ] || { echo "Build the protection engine on macOS." >&2; exit 1; }
command -v lipo >/dev/null 2>&1 || { echo "Missing tool: lipo" >&2; exit 1; }
mkdir -p "$OUT"
TMP="$(/usr/bin/mktemp -d "$OUT/agent-universal.XXXXXX")"
trap '/bin/rm -rf "$TMP"' EXIT
for ARCH in x86_64 arm64; do
  clang -arch "$ARCH" -nostdinc -isystem "$SDK/usr/include" -isystem "$RESOURCE" -iframework "$SDK/System/Library/Frameworks" \
    -Wall -Wextra -Wpedantic -Werror -Wno-nullability-extension -fblocks -O2 \
    "$ROOT/macos/src/agent/power_guard_agent.c" "$ROOT/macos/src/agent/power_guard_usb_ports.c" "$ROOT/macos/src/agent/power_guard_xpc_server.c" \
    -framework IOKit -framework CoreFoundation -framework SystemConfiguration -o "$TMP/power_guard_agent-$ARCH"
done
lipo -create "$TMP/power_guard_agent-x86_64" "$TMP/power_guard_agent-arm64" -output "$OUT/power_guard_agent"
echo "Built universal macOS protection engine: $OUT/power_guard_agent ($(lipo -archs "$OUT/power_guard_agent"))"
