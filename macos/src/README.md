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
testing yet. The engine is not packaged, and no GUI or supported installer
exists at this stage. Configuration changes currently require a service
restart; live reload and the privileged configuration interface are future work.

## Safe diagnostic mode

The engine supports an explicit `--diagnostic` mode for foreground
observation. It requires root, just like normal mode:

    sudo macos/build/power_guard_agent --diagnostic

In this mode, the engine monitors power-source and sleep notifications even
when the stored protection preferences are disabled. It logs simulated grace
period expiry and physical lid-close detection, but **all shutdown execution is
blocked**. It also acknowledges a detected lid-close sleep transition
immediately rather than delaying sleep. This mode is intended for initial
runtime checks and controlled AC disconnect/reconnect observation.

Stop it with Ctrl-C. Do not start it as a LaunchDaemon. Logs are written through
the macOS system logging facility; in another Terminal, inspect them with:

    log stream --style compact --predicate 'process == "power_guard_agent"'

Normal mode has no diagnostic safety interlock and must not be run manually
during this development stage.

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
release. The native engine has compiled successfully on the target Intel Mac.
It still needs safe runtime validation, live configuration reload,
lifecycle hardening, authorization/UI integration, and packaging.
