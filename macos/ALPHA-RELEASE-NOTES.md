# Power Guard for macOS 0.1.6 — Alpha

This maintenance release gives Power Guard a stable, domain-independent identity in Apple's Unified Logging system and fixes the activity-log viewer's filtering.

## What's changed

- Migrates protection-engine and privileged XPC control-service messages from the legacy syslog interface to Apple's Unified Logging API.
- Introduces the stable subsystem `com.powerguard.agent` and category `protection`, independent of the hosting domain, executable name, app bundle identifier, and launchd service labels.
- Updates the seven-day activity-log query to filter by the dedicated subsystem, so protection events are no longer lost because the executable's process name differs from the old predicate.
- Retains the existing protection behaviour, connector detection, settings interface, and package layout.

## Compatibility and validation

The app and installer remain universal for Intel and Apple silicon Macs (x86_64 and arm64). The new logging path should be verified at runtime on both Intel and Apple silicon systems. Confirm that startup messages, configuration changes, power-source events, and lid-close events appear in the app's log viewer.

Other Mac models and macOS versions need testing; universal binaries do not establish hardware compatibility. Per-connector controller mapping on the M6 MacBook Pro still requires runtime diagnostic validation before relying on per-connector protection there.

## Unsigned package

The installer and app are intentionally unsigned and not notarized. macOS may block the installer until you explicitly approve it in System Settings → Privacy & Security. Do not disable Gatekeeper globally. Follow the installation instructions in the macOS README and install only if you trust this source.

## Before relying on it

Fresh installs leave power and lid protection disabled. Configure the desired protection options, verify the selected power input, and test safely before relying on the software. A zero-second power-removal grace period means shutdown begins immediately when the monitored input is disconnected; only use it if you are prepared for that behaviour. Full-disk encryption (FileVault or equivalent) is strongly recommended.

Please report your Mac model, chip, macOS version, and both successful and unsuccessful behaviour in GitHub Issues.
