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

## Explicit shutdown experiment (destructive)

This is a separate binary and is **not** part of the ordinary sleep/lid
diagnostic. It tests whether an orderly shutdown can take precedence over a
physical clamshell sleep transition on the test Mac.

**Warning: running this mode can power off the Mac when its lid is closed.
Save all work first. Do not run it unattended.**

Run only when deliberately ready to power off the machine:

    sudo ./macos/build/diagnostics/power_guard_shutdown_lid_diagnostic --test-shutdown

The optional acknowledgement delay defaults to 15 seconds and accepts 1..20:

    sudo ./macos/build/diagnostics/power_guard_shutdown_lid_diagnostic --test-shutdown 15

The program refuses to start without the exact `--test-shutdown` flag and root
privileges. On a sleep callback, it reads `AppleClamshellState`; only a reported
closed lid launches `/sbin/shutdown -h now`. Software-initiated sleep should
not launch shutdown. The pending sleep transition is acknowledged after the
configured delay, allowing macOS to continue its normal transition if shutdown
does not take precedence.

This is an experiment, not a supported implementation. It uses undocumented
clamshell state and a command-line shutdown path; results on this one Intel Mac
do not establish behaviour on other macOS versions or Apple Silicon. Keep
the original non-destructive diagnostic for all routine tests.
