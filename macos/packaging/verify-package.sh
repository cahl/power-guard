#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION_FILE="$ROOT/macos/VERSION"
PACKAGE_ID="cloud.eth0.powerguard.pkg"

if [ "$(uname -s)" != "Darwin" ]; then
    echo "Package verification must run on macOS (pkgutil is required)." >&2
    exit 1
fi

VERSION="$(tr -d '[:space:]' < "$VERSION_FILE")"
PKG_VERSION="${VERSION%%-*}"
PKG="${1:-$ROOT/macos/build/PowerGuard-macOS-$PKG_VERSION.pkg}"
[ -f "$PKG" ] || { echo "Package not found: $PKG" >&2; exit 1; }

WORK="$(/usr/bin/mktemp -d "${TMPDIR:-/tmp}/power-guard-verify.XXXXXX")"
trap '/bin/rm -rf "$WORK"' EXIT

/usr/sbin/pkgutil --payload-files "$PKG" > "$WORK/payload.txt"
/usr/sbin/pkgutil --expand "$PKG" "$WORK/expanded"

require_line() {
    /usr/bin/grep -Fqx "$1" "$2" || {
        echo "Missing expected package entry: $1" >&2
        exit 1
    }
}

require_line "./Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent" "$WORK/payload.txt"
require_line "./Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist" "$WORK/payload.txt"
require_line "./Library/Application Support/Power Guard/uninstall.sh" "$WORK/payload.txt"

# Reject any payload file outside the explicitly owned macOS paths.
while IFS= read -r entry; do
    case "$entry" in
        .|./Library|./Library/PrivilegedHelperTools|./Library/LaunchDaemons|./Library/Application\ Support|./Library/Application\ Support/Power\ Guard)
            ;;
        ./Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent|./Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist|./Library/Application\ Support/Power\ Guard/uninstall.sh)
            ;;
        *)
            echo "Unexpected package payload entry: $entry" >&2
            exit 1
            ;;
    esac
done < "$WORK/payload.txt"

[ -x "$WORK/expanded/Scripts/preinstall" ] || { echo "Missing executable preinstall script." >&2; exit 1; }
[ -x "$WORK/expanded/Scripts/postinstall" ] || { echo "Missing executable postinstall script." >&2; exit 1; }
/usr/bin/grep -Fq "identifier=\"$PACKAGE_ID\"" "$WORK/expanded/PackageInfo" ||
    { echo "Unexpected package identifier." >&2; exit 1; }
/usr/bin/grep -Fq "version=\"$PKG_VERSION\"" "$WORK/expanded/PackageInfo" ||
    { echo "Unexpected package version." >&2; exit 1; }

echo "Package verification passed: $PKG"
echo "  Identifier: $PACKAGE_ID"
echo "  Version: $PKG_VERSION"
echo "  Payload: exactly the three expected macOS-owned files"
echo "  Lifecycle scripts: preinstall and postinstall present and executable"
