# macOS packaging

The macOS deliverable is a separate product artifact, not a repackaged Linux binary. All package inputs and scripts live in this directory.

## Current development installer

Build on a Mac with Xcode command-line tools:

    bash macos/packaging/build-installer.sh

The package is written to:

    macos/build/PowerGuard-macOS-0.1.1.pkg

An optional first argument selects a different output path. The builder compiles the native engine, validates the LaunchDaemon plist, stages only macOS-owned files, and invokes Apple's `pkgbuild`.

Verify the finished package before installing:

    bash macos/packaging/verify-package.sh

The verifier checks the package identifier/version, exact payload allowlist, and presence/executable mode of both lifecycle scripts. It does not replace a runtime installation test.

Install on the test Mac with:

    sudo installer -pkg macos/build/PowerGuard-macOS-0.1.1.pkg -target /

The package installs:

| Component | Destination |
|---|---|
| Root protection engine | `/Library/PrivilegedHelperTools/cloud.eth0.powerguard.agent` |
| LaunchDaemon definition | `/Library/LaunchDaemons/cloud.eth0.powerguard.agent.plist` |
| Uninstaller | `/Library/Application Support/Power Guard/uninstall.sh` |
| System preferences | `/Library/Preferences/cloud.eth0.powerguard.plist` |

The installer seeds missing preferences with both protections disabled and a 15-second grace period. Existing preferences are preserved during upgrades. The preferences file is root-owned and mode 0600. The installer then bootstraps the root LaunchDaemon.

Inspect the service:

    sudo launchctl print system/cloud.eth0.powerguard.agent

Follow engine logs:

    log stream --style compact --predicate 'process == "power_guard_agent"'

## Upgrade validation

Before upgrading, record the current settings:

    sudo defaults read /Library/Preferences/cloud.eth0.powerguard

Build a package with a higher `macos/VERSION`, verify it, and install it over the existing package:

    bash macos/packaging/build-installer.sh
    bash macos/packaging/verify-package.sh
    sudo installer -pkg macos/build/PowerGuard-macOS-0.1.1.pkg -target /

The preinstall script unloads the old daemon before replacement and refuses to proceed if it remains loaded. The postinstall script seeds only missing keys and bootstraps the new daemon. Verify that settings are unchanged and that launchd reports the service running.

## Uninstall

Uninstall while preserving preferences:

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

To explicitly remove saved protection settings as well:

    sudo "/Library/Application Support/Power Guard/uninstall.sh" --purge-preferences

The uninstaller verifies that launchd has unloaded the daemon before deleting its executable. If the service remains loaded, it stops rather than removing a potentially active executable. It removes only the macOS-owned files listed above. Preferences are preserved by default so a later reinstall does not silently reset the user's choices.

## Runtime acceptance checks

Use a test Mac and keep both protections disabled while validating install/upgrade/uninstall lifecycle. Never close the lid or disconnect AC while the corresponding real protection is enabled unless an actual shutdown is intended.

Grace-period reconfiguration can be observed safely with power protection enabled while AC remains connected. To test an active countdown safely, use the engine's `--diagnostic` mode (not the installed production daemon); diagnostic mode blocks all shutdown execution.

After changing a preference, allow a few seconds for the daemon's two-second poll:

    sudo defaults write /Library/Preferences/cloud.eth0.powerguard GracePeriodSeconds -int 35
    sudo log show --last 2m --info --style compact --predicate 'process == "power_guard_agent" AND eventMessage CONTAINS[c] "Configuration"'

The expected configuration line should report the updated grace value. Restore the desired value afterwards.

After uninstall, verify that the launchd service is absent and the three installed files are gone. Without `--purge-preferences`, the preferences file should remain; with that explicit option, it should be removed.

## Important development limitations

- This package is unsigned and not notarized. It is for controlled development on the test Mac, not public distribution.
- The package currently contains a native engine for the architecture on which it is built; it is not yet a universal Intel/Apple Silicon package.
- The service starts with both protections disabled on a fresh install. There is not yet a supported GUI or privileged settings interface to enable them.
- The LaunchDaemon runs the engine as root. The engine is intentionally separate from the future interactive menu-bar application.
- Lid detection depends on undocumented clamshell state properties. Compatibility beyond the tested Intel Mac and macOS Sequoia remains unestablished.
- Signing, notarization, a final app bundle, and release automation are not included.

## Platform separation requirements

- Never install Linux executables, systemd units, Debian/RPM/Arch metadata, PolicyKit rules, or Linux configuration files on macOS.
- Keep macOS versioning and release assets independent from Linux package versions and tags.
- Keep signing/notarization credentials exclusive to macOS workflows; Linux CI and releases must not depend on them.
- Uninstall must remove only macOS-owned files and services.
