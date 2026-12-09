#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE")/../.." && pwd)"
ID="cloud.eth0.powerguard.pkg"
V="$(tr -d '[:space:]' < "$ROOT/macos/VERSION" | cut -d- -f1)"
PKG="$ROOT/macos/build/PowerGuard-macOS-$V.pkg"
if [ "$#" -ge 1 ]; then PKG="$1"; fi
[ "$(uname -s)" = "Darwin" ] || { echo "Run verification on macOS." >&2; exit 1; }
[ -f "$PKG" ] || { echo "Package not found: $PKG" >&2; exit 1; }
W="$(/usr/bin/mktemp -d /tmp/power-guard-verify.XXXXXX)"
trap '/bin/rm -rf "$W"' EXIT
/usr/sbin/pkgutil --payload-files "$PKG" > "$W/payload"
/usr/sbin/pkgutil --expand "$PKG" "$W/expanded"
for f in \
 "./Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent" \
 "./Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist" \
 "./Library/Application Support/Power Guard/uninstall.sh" \
 "./Library/Application Support/Power Guard/power_guardctl" \
 "./Applications/Power Guard.app/Contents/Info.plist" \
 "./Applications/Power Guard.app/Contents/MacOS/PowerGuard" \
 "./Applications/Power Guard.app/Contents/Resources/AppIcon.icns" \
 "./Applications/Power Guard.app/Contents/Library/LaunchAgents/cloud.eth0.powerguard.gui.plist"; do
 /usr/bin/grep -Fqx "$f" "$W/payload" || { echo "Missing payload: $f" >&2; exit 1; }
done
while IFS= read -r f; do
 case "$f" in
 "."|"./Library"|"./Library/PrivilegedHelperTools"|"./Library/LaunchDaemons"|"./Applications"|"./Applications/Power Guard.app"|"./Applications/Power Guard.app/Contents"|"./Applications/Power Guard.app/Contents/MacOS"|"./Applications/Power Guard.app/Contents/Resources"|"./Applications/Power Guard.app/Contents/Library"|"./Applications/Power Guard.app/Contents/Library/LaunchAgents"|"./Library/Application Support"|"./Library/Application Support/Power Guard") ;;
 "./Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent"|"./Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist"|"./Library/Application Support/Power Guard/uninstall.sh"|"./Library/Application Support/Power Guard/power_guardctl"|"./Applications/Power Guard.app/Contents/Info.plist"|"./Applications/Power Guard.app/Contents/MacOS/PowerGuard"|"./Applications/Power Guard.app/Contents/Resources/AppIcon.icns"|"./Applications/Power Guard.app/Contents/Library/LaunchAgents/cloud.eth0.powerguard.gui.plist") ;;
 *) echo "Unexpected payload entry: $f" >&2; exit 1 ;;
 esac
done < "$W/payload"
[ -x "$W/expanded/Scripts/preinstall" ] && [ -x "$W/expanded/Scripts/postinstall" ] || { echo "Lifecycle scripts missing/not executable." >&2; exit 1; }
/usr/bin/grep -Fq "identifier=\"$ID\"" "$W/expanded/PackageInfo" || { echo "Wrong package identifier." >&2; exit 1; }
/usr/bin/grep -Fq "version=\"$V\"" "$W/expanded/PackageInfo" || { echo "Wrong package version." >&2; exit 1; }
echo "Package verification passed: $PKG (identifier $ID, version $V)"
echo "Payload allowlist and lifecycle scripts verified."
