#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PACKAGING="$ROOT/macos/packaging"
OUT="$ROOT/macos/build"
VERSION_FILE="$ROOT/macos/VERSION"
PACKAGE_ID="cloud.eth0.powerguard.pkg"

if [ "$(uname -s)" != "Darwin" ]; then
    echo "The macOS installer must be built on macOS." >&2
    exit 1
fi

for tool in xcrun clang pkgbuild plutil; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "Required tool not found: $tool" >&2
        exit 1
    }
done

[ -f "$VERSION_FILE" ] || {
    echo "Missing macOS version file: $VERSION_FILE" >&2
    exit 1
}

VERSION="$(tr -d '[:space:]' < "$VERSION_FILE")"
# Installer package metadata uses a numeric version; the source VERSION may
# retain a development suffix such as -dev.
PKG_VERSION="${VERSION%%-*}"
case "$PKG_VERSION" in
    ""|*[!0-9.]*)
        echo "Invalid macOS package version: $VERSION" >&2
        exit 1
        ;;
esac

PKG_OUT="${1:-$OUT/PowerGuard-macOS-$PKG_VERSION.pkg}"
case "$PKG_OUT" in
    /*) ;;
    *) PKG_OUT="$PWD/$PKG_OUT" ;;
esac

mkdir -p "$OUT" "$(dirname "$PKG_OUT")"
bash "$ROOT/macos/src/build-agent.sh"
/usr/bin/plutil -lint "$PACKAGING/cloud.eth0.powerguard.agent.plist"

WORK="$(/usr/bin/mktemp -d "$OUT/package.XXXXXX")"
trap '/bin/rm -rf "$WORK"' EXIT

ROOT_STAGE="$WORK/root"
SCRIPTS_STAGE="$WORK/scripts"

# The payload contains only macOS-owned files. No Linux binaries, units,
# package metadata, configuration, or helper scripts are included.
/bin/mkdir -p \
    "$ROOT_STAGE/Library/PrivilegedHelperTools" \
    "$ROOT_STAGE/Library/LaunchDaemons" \
    "$ROOT_STAGE/Library/Application Support/Power Guard"

/usr/bin/install -m 0755 "$OUT/power_guard_agent" \
    "$ROOT_STAGE/Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent"
/usr/bin/install -m 0644 "$PACKAGING/cloud.eth0.powerguard.agent.plist" \
    "$ROOT_STAGE/Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist"
/usr/bin/install -m 0755 "$PACKAGING/uninstall.sh" \
    "$ROOT_STAGE/Library/Application Support/Power Guard/uninstall.sh"

# Installer lifecycle scripts must be executable in the package archive.
/bin/mkdir -p "$SCRIPTS_STAGE"
/bin/cp -R "$PACKAGING/scripts/." "$SCRIPTS_STAGE/"
/bin/chmod 0755 "$SCRIPTS_STAGE/preinstall" "$SCRIPTS_STAGE/postinstall"

/usr/bin/pkgbuild \
    --root "$ROOT_STAGE" \
    --scripts "$SCRIPTS_STAGE" \
    --identifier "$PACKAGE_ID" \
    --version "$PKG_VERSION" \
    --install-location / \
    --ownership recommended \
    "$PKG_OUT"

echo "Built unsigned macOS installer package:"
echo "  $PKG_OUT"
echo "Package identifier: $PACKAGE_ID"
echo "Package version: $PKG_VERSION"
echo "Signing and notarization are intentionally not part of this development build."
