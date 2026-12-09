#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE")/../.." && pwd)"
PACKAGING="$ROOT/macos/packaging"
OUT="$ROOT/macos/build"
ID="cloud.eth0.powerguard.pkg"
[ "$(uname -s)" = "Darwin" ] || { echo "Build installer on macOS." >&2; exit 1; }
for t in xcrun clang swiftc pkgbuild plutil ditto; do command -v "$t" >/dev/null 2>&1 || { echo "Missing tool: $t" >&2; exit 1; }; done
VERSION="$(tr -d '[:space:]' < "$ROOT/macos/VERSION")"
PV="$(printf '%s' "$VERSION" | cut -d- -f1)"
case "$PV" in ""|*[!0-9.]*) echo "Invalid package version: $VERSION" >&2; exit 1 ;; esac
PKG="$OUT/PowerGuard-macOS-$PV.pkg"
if [ "$#" -ge 1 ]; then PKG="$1"; fi
case "$PKG" in /*) ;; *) PKG="$PWD/$PKG" ;; esac
mkdir -p "$OUT" "$(dirname "$PKG")"
bash "$ROOT/macos/src/build-agent.sh"
bash "$ROOT/macos/src/build-control.sh"
bash "$ROOT/macos/src/build-app.sh"
/usr/bin/plutil -lint "$PACKAGING/cloud.eth0.powerguard.agent.plist"
/usr/bin/plutil -lint "$PACKAGING/cloud.eth0.powerguard.gui.plist"
WORK="$(/usr/bin/mktemp -d "$OUT/package.XXXXXX")"
trap '/bin/rm -rf "$WORK"' EXIT
R="$WORK/root"; S="$WORK/scripts"
mkdir -p "$R/Library/PrivilegedHelperTools" "$R/Library/LaunchDaemons" "$R/Library/Application Support/Power Guard" "$R/Applications"
install -m 0755 "$OUT/power_guard_agent" "$R/Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent"
install -m 0755 "$OUT/power_guardctl" "$R/Library/Application Support/Power Guard/power_guardctl"
install -m 0644 "$PACKAGING/cloud.eth0.powerguard.agent.plist" "$R/Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist"
install -m 0755 "$PACKAGING/uninstall.sh" "$R/Library/Application Support/Power Guard/uninstall.sh"
ditto "$OUT/Power Guard.app" "$R/Applications/Power Guard.app"
mkdir -p "$S"; cp -R "$PACKAGING/scripts/." "$S/"; chmod 0755 "$S/preinstall" "$S/postinstall"

# Prevent Installer from relocating the app bundle to a previously registered
# copy (for example, the build tree). Power Guard must live at /Applications.
COMPONENTS="$WORK/components.plist"
/usr/bin/pkgbuild --analyze --root "$R" "$COMPONENTS"
/usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$COMPONENTS"
APP_BUNDLE_PATH="$(/usr/libexec/PlistBuddy -c "Print :0:RootRelativeBundlePath" "$COMPONENTS")"
[ "$APP_BUNDLE_PATH" = "Applications/Power Guard.app" ] || {
 echo "Unexpected app bundle path in component metadata: $APP_BUNDLE_PATH" >&2
 exit 1
}
echo "App bundle installation path locked to /Applications (non-relocatable)."

pkgbuild --root "$R" --component-plist "$COMPONENTS" --scripts "$S" --identifier "$ID" --version "$PV" --install-location / --ownership recommended "$PKG"
echo "Built unsigned macOS installer: $PKG (version $PV)"
