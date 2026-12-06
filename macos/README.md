# Power Guard for macOS

Experimental development area. Linux remains the primary and supported Power Guard platform.

The macOS implementation is independent from the Linux application, monitor, service, privileged helper, configuration, package metadata, and release process. See [ARCHITECTURE.md](ARCHITECTURE.md) for the platform boundary and staged development plan.

## Development status

Feasibility tests were performed on a MacBook Pro (15-inch, 2018), model MacBookPro15,1, Intel x86_64, macOS Sequoia 15.8.3 (24H241), Xcode 16.4 / Apple clang 17.

Demonstrated on the test Mac:
- IOKit power-source state and change notifications.
- Grace-period start, expiry simulation, and cancellation on AC reconnection.
- IOKit sleep/wake notifications.
- Lid close distinguished from Apple menu → Sleep using observed IOPMrootDomain properties.
- A ten-second delayed sleep acknowledgement for both lid close and ordinary sleep.
- Explicit shutdown experiment: physical lid close launched `/sbin/shutdown -h now` and powered off the Mac.
- Ordinary Apple menu → Sleep was acknowledged without launching shutdown; the Mac slept and woke normally.
- The integrated engine's diagnostic mode honours independent power/lid preferences, detects live preference changes, and blocks shutdown execution.

These observations are not a support guarantee. `AppleClamshellState` and `Last Sleep Reason` are undocumented. Other Intel models, Apple Silicon, and other macOS versions remain untested.

## Current implementation

- `diagnostics/`: non-destructive power-source and sleep/lid diagnostics, plus a separately gated destructive shutdown experiment.
- `src/agent/power_guard_agent.c`: native protection engine with live configuration polling, SIGHUP reload, clean signal-driven termination, and diagnostic interlock.
- `src/build-agent.sh`: native engine build script.
- `packaging/`: root LaunchDaemon, package lifecycle scripts, development installer builder, and uninstaller.

Build the engine on macOS:

    bash macos/src/build-agent.sh

Build an unsigned development installer package on macOS:

    bash macos/packaging/build-installer.sh

The package is written under `macos/build/`. See [packaging/README.md](packaging/README.md) for installation, service inspection, logs, upgrade behaviour, and uninstall instructions.

The development installer seeds both protections as disabled on a fresh install, preserves existing preferences on upgrade, and bootstraps the root LaunchDaemon. It is not signed or notarized, and the package currently targets the architecture on which it is built. Installation and removal still require controlled runtime validation on the target Mac.

## Independent releases

The macOS version has its own VERSION file and must use its own release lifecycle (proposed tag format macos-vX.Y.Z). It must not trigger the Linux v* release workflow. Linux package versions, artifacts, APT repository, and GitHub Pages deployment remain independent.

## Still outstanding

The native menu-bar app, supported GUI settings, secure privileged configuration interface, universal Intel/Apple Silicon build, signing, notarization, upgrade/rollback testing, and independent macOS CI/release automation are not implemented. This remains experimental development software, not a public release.
