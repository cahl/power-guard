# Power Guard for macOS

Experimental alpha edition, now available for community testing. Linux remains the primary and established Power Guard platform. The macOS edition has its own application, protection engine, installer, versioning, and release lifecycle. Broad hardware compatibility is not yet established.

The macOS implementation is independent from Linux application code, services, privileged helpers, configuration, package metadata, and releases.

## Why Power Guard exists

Power Guard is designed for practical situations where a laptop could be left powered on after an unexpected loss of external power—for example, if someone pulls its charger and closes it in a public café—or when it needs to be shut down before being transported. Automatically shutting down after configured power-removal or lid-close events adds a useful safeguard alongside full-disk encryption, physical security, and organisational procedures.

Power Guard can support an organisation's wider security and operational controls, but it does not by itself guarantee compliance or replace appropriate policies, risk assessment, encryption, physical security, and validation.

## Tested foundation

Runtime testing has been performed on two Macs: a MacBook Pro 15-inch 2018 (MacBookPro15,1), Intel x86_64, macOS Sequoia 15.8.3 (24H241), Xcode 16.4 / Apple clang 17; and a 2026 MacBook Pro with Apple M6 silicon and the latest macOS available during testing.

The target Mac demonstrated AC/battery transitions, grace-period start/cancel/reconfiguration, physical lid detection, distinction between lid-close and Apple menu Sleep, orderly shutdown on physical lid close, and normal sleep/wake. Diagnostic mode exercised independent feature toggles while blocking shutdown. Package build, verification, install, upgrade, preference preservation, uninstall, and reinstall lifecycle have passed.

The Intel test Mac previously passed an integrated per-controller monitoring test using four dynamically discovered controller entries. A regression in 0.1.4's newer connector enumeration prevented those legacy entries from appearing; 0.1.5 restores generic per-controller choices for this older Intel topology. The restored path requires runtime verification with 0.1.5. The M6 MacBook Pro has successfully run the menu-bar app and its settings workflow. Its IORegistry identifies three USB-C connectors and one MagSafe 3 connector; this implementation uses those physical connector descriptions in the selector and retains MagSafe as a selectable power input. The connector-to-controller mapping on the M6 still needs runtime diagnostic validation before relying on per-connector protection there.

**Full protection-engine validation has so far been completed on one Intel Mac model only.** The M6 has passed app-level testing and its connector inventory has been inspected, but the new per-connector mapping still needs runtime diagnostic validation there. Other Mac models and macOS releases also need testing; a universal binary alone does not establish hardware compatibility.

Lid detection depends on undocumented AppleClamshellState and Last Sleep Reason properties. Per-connector detection depends on the undocumented AppleSmartBattery PortControllerInfo property and AppleHPM connector metadata. The mapping between the controller array and sorted IOAccessoryPrimaryDevicePort identifiers is empirical and may vary across hardware or macOS releases; if it cannot be validated, individual-connector selection is withheld and Any power source remains available. These details may change between hardware families or macOS releases.

## Native menu-bar app and privileged settings

The package includes a SwiftUI menu-bar-only app at /Applications/Power Guard.app (no Dock icon). It offers independent power-removal and lid-close protection toggles, a configurable power-removal grace period (0–3600 seconds; zero means immediate shutdown), current power-source/service status, and a power-input selector for Any power source or individually detected physical connectors, including USB-C and MagSafe 3 where macOS exposes a reliable mapping.

The **Start Power Guard at login** setting manages a conventional per-user LaunchAgent at `~/Library/LaunchAgents/cloud.eth0.powerguard.gui.plist`. It is loaded into the logged-in Aqua session with `launchctl` and launches the app through `/usr/bin/open -a`. This intentionally avoids `SMAppService`, whose code-signing validation rejects this project's unsigned alpha builds. Disabling the setting unloads and removes the per-user agent. The setting is applied when the app is first opened; subsequent logins launch the menu-bar app automatically.

The menu-bar P-shield reflects the two protection settings: **green** means both power-removal and lid-close protection are enabled; **yellow** means exactly one is enabled; **red** means neither is enabled; **grey** means the app cannot currently obtain protection-engine status. The colour represents the configured protection state, not whether the power-removal trigger is currently armed.

