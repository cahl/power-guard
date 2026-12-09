#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE[0]")/../.." && pwd)"
OUT="$ROOT/macos/build"
VERSION="$(tr -d '[:space:]' < "$ROOT/macos/VERSION" | cut -d- -f1)"
SDK="$(xcrun --show-sdk-path)"
APP="$OUT/Power Guard.app"
[ "$(uname -s)" = "Darwin" ] || { echo "Build the menu-bar app on macOS." >&2; exit 1; }
command -v lipo >/dev/null 2>&1 || { echo "Missing tool: lipo" >&2; exit 1; }
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$APP/Contents/Library/LaunchAgents"
TMP="$(/usr/bin/mktemp -d "$OUT/app-universal.XXXXXX")"
trap '/bin/rm -rf "$TMP"' EXIT
for ARCH in x86_64 arm64; do
  env -u CPATH -u C_INCLUDE_PATH -u CPLUS_INCLUDE_PATH -u OBJC_INCLUDE_PATH \
    xcrun --sdk macosx swiftc -sdk "$SDK" -parse-as-library -O -swift-version 5 -target "$ARCH-apple-macos13.0" \
    -Xcc -I -Xcc "$SDK/usr/include" "$ROOT/macos/src/app/PowerGuardApp.swift" \
    -framework SwiftUI -framework AppKit -framework Foundation -o "$TMP/PowerGuard-$ARCH"
done
lipo -create "$TMP/PowerGuard-x86_64" "$TMP/PowerGuard-arm64" -output "$APP/Contents/MacOS/PowerGuard"
chmod 0755 "$APP/Contents/MacOS/PowerGuard"

# Generate the native Finder, Dock, and Launchpad icon from the Power Guard P-shield artwork.
# Match the SDK header configuration used for the app compilation above.
xcrun --sdk macosx swift -sdk "$SDK" \
  -Xcc -I -Xcc "$SDK/usr/include" \
  "$ROOT/macos/src/app/generate-app-icon.swift" "$APP/Contents/Resources"
cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>PowerGuard</string>
<key>CFBundleIdentifier</key><string>cloud.eth0.powerguard.app</string>
<key>CFBundleIconFile</key><string>AppIcon.icns</string>
<key>CFBundleName</key><string>Power Guard</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$VERSION</string>
<key>CFBundleVersion</key><string>$VERSION</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>LSUIElement</key><true/>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
install -m 0644 "$ROOT/macos/packaging/cloud.eth0.powerguard.gui.plist" \
  "$APP/Contents/Library/LaunchAgents/cloud.eth0.powerguard.gui.plist"
/usr/bin/plutil -lint "$APP/Contents/Info.plist"
/usr/bin/plutil -lint "$APP/Contents/Library/LaunchAgents/cloud.eth0.powerguard.gui.plist"
echo "Built universal menu-bar app: $APP ($(lipo -archs "$APP/Contents/MacOS/PowerGuard"), macOS 13+)"
