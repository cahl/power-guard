# macOS packaging

The macOS deliverable is a separate product artifact, not a repackaged Linux binary. All package inputs and scripts live in this directory.

## Current development installer

A first unsigned component package can be built on a Mac with Xcode command-line tools:

    bash macos/packaging/build-installer.sh

The package is written to:

    macos/build/PowerGuard-macOS-0.1.0.pkg

An optional first argument selects a different output path. The builder compiles the native engine, validates the LaunchDaemon plist, stages only macOS-owned files, and invokes Apple's `pkgbuild`.

Install on the test Mac with:

    sudo installer -pkg macos/build/PowerGuard-macOS-0.1.0.pkg -target /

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

Uninstall while preserving preferences:

    sudo "/Library/Application Support/Power Guard/uninstall.sh"

To explicitly remove the saved protection settings as well:

    sudo "/Library/Application Support/Power Guard/uninstall.sh" --purge-preferences

The uninstaller stops the service and removes only the macOS-owned files listed above. It preserves preferences by default so a later reinstall does not silently reset the user's choices.

## Important development limitations

- This package is unsigned and not notarized. It is for controlled development on the test Mac, not public distribution.
- The package currently contains a native engine for the architecture on which it is built; it is not yet a universal Intel/Apple Silicon package.
- The service starts with both protections disabled on a fresh install. There is not yet a supported GUI or privileged settings interface to enable them.
- The LaunchDaemon runs the engine as root. The engine is intentionally separate from the future interactive menu-bar application.
- Lid detection depends on undocumented clamshell state properties. Compatibility beyond the tested Intel Mac and macOS Sequoia remains unestablished.
- Installation, upgrade, rollback, and uninstall still require controlled runtime validation on the target Mac.
- Signing, notarization, a final app bundle, and release automation are not included.

## Platform separation requirements

- Never install Linux executables, systemd units, Debian/RPM/Arch metadata, PolicyKit rules, or Linux configuration files on macOS.
- Keep macOS versioning and release assets independent from Linux package versions and tags.
- Keep signing/notarization credentials exclusive to macOS workflows; Linux CI and releases must not depend on them.
- Uninstall must remove only macOS-owned files and services.
