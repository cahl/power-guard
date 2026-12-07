#!/bin/bash
set -euo pipefail
LABEL="cloud.eth0.powerguard.agent"
PLIST="/Library/LaunchDaemons/$LABEL.plist"
BINARY="/Library/PrivilegedHelperTools/$LABEL"
SUPPORT="/Library/Application Support/Power Guard"
PREFS="/Library/Preferences/cloud.eth0.powerguard.plist"
APP="/Applications/Power Guard.app"
SERVICE="system/$LABEL"
if [ "$(id -u)" -ne 0 ]; then echo "Run with sudo: sudo \"$0\"" >&2; exit 1; fi
PURGE=0
if [ "$#" -eq 1 ] && [ "$1" = "--purge-preferences" ]; then PURGE=1
elif [ "$#" -gt 0 ] && [ "$1" != "--help" ] && [ "$1" != "-h" ]; then echo "Usage: sudo $0 [--purge-preferences]" >&2; exit 2
elif [ "$#" -gt 0 ]; then echo "Usage: sudo $0 [--purge-preferences]"; exit 0; fi
echo "Stopping the Power Guard macOS LaunchDaemon..."
if /bin/launchctl print "$SERVICE" >/dev/null 2>&1; then
 /bin/launchctl bootout system "$PLIST"
 /bin/launchctl print "$SERVICE" >/dev/null 2>&1 && { echo "Service still loaded; refusing to remove its executable." >&2; exit 1; }
fi
echo "Removing Power Guard macOS components..."
/bin/rm -f "$PLIST" "$BINARY" "$SUPPORT/uninstall.sh" "$SUPPORT/power_guardctl"
/bin/rmdir "$SUPPORT" >/dev/null 2>&1 || true
/bin/rm -rf "$APP"
if [ "$PURGE" -eq 1 ]; then echo "Removing saved preferences..."; /bin/rm -f "$PREFS"; else echo "Keeping Power Guard preferences."; fi
/usr/sbin/pkgutil --forget cloud.eth0.powerguard.pkg >/dev/null 2>&1 || true
echo "Power Guard macOS components have been uninstalled."
