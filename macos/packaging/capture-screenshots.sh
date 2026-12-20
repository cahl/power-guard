#!/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${ROOT}/artifacts/macos"
APP="/Applications/Power Guard.app"
PKG="${ROOT}/macos/build/PowerGuard-macOS-$(tr -d '[:space:]' < "${ROOT}/macos/VERSION" | cut -d- -f1).pkg"

mkdir -p "$OUT"
[ -f "$PKG" ] || { echo "Installer package not found: $PKG" >&2; exit 1; }

echo "Installing Power Guard into the disposable GitHub Actions runner."
sudo /usr/sbin/installer -pkg "$PKG" -target /

echo "Launching the actual installed menu-bar application."
open "$APP"
sleep 8

cat > "$OUT/capture.applescript" <<'APPLESCRIPT'
tell application "System Events"
  tell process "Power Guard"
    set isRunning to exists
    if not isRunning then error "Power Guard process did not start"
    set itemNames to name of every menu bar item of menu bar 1
    set targetIndex to 0
    repeat with i from 1 to count of itemNames
      if (item i of itemNames as text) contains "Power Guard" then
        set targetIndex to i
        exit repeat
      end if
    end repeat
    if targetIndex is 0 then error "Could not locate Power Guard menu-bar item. Items: " & (itemNames as text)
    click menu bar item targetIndex of menu bar 1
    delay 2
    return "Power Guard menu opened"
  end tell
end tell
APPLESCRIPT

osascript "$OUT/capture.applescript"
sleep 2
/usr/sbin/screencapture -x "$OUT/settings-menu.png"

cat > "$OUT/open-logs.applescript" <<'APPLESCRIPT'
tell application "System Events"
  tell process "Power Guard"
    set foundButton to false
    repeat with w in windows
      try
        click (first button of w whose name is "View Logs")
        set foundButton to true
        exit repeat
      end try
    end repeat
    if not foundButton then error "Could not locate the View Logs button"
  end tell
end tell
APPLESCRIPT

osascript "$OUT/open-logs.applescript"
sleep 5
/usr/sbin/screencapture -x "$OUT/activity-logs.png"

# Keep a small manifest alongside the screenshots so their origin is explicit.
{
  echo "Power Guard macOS automated screenshots"
  echo "Generated: $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  echo "Version: $(tr -d '[:space:]' < "${ROOT}/macos/VERSION")"
  echo "Source: installed application package built in this GitHub Actions run"
  echo "Environment: disposable GitHub-hosted macOS runner"
  echo "Note: screenshots show the runner's available virtualized hardware state."
} > "$OUT/README.txt"

echo "Screenshots saved to $OUT"
