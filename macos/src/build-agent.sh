#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$ROOT/macos/build"
SDK="$(xcrun --show-sdk-path)"
CLANG_RESOURCE="$(clang -print-resource-dir)/include"

mkdir -p "$OUT"

clang \
  -nostdinc \
  -isystem "$SDK/usr/include" \
  -isystem "$CLANG_RESOURCE" \
  -iframework "$SDK/System/Library/Frameworks" \
  -Wall -Wextra -Wpedantic -Werror -Wno-nullability-extension -O2 \
  "$ROOT/macos/src/agent/power_guard_agent.c" \
  -framework IOKit -framework CoreFoundation \
  -o "$OUT/power_guard_agent"

printf 'Built macOS protection engine: %s\n' "$OUT/power_guard_agent"
