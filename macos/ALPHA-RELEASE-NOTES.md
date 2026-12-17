# Power Guard for macOS 0.1.5 — Alpha

This maintenance release restores individual power-controller selection on older Intel Macs and improves diagnostics when the macOS unified-log query fails.

## What's changed

- Restores per-controller power-input detection on Intel Macs that expose `AppleSmartBattery/PortControllerInfo` but do not expose the newer AppleHPM connector services.
- Keeps explicit USB-C and MagSafe 3 connector names on hardware where macOS provides the required connector metadata and a reliable mapping can be established.
- Uses generic `USB-C controller N` labels on the legacy Intel path rather than guessing physical left/right positions.
- Retains the safe fallback to **Any power source** when a reliable individual-controller mapping cannot be established.
- The activity log viewer now receives a clear error when `log show` fails instead of silently presenting the failure as an empty successful result.
- Corrects the log viewer's empty-state text to reflect its seven-day query window.

## Compatibility and validation

The app and installer remain universal for Intel and Apple silicon Macs (x86_64 and arm64). The legacy Intel detection path is based on the original controller-array implementation and the supplied three-state Intel IORegistry captures, which show the active controller changing when the charger is moved between tested USB-C ports.

The Intel fallback and log-query error path require runtime verification with this release. The M6 Mac's app/settings workflow and connector inventory have previously been tested; its physical connector-to-controller mapping still requires runtime diagnostic validation before relying on per-connector protection there. Other Mac models and macOS versions need testing.

## Unsigned package

The installer and app are intentionally unsigned and not notarized. macOS may block the installer until you explicitly approve it in System Settings → Privacy & Security. Do not disable Gatekeeper globally. Follow the installation instructions in the macOS README and install only if you trust this source.

## Before relying on it

Fresh installs leave power and lid protection disabled. Configure the desired protection options, verify the selected power input, and test safely before relying on the software. A zero-second power-removal grace period means shutdown begins immediately when the monitored input is disconnected; only use it if you are prepared for that behaviour. Full-disk encryption (FileVault or equivalent) is strongly recommended.

Please report your Mac model, chip, macOS version, and both successful and unsuccessful behaviour in GitHub Issues.
