#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$BASH_SOURCE[0]")/../.." && pwd)"
OUT="$ROOT/macos/build"
VERSION="$(tr -d '[:space:]' < "$ROOT/macos/VERSION" | cut -d- -f1)"
ARCH="$(uname -m)"
SDK="$(xcrun --show-sdk-path)"
APP="$OUT/Power Guard.app"

[ "$(uname -s)" = "Darwin" ] || { echo "Build the menu-bar app on macOS." >&2; exit 1; }
mkdir -p "$APP/Contents/MacOS"

# Keep Swift's normal Clang/system-header setup intact. Put the selected
# Apple SDK headers ahead of third-party default include paths such as
# /usr/local/include, and clear environment-provided include overrides.
env -u CPATH -u C_INCLUDE_PATH -u CPLUS_INCLUDE_PATH -u OBJC_INCLUDE_PATH \
 xcrun --sdk macosx swiftc -sdk "$SDK" -parse-as-library -O -swift-version 5 -target "$ARCH-apple-macos13.0" \
 -Xcc -I -Xcc "$SDK/usr/include" \
 "$ROOT/macos/src/app/PowerGuardApp.swift" \
 -framework SwiftUI -framework AppKit -framework Foundation \
 -o "$APP/Contents/MacOS/PowerGuard"

chmod 0755 "$APP/Contents/MacOS/PowerGuard"
cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>PowerGuard</string>
<key>CFBundleIdentifier</key><string>cloud.eth0.powerguard.app</string>
<key>CFBundleName</key><string>Power Guard</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$VERSION</string>
<key>CFBundleVersion</key><string>$VERSION</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>LSUIElement</key><true/>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
/usr/bin/plutil -lint "$APP/Contents/Info.plist"
echo "Built menu-bar app: $APP ($ARCH, macOS 13+)"
