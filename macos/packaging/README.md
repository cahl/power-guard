# macOS packaging boundary

The macOS deliverable must be a separate product artifact, not a repackaged Linux binary.

## Required separation

- Use macOS-native distribution formats (evaluate signed/notarized .pkg and/or .dmg).
- Keep packaging scripts, manifests, resources, entitlements, signing configuration, and release metadata under macos/packaging/.
- Use a macOS-specific bundle identifier and application bundle layout.
- Store macOS configuration, state, logs, launchd plists, and privileged components in macOS-appropriate locations.
- Never read or write Linux paths such as /etc/power-guard, /run/power-guard, /usr/libexec/power-guard, or Linux systemd/PolicyKit configuration.
- Never install Linux executables, systemd units, Debian/RPM/Arch metadata, or Linux configuration files on macOS.
- Keep macOS versioning and release assets independent from Linux package versions and tags.
- Uninstall must remove only macOS-owned files and services.
- Signing/notarization credentials belong only to macOS workflows and are never required by Linux CI or releases.

## Not implemented yet

No installer, launch daemon, privileged helper, application bundle, signing, notarization, or upgrade/uninstall mechanism is shipped.

Before an installable package is produced, require a reviewed launchd/privilege model, secure config/log locations, explicit install/upgrade/rollback/uninstall behaviour, a package manifest containing only macOS-owned files, and clean-machine installation/removal tests.
