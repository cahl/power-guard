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

These observations are not a support guarantee. `AppleClamshellState` and `Last Sleep Reason` are undocumented. Other Intel models, Apple Silicon, and other macOS versions remain untested.

## Current implementation

- `diagnostics/`: non-destructive power-source and sleep/lid diagnostics, plus a separately gated destructive shutdown experiment.
- `src/agent/power_guard_agent.c`: first native protection-engine implementation.
- `src/build-agent.sh`: native engine build script.
- `packaging/cloud.eth0.powerguard.agent.plist`: proposed root LaunchDaemon definition.

Build the engine on macOS:

    bash macos/src/build-agent.sh

This only compiles the binary into `macos/build/`; it does not install or run it. See [src/README.md](src/README.md) for configuration defaults, safety behaviour, and current limitations.

The engine defaults both protections to disabled and reads root-owned system-wide preferences. It has not yet been compiled or validated on the target Mac as a production service. Do not install or run it manually yet.

## Independent releases

The macOS version has its own VERSION file and must use its own release lifecycle (proposed tag format macos-vX.Y.Z). It must not trigger the Linux v* release workflow. Linux package versions, artifacts, APT repository, and GitHub Pages deployment remain independent.

## Still outstanding

No supported installer, menu-bar app, configuration UI, privileged configuration helper, live config reload, signing, notarization, or upgrade/uninstall mechanism is shipped. The LaunchDaemon plist is a packaging draft and is not yet wired into an installer.
