# macOS packaging

Build and verify on macOS with Xcode command-line tools:

    bash macos/packaging/build-installer.sh
    bash macos/packaging/verify-package.sh

The package is written to macos/build/PowerGuard-macOS-0.1.2.pkg.

## Payload

| Component | Destination |
|---|---|
| Root engine | /Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent |
| LaunchDaemon | /Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist |
| XPC control client | /Library/Application Support/Power Guard/power_guardctl |
| Uninstaller | /Library/Application Support/Power Guard/uninstall.sh |
| Menu-bar app | /Applications/Power Guard.app |
| System preferences | /Library/Preferences/cloud.eth0.powerguard.plist |

Fresh installs default both protections off and grace to 15 seconds. Upgrades preserve existing preferences. The preferences plist is root-owned and mode 0600.

## XPC security boundary

The unprivileged app invokes a fixed-purpose control client. The daemon exposes only status and typed settings operations, validates both booleans, grace range 1–3600, and a USB-C controller selection against the controller count detected on the current Mac. The controller count is exposed to the UI dynamically; if per-port data is unavailable, Any USB-C port remains selectable. The endpoint verifies the peer EUID against the active console user's UID and writes only the supported keys. It has no shell, arbitrary file-write, arbitrary preferences, or shutdown operation. Any process running as the active console user can issue the same constrained requests; signed-app identity checks are deferred until Developer ID signing is available.

## Service and logs

    sudo launchctl print system/cloud.eth0.powerguard.agent
    log stream --style compact --predicate 'process == "power_guard_agent"'

The app has no Dock icon. Quitting it does not stop the protection engine.

## Uninstall

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

This preserves preferences. To explicitly purge them:

    sudo "/Library/Application Support/Power Guard/uninstall.sh" --purge-preferences

The uninstaller unloads the daemon before removing the engine, XPC client, app bundle, LaunchDaemon plist, and itself.

## Validation and limitations

Keep both protections disabled during install/upgrade/uninstall tests. Test GUI status, independent toggles, grace updates, persistence after reopening, and that quitting the UI leaves the daemon running.

The package/app are unsigned, not notarized, architecture-native, and for controlled development only. The app requires macOS 13+. The XPC interface is user-scoped to the active console UID, not signed-app identity. Lid detection relies on undocumented clamshell properties, and per-port USB-C monitoring relies on the undocumented AppleSmartBattery PortControllerInfo property. Broader compatibility is not established; validate per-port behaviour in diagnostic mode on each Mac family before enabling real protection.
