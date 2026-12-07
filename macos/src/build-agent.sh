#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE")/../.." && pwd)"
OUT="$ROOT/macos/build"
SDK="$(xcrun --show-sdk-path)"
RESOURCE="$(clang -print-resource-dir)/include"
mkdir -p "$OUT"
clang -nostdinc -isystem "$SDK/usr/include" -isystem "$RESOURCE" -iframework "$SDK/System/Library/Frameworks" \
 -Wall -Wextra -Wpedantic -Werror -Wno-nullability-extension -fblocks -O2 \
 "$ROOT/macos/src/agent/power_guard_agent.c" "$ROOT/macos/src/agent/power_guard_usb_ports.c" "$ROOT/macos/src/agent/power_guard_xpc_server.c" \
 -framework IOKit -framework CoreFoundation -framework SystemConfiguration -o "$OUT/power_guard_agent"
echo "Built macOS protection engine: $OUT/power_guard_agent"
