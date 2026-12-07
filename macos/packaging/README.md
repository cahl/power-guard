# macOS packaging

Build and verify on macOS with Xcode command-line tools:

    bash macos/packaging/build-installer.sh
    bash macos/packaging/verify-package.sh

The package is written to macos/build/PowerGuard-macOS-0.1.2.pkg. The engine, control client, and app are universal binaries (x86_64 + arm64).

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

The unprivileged app invokes a fixed-purpose control client. The daemon exposes only status and typed settings operations, validates both booleans, grace range 1–3600, and a USB-C controller selection against the controller count detected on the current Mac. The controller count is exposed to the UI dynamically; if per-port data is unavailable, Any USB-C port remains selectable. The endpoint verifies the peer EUID against the active console user's UID and writes only the supported keys. It has no shell, arbitrary file-write, arbitrary preferences, or shutdown operation. Any process running as the active console user can issue the same constrained requests; signed-app identity checks are not part of the unsigned alpha.

## Unsigned distribution

The package is intentionally unsigned and not notarized. Do not disable Gatekeeper globally. Users may need to Control-click the downloaded package and choose Open, then approve it under System Settings → Privacy & Security → Open Anyway if macOS presents that option. The precise flow varies by macOS version. Only install packages from the official release page after reviewing the source and verifying the published SHA-256 checksum.

## Service and logs

    sudo launchctl print system/cloud.eth0.powerguard.agent
    log stream --style compact --predicate 'process == "power_guard_agent"'

The app has no Dock icon. Quitting it does not stop the protection engine.

## Uninstall

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

This preserves preferences. To explicitly purge them:

    sudo "/Library/Application Support/Power Guard/uninstall.sh" --purge-preferences

The uninstaller unloads the daemon before removing the engine, XPC client, app bundle, LaunchDaemon plist, and itself.

## Alpha validation and limitations

Runtime behaviour has only been tested on one Intel MacBook Pro 15-inch 2018. Apple silicon and other Intel Macs remain untested. Universal binaries provide both CPU architectures but do not establish hardware compatibility. Lid detection relies on undocumented clamshell properties, and per-port USB-C monitoring relies on the undocumented AppleSmartBattery PortControllerInfo property. Treat this as an experimental alpha and report results from other hardware.
