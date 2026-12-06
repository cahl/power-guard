# Power Guard for macOS

Experimental development area. Linux remains the primary and supported Power Guard platform.

The macOS implementation is independent from the Linux application, monitor, service, privileged helper, configuration, package metadata, and release process. See ARCHITECTURE.md for the platform boundary and development sequence.

## Development status

Feasibility tests were performed on a MacBook Pro (15-inch, 2018), model MacBookPro15,1, Intel x86_64, macOS Sequoia 15.8.3 (24H241), Xcode 16.4 / Apple clang 17.

Demonstrated in diagnostic-only programs:
- IOKit power-source state and change notifications.
- Grace-period start, expiry simulation, and cancellation on AC reconnection.
- IOKit sleep/wake notifications.
- On the test machine, different clamshell/sleep-reason values during lid-close sleep versus Apple menu sleep.
- A one-second delayed sleep acknowledgement still allowed normal sleep.

These observations are not a support guarantee. AppleClamshellState and the observed sleep-reason properties are undocumented. Complete shutdown before forced clamshell sleep remains unproven.

## Diagnostic harnesses

See diagnostics/README.md. Both tools are non-destructive; neither invokes shutdown.

## Independent releases

The macOS version has its own VERSION file and must use its own release lifecycle (proposed tag format macos-vX.Y.Z). It must not trigger the Linux v* release workflow. Linux package versions, artifacts, APT repository, and GitHub Pages deployment remain independent.

## Current limitations

No macOS application or background service is shipped. Shutdown integration, launchd, authorization, signing, notarization, Apple Silicon compatibility, and broader OS/hardware testing remain outstanding.