Physical lid closure always requests immediate shutdown; the configurable grace period applies only to loss of external power. A power-removal grace period of zero requests immediate shutdown. The optional floating shutdown-countdown window can be enabled in the app; it is off by default. Closing that window hides it without cancelling the protection countdown.

The app uses an unprivileged control client and a dedicated XPC Mach service hosted by the root LaunchDaemon. The daemon accepts only status and typed settings requests, validates values, authorizes the active console user's effective UID, writes only supported preferences, and asks the engine to reload. It exposes no arbitrary command, file-write, preference-key, or shutdown operation. Other processes running as the same active console user can make the same constrained requests; signed-app identity enforcement is not part of this unsigned alpha.

## Activity logs and settings feedback

The app's log viewer retrieves recent Power Guard activity through the privileged control service and can copy the displayed entries. The protection engine and privileged XPC control service write through Apple's Unified Logging API using the stable, domain-independent subsystem `com.powerguard.agent` and category `protection`. The viewer queries that subsystem for the previous seven days of available entries, including startup configuration, protection-setting changes, grace-period and monitored-input changes, and protection activity. This logging identity is independent of the app's bundle identifier, launchd labels, executable name, and hosting domain. Log availability depends on macOS unified logging; entries are not guaranteed to be present indefinitely. If a settings save fails, the error remains visible below **Apply settings** until a successful save clears it, so it can be read and reported.

## Install the unsigned alpha

The macOS package and app are intentionally **unsigned and not notarized**. This project will not require an Apple Developer ID or paid Apple Developer Program membership.

macOS Gatekeeper may block the installer until you explicitly approve it:

1. Download the macOS package from the official alpha release.
2. In Finder, Control-click (or right-click) the package and choose **Open**.
3. If macOS blocks it, open **System Settings → Privacy & Security**, scroll to Security, and use **Open Anyway** for the blocked installer if that option is offered. Confirm the warning.
4. Run the installer and follow its prompts.

The exact wording and availability of these controls varies by macOS version. **Do not disable Gatekeeper globally.** Only install a package obtained from the official Power Guard release page and that you have chosen to trust. Review the source and verify the published SHA-256 checksum.

The installer requires macOS 13 or later. It installs the app in /Applications and the protection engine as a system LaunchDaemon. Fresh installs leave both protections disabled; configure and verify the settings before relying on the protection.

## Universal builds

The engine, control client, and app are built with both x86_64 and arm64 slices. The package installer is architecture-independent. Universal binaries provide CPU architecture support, not proof that the hardware-specific protection behaviour works on every Mac.

## Build

On macOS with Xcode command-line tools:

    bash macos/src/build-agent.sh
    bash macos/src/build-control.sh
    bash macos/src/build-app.sh
    bash macos/packaging/build-installer.sh
    bash macos/packaging/verify-package.sh

## Uninstall

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

Preferences are preserved by default. To explicitly remove them, use --purge-preferences.

## Alpha limitations and reporting

- Full protection-engine runtime validation has been completed on one Intel MacBook Pro model. A 2026 Apple M6 MacBook Pro has passed app-level and settings-workflow testing, and its connector inventory has been inspected; per-connector controller mapping on that model still needs runtime diagnostic validation.
- Other Intel and Apple silicon Mac models, and other macOS releases, need testing; universal binaries do not establish hardware compatibility.
- Lid and per-connector detection use undocumented Apple properties and may not work consistently across Mac models or OS releases.
- The package is unsigned and not notarized; users must explicitly approve installation through macOS security controls.
- The XPC interface is restricted to the active console user but does not authenticate a signed app identity.
- This is an experimental operational safeguard, not a guarantee of compliance or a substitute for organisational policy, encryption, or physical security.

Please report the Mac model, chip, macOS version, what works, and what does not in GitHub Issues. Include relevant diagnostic logs with personal information removed.

Full-disk encryption is strongly recommended (FileVault or equivalent). Power Guard does not enable or manage encryption.

Linux remains the primary established product. macOS versioning, app bundle, LaunchDaemon, configuration, installer, CI, and alpha release lifecycle remain independent from Linux.
