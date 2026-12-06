# Power Guard for macOS

> Experimental development area. Linux remains the primary and supported Power Guard platform.

This directory contains the independent macOS implementation. It is intentionally isolated from the existing Linux application, monitor, service, privileged helper, packaging, and release process.

## Development status

The initial feasibility work was performed on:

- MacBook Pro (15-inch, 2018), model identifier `MacBookPro15,1`
- Intel x86_64
- macOS Sequoia 15.8.3 (build 24H241)
- Xcode 16.4 / Apple clang 17.0.0

The following behaviours have been demonstrated with diagnostic-only programs:

- Initial power-source detection through IOKit.
- Power-source change notifications when switching between AC and battery.
- Starting a grace-period countdown after AC is disconnected.
- Cancelling the countdown when AC is restored, including repeated transitions.
- Receiving IOKit system sleep and wake notifications.
- Distinguishing a lid-close sleep from Apple menu → Sleep on this test machine by reading `AppleClamshellState` and `Last Sleep Reason` from `IOPMrootDomain` during `SystemWillSleep`.
- Delaying the sleep acknowledgement for one second in a diagnostic test, after which the Mac entered sleep normally.

These are feasibility observations, not a released feature or a support guarantee. In particular, `AppleClamshellState` and the observed sleep-reason properties are undocumented implementation details. The diagnostic work has not established that a complete shutdown can reliably finish before forced clamshell sleep.

## Platform boundary

The macOS implementation must remain independently buildable, testable, packageable, and releasable.

- Keep macOS-specific source, tests, resources, packaging, and documentation under `macos/`.
- Keep macOS-only automation in separately named GitHub Actions workflows.
- Do not change Linux source, Linux package metadata, Linux service files, Linux CI, or the Linux release workflow as part of macOS-only work.
- Do not make Linux builds or releases depend on an Apple runner, Xcode, macOS SDK, signing identity, or notarization credentials.
- Do not introduce macOS dependencies into the Linux application.
- Do not move or refactor existing Linux files merely to make room for macOS.
- Shared code is permitted only after a stable, platform-neutral interface has been demonstrated. A shared-code change must preserve independent Linux and macOS builds and be reviewed as a deliberate cross-platform change.

See [ARCHITECTURE.md](ARCHITECTURE.md) for the intended boundaries and development sequence.

## Versioning and releases

macOS releases must have their own version lifecycle and release trigger (proposed tag format: `macos-vX.Y.Z`). They must not trigger the existing Linux `v*` release workflow. The Linux release tags, artifacts, APT repository, and GitHub Pages deployment remain unchanged.

## Current limitations

- No macOS application or background service is shipped yet.
- No shutdown action is implemented by the feasibility diagnostics.
- Shutdown timing during forced clamshell sleep is unproven.
- The lid-state property is undocumented and has only been observed on the Intel test Mac.
- Apple Silicon compatibility has not been tested.
- Signing, notarization, distribution, permissions, and upgrade/uninstall behaviour remain to be designed and tested.
