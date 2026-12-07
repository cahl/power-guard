# Power Guard macOS architecture

## Platform boundary

Power Guard is Linux-first. Linux is the core product; macOS is optional and currently experimental, with no official macOS release. All macOS source, tests, resources, packaging, and documentation stay under macos/. Do not move or refactor Linux files. macOS versioning, app bundle, LaunchDaemon, configuration, installer, signing/notarization, CI, and release lifecycle remain independent.

## Runtime architecture

The protection engine runs as a root LaunchDaemon, independently of the UI. The native SwiftUI MenuBarExtra app is installed at /Applications/Power Guard.app; LSUIElement suppresses a Dock icon.

The app invokes an unprivileged fixed-purpose control client. The client communicates with the daemon over cloud.eth0.powerguard.control, an XPC Mach service advertised in the LaunchDaemon plist. The daemon accepts only status and typed settings requests, validates booleans and grace range (1–3600), compares the peer EUID with the active console user's UID using SCDynamicStoreCopyConsoleUser and xpc_connection_get_euid, writes only the four supported system preferences, and requests a run-loop reload.

No arbitrary command, path, preference key, or shutdown operation is exposed. This authenticates the active console user, not a particular app binary. Any process running as that user can invoke the same constrained interface. Stronger signed-app identity validation is deferred until a Developer ID signing identity is established.

## Configuration and lifecycle

System preference domain: cloud.eth0.powerguard. Fresh installs default both protections off and grace to 15 seconds. The plist is root-owned, mode 0600. Upgrades preserve values; ordinary uninstall preserves settings; explicit --purge-preferences removes them.

The menu-bar app and control client are independent of the protection engine. Quitting the UI does not stop protection.

## Power and lid behaviour

IOPowerSources notifications detect AC/battery transitions in the default Any USB-C port mode; AC reconnection cancels a grace timer. An optional per-port mode reads AppleSmartBattery PortControllerInfo and polls the selected controller for power presence. The controller count is discovered from the returned array at runtime (bounded to 64 entries); the UI uses generic one-based controller labels and does not assume a physical port layout. If the property is unavailable, malformed, or the stored selection is not present on the current Mac, individual-port protection remains disarmed and the UI directs the user to select Any USB-C port or an available controller. This property is undocumented and model-specific; unknown samples cancel any active countdown and disarm rather than being treated as a confirmed disconnection. Power protection remains disarmed at startup until the configured source has first been observed powered.

On the test MacBookPro15,1, four controllers were dynamically discovered. An integrated diagnostic-mode test confirmed that selecting USB-C port 1 reports its initial powered state, detects disconnection and starts the configured grace period, then detects reconnection and cancels the countdown. This validates the full per-port monitoring cycle on that specific machine only.

On the same Mac, IOKit sleep callbacks observed AppleClamshellState=YES and Last Sleep Reason=Clamshell Sleep for physical lid close, versus NO and Software Sleep for Apple menu Sleep. The engine requires both observations to agree. A separately gated experiment confirmed orderly shutdown on that Mac on lid close.

The clamshell and USB-C controller properties are undocumented. One Intel Mac test does not establish compatibility with other Macs, Apple Silicon, or other macOS versions.

## Current development status

The target Intel Mac has passed engine diagnostics, independent power/lid setting tests, grace-period tests, integrated per-port USB-C monitoring, and package build, verification, install, upgrade, preference preservation, uninstall, and reinstall tests. The native menu-bar app and XPC interface have also been interactively validated.

The package is unsigned/not notarized and architecture-native. The app requires macOS 13+. Universal builds, signed-app identity enforcement, signing/notarization, independent macOS CI/release automation, and broader compatibility testing remain outstanding. macOS is experimental and is not an official release.
