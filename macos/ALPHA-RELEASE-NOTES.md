# Power Guard for macOS — Alpha

This is an experimental alpha release intended to gather compatibility feedback.

## Important compatibility notice

Runtime behaviour has so far been tested on one Intel Mac: MacBook Pro 15-inch 2018 (MacBookPro15,1), running macOS Sequoia 15.8.3. Other Intel Macs, Apple silicon Macs, and other macOS versions have not yet been validated.

The package contains universal x86_64 and arm64 binaries. This means it can run on both CPU architectures; it does not mean the protection behaviour has been validated on every Mac.

## Unsigned package

The installer and app are intentionally unsigned and not notarized. macOS may block the installer until you explicitly approve it in System Settings → Privacy & Security. Do not disable Gatekeeper globally. Follow the installation instructions in the macOS README and install only if you trust this source.

## Before relying on it

Fresh installs leave power and lid protection disabled. Configure the desired protection options, verify the selected power input, and test safely before relying on the software. Full-disk encryption (FileVault or equivalent) is strongly recommended.

Please report your Mac model, chip, macOS version, and both successful and unsuccessful behaviour in GitHub Issues.
