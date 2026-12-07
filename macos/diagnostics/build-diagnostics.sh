#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/build/diagnostics"
SDK="$(xcrun --show-sdk-path)"
CLANG_RESOURCE="$(clang -print-resource-dir)/include"

mkdir -p "$OUT"

# Avoid implicit /usr/local/include lookup on hosts with conflicting headers.
# No system headers are changed; the SDK and clang resource headers are explicit.
COMMON_FLAGS=(
  -nostdinc
  -isystem "$SDK/usr/include"
  -isystem "$CLANG_RESOURCE"
  -F "$SDK/System/Library/Frameworks"
  -Wall -Wextra -Wpedantic -O2
)

clang "${COMMON_FLAGS[@]}" "$ROOT/diagnostics/power_source_diagnostic.c" \
  -framework IOKit -framework CoreFoundation \
  -o "$OUT/power_guard_power_source_diagnostic"

clang "${COMMON_FLAGS[@]}" "$ROOT/diagnostics/sleep_lid_diagnostic.c" \
  -framework IOKit -framework CoreFoundation \
  -o "$OUT/power_guard_sleep_lid_diagnostic"

clang "${COMMON_FLAGS[@]}" "$ROOT/diagnostics/shutdown_lid_diagnostic.c" \
  -framework IOKit -framework CoreFoundation \
  -o "$OUT/power_guard_shutdown_lid_diagnostic"

printf 'Built diagnostic tools in %s\n' "$OUT"
