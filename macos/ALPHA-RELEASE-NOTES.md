# Power Guard for macOS 0.1.4 — Alpha

This experimental alpha release adds physical power-connector identification to the macOS power-source selector, including MagSafe 3, alongside the existing protection, menu-bar, login, and logging features.

## What's included

- Native menu-bar P-shield with live status colours: green when both protection settings are enabled, yellow when exactly one is enabled, red when neither is enabled, and grey when the protection engine is unavailable.
- Independent power-removal and physical lid-close protection settings.
- Configurable power-removal grace period from 0 to 3600 seconds. A value of zero requests immediate orderly shutdown. Physical lid closure always requests immediate orderly shutdown.
- Power-source selection for Any power source or individually identified physical connectors. Supported connector labels include numbered USB-C ports and MagSafe 3 where macOS exposes the required metadata and a reliable controller mapping can be established.
- Optional floating shutdown-countdown window, disabled by default.
- Automatic menu-bar app launch at login through a per-user LaunchAgent compatible with this unsigned alpha build.
- In-app activity log viewer with recent Power Guard events, startup configuration and settings changes, plus a copy action.
- Persistent, readable settings-save errors.

## Compatibility and validation

Runtime testing has been performed on an Intel MacBook Pro 15-inch 2018 (MacBookPro15,1), running macOS Sequoia 15.8.3, and a 2026 MacBook Pro with Apple M6 silicon.

The Intel Mac passed integrated per-connector monitoring tests. The M6 Mac has successfully run the menu-bar app and settings workflow, and its IORegistry exposes three USB-C connectors and one MagSafe 3 connector. The connector-to-battery-controller mapping on the M6 is based on undocumented Apple metadata and still requires runtime diagnostic validation before relying on individual-connector protection on that model.

The package contains universal x86_64 and arm64 binaries. This means it can run on both CPU architectures; it does not mean the protection behaviour has been validated on every Mac. Other Mac models and macOS versions still need testing.

## Unsigned package

The installer and app are intentionally unsigned and not notarized. macOS may block the installer until you explicitly approve it in System Settings → Privacy & Security. Do not disable Gatekeeper globally. Follow the installation instructions in the macOS README and install only if you trust this source.

## Before relying on it

Fresh installs leave power and lid protection disabled. Configure the desired protection options, verify the selected power input, and test safely before relying on the software. A zero-second power-removal grace period means shutdown begins immediately when the monitored input is disconnected; only use it if you are prepared for that behaviour. Full-disk encryption (FileVault or equivalent) is strongly recommended.

Please report your Mac model, chip, macOS version, and both successful and unsuccessful behaviour in GitHub Issues.
