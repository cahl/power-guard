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

Run with immediate acknowledgement (the default):

    ./macos/build/diagnostics/power_guard_sleep_lid_diagnostic

To test a delayed acknowledgement, pass a delay from 1 to 20 seconds:

    ./macos/build/diagnostics/power_guard_sleep_lid_diagnostic 10

Then close the lid and allow the Mac to sleep. The program logs the clamshell/sleep-reason properties, waits for the selected interval, and acknowledges the pending sleep transition. Reopen the lid and check that wake completes normally. Also test Apple menu → Sleep to compare ordinary sleep behaviour.

The delay is intentionally capped at 20 seconds, below the 30-second acknowledgement timeout documented in the IOKit SDK header. Keep the delay short during testing. The diagnostic never vetoes sleep and never invokes shutdown. If the process fails to acknowledge, macOS may proceed with sleep at its timeout; do not use this as a way to keep the machine awake.

AppleClamshellState and Last Sleep Reason are undocumented implementation details. Evidence from one Intel Mac and OS version is not a compatibility guarantee.
