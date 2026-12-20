# Power Guard for macOS 0.1.7 — Alpha

This release makes the menu bar shield reflect the protection engine's actual armed state, rather than only the user's saved settings.

## What's changed

- Updates the menu bar shield colours to reflect active protection:
  - **Green:** both power-source and lid-close protection are armed.
  - **Yellow:** exactly one protection is armed.
  - **Red:** neither protection is armed.
  - **Grey:** the protection service is unavailable.
- Corrects the status shown when the Mac starts on battery: power-source protection can be enabled in settings but remains unarmed until external power is detected. The icon now correctly shows yellow if lid-close protection is armed, rather than incorrectly showing green.
- This is a status-indicator change only; the underlying power-source, lid-close, and shutdown behaviour is unchanged.

## Compatibility and validation

The app and installer remain universal for Intel and Apple silicon Macs (x86_64 and arm64). The new menu bar status should be verified on both architectures, including booting on battery with power-source protection enabled and lid-close protection armed.

Other Mac models and macOS versions need testing; universal binaries do not establish hardware compatibility. Per-connector controller mapping on the M6 MacBook Pro still requires runtime diagnostic validation before relying on per-connector protection there.

## Unsigned package

The installer and app are intentionally unsigned and not notarized. macOS may block the installer until you explicitly approve it in System Settings → Privacy & Security. Do not disable Gatekeeper globally. Follow the installation instructions in the macOS README and install only if you trust this source.

## Before relying on it

Fresh installs leave power and lid protection disabled. Configure the desired protection options, verify the selected power input, and test safely before relying on the software. A zero-second power-removal grace period means shutdown begins immediately when the monitored input is disconnected; only use it if you are prepared for that behaviour. Full-disk encryption (FileVault or equivalent) is strongly recommended.

Please report your Mac model, chip, macOS version, and both successful and unsuccessful behaviour in GitHub Issues.
