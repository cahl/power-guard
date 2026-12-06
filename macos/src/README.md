# macOS protection engine

The first native engine implementation lives in `agent/power_guard_agent.c`.

## Build

From the repository root on macOS:

    bash macos/src/build-agent.sh

This builds `macos/build/power_guard_agent`. It does not install or launch it.

## Configuration contract

The engine reads the system-wide Core Foundation preferences domain
`cloud.eth0.powerguard` (any user, any host):

| Key | Type | Default | Range |
|---|---|---:|---:|
| `PowerProtectionEnabled` | Boolean | false | — |
| `LidProtectionEnabled` | Boolean | false | — |
| `GracePeriodSeconds` | Integer | 15 | 1–3600 |

The disabled defaults are intentional. The binary refuses to run unless its
effective user ID is root. Configuration must be provisioned by a future
privileged installer/helper and remain writable only by root.

For development-only inspection, the preferences can be viewed with:

    sudo defaults read /Library/Preferences/cloud.eth0.powerguard

Do not enable either protection through manual preference edits for routine
testing yet. The engine is not packaged, has not been validated on the target
Mac, and currently requires a service restart to pick up configuration
changes. No GUI or supported installer exists at this stage.

## Safety and implementation notes

- Power-source monitoring uses IOPowerSources notifications.
- If the service starts on battery, power-source protection remains disarmed
  until AC is observed; an initially battery-powered boot is not treated as an
  AC-disconnect event.
- AC reconnection cancels a pending grace timer.
- Grace expiry requests orderly shutdown using `posix_spawn`, without a shell.
- Lid shutdown requires both `AppleClamshellState = true` and the observed
  `Last Sleep Reason = Clamshell Sleep`. Missing or unexpected values do not
  trigger shutdown.
- The lid path requests shutdown and delays sleep acknowledgement for ten
  seconds, based on the successful diagnostic experiment. This is not a
  guarantee that shutdown will complete before sleep on other Macs or OS
  versions.
- Idle sleep (`kIOMessageCanSystemSleep`) is acknowledged normally. Only the
  later sleep transition is inspected.
- Events are written to the system log under the `PowerGuard` process name.

This is an initial implementation milestone, not yet a production-ready
release. It needs compilation and real-machine testing, live configuration
reload, lifecycle hardening, authorization/UI integration, and packaging.
