#!/bin/bash
set -euo pipefail

LABEL="cloud.eth0.powerguard.agent"
PLIST="/Library/LaunchDaemons/${LABEL}.plist"
BINARY="/Library/PrivilegedHelperTools/${LABEL}"
SUPPORT_DIR="/Library/Application Support/Power Guard"
PREFS_FILE="/Library/Preferences/cloud.eth0.powerguard.plist"
PACKAGE_ID="cloud.eth0.powerguard.pkg"
SERVICE="system/${LABEL}"

if [ "$(id -u)" -ne 0 ]; then
    echo "Run this uninstaller with sudo, for example:" >&2
    echo "  sudo \"$0\"" >&2
    exit 1
fi

PURGE_PREFERENCES=0
case "${1:-}" in
    "")
        ;;
    --purge-preferences)
        PURGE_PREFERENCES=1
        ;;
    -h|--help)
        echo "Usage: sudo $0 [--purge-preferences]"
        echo "By default, saved Power Guard settings are preserved."
        exit 0
        ;;
    *)
        echo "Usage: sudo $0 [--purge-preferences]" >&2
        exit 2
        ;;
esac

echo "Stopping the Power Guard macOS LaunchDaemon..."
if /bin/launchctl print "$SERVICE" >/dev/null 2>&1; then
    /bin/launchctl bootout system "$PLIST"
    if /bin/launchctl print "$SERVICE" >/dev/null 2>&1; then
        echo "Power Guard uninstaller: LaunchDaemon is still loaded; refusing to remove its executable." >&2
        exit 1
    fi
fi

echo "Removing Power Guard macOS components..."
/bin/rm -f "$PLIST" "$BINARY"
/bin/rm -f "$SUPPORT_DIR/uninstall.sh"
/bin/rmdir "$SUPPORT_DIR" >/dev/null 2>&1 || true

if [ "$PURGE_PREFERENCES" -eq 1 ]; then
    echo "Removing Power Guard preferences as requested..."
    /bin/rm -f "$PREFS_FILE"
else
    echo "Keeping Power Guard preferences. Reinstalling will preserve them."
fi

/usr/sbin/pkgutil --forget "$PACKAGE_ID" >/dev/null 2>&1 || true
echo "Power Guard macOS components have been uninstalled."
exit 0
