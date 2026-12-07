# Power Guard for macOS

Experimental development area. Linux remains the primary and supported Power Guard platform.

The macOS implementation is independent from Linux application code, services, privileged helpers, configuration, package metadata, and releases.

## Tested foundation

Feasibility/runtime tests were performed on a MacBook Pro 15-inch 2018 (MacBookPro15,1), Intel x86_64, macOS Sequoia 15.8.3 (24H241), Xcode 16.4 / Apple clang 17.

The target Mac demonstrated IOKit AC/battery transitions, grace-period start/cancel/reconfiguration, physical lid detection, distinction between lid-close and Apple menu Sleep, orderly shutdown on physical lid close, and normal sleep/wake. Diagnostic mode exercised independent feature toggles while blocking shutdown. Package build, verification, install, upgrade, preference preservation, uninstall, and reinstall lifecycle have passed.

Lid detection depends on undocumented AppleClamshellState and Last Sleep Reason properties. Other Intel models, Apple Silicon, and other macOS releases remain untested.

## Native menu-bar app and privileged settings

The package now includes a SwiftUI menu-bar-only app at /Applications/Power Guard.app (no Dock icon). It offers independent AC-removal and lid-close protection toggles, a configurable grace period (1–3600 seconds), current power-source/service status, and a power-input selector for Any USB-C port or individually detected USB-C controllers. The number of individual choices is discovered dynamically from the AppleSmartBattery PortControllerInfo array; the UI uses neutral labels (USB-C port 1, USB-C port 2, etc.) rather than assuming a physical layout. If the property is unavailable or malformed, individual selection is disabled and Any USB-C port remains available. Per-port detection relies on an undocumented Apple property and must be validated on each supported Mac family and macOS version.

The app never writes root-owned preferences or invokes sudo. It uses the unprivileged power_guardctl client and a dedicated XPC Mach service hosted by the root LaunchDaemon. The daemon accepts only status and typed settings requests, validates values, authorizes the active console user's effective UID, writes only the four known preferences, and asks the engine to reload. It exposes no arbitrary command, file-write, preference-key, or shutdown operation. Other processes running as the same active console user can make the same constrained requests; signed-app identity enforcement remains future work.

## Build and install

On macOS with Xcode command-line tools:

    bash macos/src/build-agent.sh
    bash macos/src/build-control.sh
    bash macos/src/build-app.sh
    bash macos/packaging/build-installer.sh
    bash macos/packaging/verify-package.sh
    sudo installer -pkg macos/build/PowerGuard-macOS-0.1.2.pkg -target /

Open Applications → Power Guard. The engine runs independently as a root LaunchDaemon and remains active when the UI is quit.

Inspect and follow logs:

    sudo launchctl print system/cloud.eth0.powerguard.agent
    log stream --style compact --predicate 'process == "power_guard_agent"'

## Uninstall

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

Preferences are preserved by default. To explicitly remove them, use --purge-preferences.

## Limitations

The package/app are unsigned and not notarized, architecture-native, and for controlled development only. The app requires macOS 13+. Broader Mac compatibility, universal Intel/Apple Silicon builds, signing/notarization, stronger signed-app identity validation, and independent macOS CI/release automation remain outstanding. USB-C per-port selection is hardware-dynamic but not yet runtime-validated in the integrated daemon; validate detection in diagnostic mode before enabling it for real protection.
