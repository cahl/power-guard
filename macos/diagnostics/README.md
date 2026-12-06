# macOS diagnostic harnesses

These native programs preserve the non-destructive feasibility tests.

## Requirements

macOS with Xcode or Command Line Tools installed, Apple clang, the macOS SDK, IOKit, and CoreFoundation.

## Build

From the repository root:

    ./macos/diagnostics/build-diagnostics.sh

Binaries are written to macos/build/diagnostics/ and are not committed.

The build script uses explicit SDK and Clang resource include paths to avoid accidental use of conflicting headers in /usr/local/include. It does not modify host headers.

## Power-source diagnostic

Run with the default 15-second grace period:

    ./macos/build/diagnostics/power_guard_power_source_diagnostic

Or specify a test grace period (1..3600 seconds):

    ./macos/build/diagnostics/power_guard_power_source_diagnostic 15

Test AC connected, disconnect, reconnect before expiry, then disconnect and wait. The program prints WOULD SHUT DOWN at expiry. It never invokes shutdown. Starting on battery should leave monitoring disarmed until AC is connected.

## Sleep/lid diagnostic

    ./macos/build/diagnostics/power_guard_sleep_lid_diagnostic

Try closing/reopening the lid and then Apple menu → Sleep. It reports IOKit notifications and reads the observed clamshell/sleep-reason properties in the sleep callback. It does not delay or prevent sleep and never shuts down the Mac.

AppleClamshellState and Last Sleep Reason are undocumented implementation details. Evidence from one Intel Mac and OS version is not a compatibility guarantee.
