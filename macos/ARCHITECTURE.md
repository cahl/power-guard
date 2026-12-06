# macOS architecture and isolation plan

## Product priority

Power Guard is Linux-first. Linux is the core product; macOS is an optional implementation. macOS work must never become a prerequisite for developing, validating, packaging, or releasing Linux.

## Repository boundaries

Keep all existing Linux paths and implementation unchanged. Do not move or refactor Linux files to accommodate macOS.

All macOS-specific source, tests, resources, packaging, and documentation belong under macos/. Proposed layout:

    macos/
      README.md
      ARCHITECTURE.md
      VERSION
      diagnostics/
      src/
        app/
        agent/
        platform/
      tests/
      packaging/
      resources/
      docs/

Add directories when real code is ready; avoid empty scaffolding.

The macOS backend will use native facilities such as IOKit/IOPowerSources and launchd. Linux systemd, sysfs, PolicyKit, and Linux filesystem assumptions must not leak into macOS code.

## Separate package and configuration

The eventual macOS package is a completely separate deliverable with its own bundle identifier, version, installer, signing/notarization, configuration, state, logs, service definitions, and uninstall logic. It must not contain or install Linux binaries, Linux config files, systemd units, PolicyKit rules, Debian/RPM/Arch metadata, or Linux-specific helpers.

Likewise, the Linux package must not contain macOS binaries, launchd plists, app bundles, or macOS configuration. Package manifests and release assets are platform-specific.

## GUI and shared code

The current Linux GUI is Python/PyQt6. Reuse of visual design or platform-neutral UI logic may be evaluated later, but is not a prerequisite. Do not force a shared directory or abstraction prematurely.

Any future shared code requires explicit interfaces, independently installable dependency sets, platform-specific packaging/service management, and tests proving both builds remain independent.

## Background process and privileges

The eventual design must distinguish the interactive menu-bar application from the protection process that remains active when the UI is closed or logged out. Evaluate launchd lifecycle, least privilege, authorization, secure helper communication, config ownership, logging, and uninstall/upgrade behaviour.

Do not run a permanently privileged process for convenience. Do not invoke shutdown from diagnostic prototypes.

## Lid-close evidence and limitations

On the Intel MacBookPro15,1 test machine, IOKit SystemWillSleep callbacks read IOPMrootDomain properties:
- Lid closure: AppleClamshellState = Yes; Last Sleep Reason = Clamshell Sleep.
- Apple menu → Sleep: AppleClamshellState = No; Last Sleep Reason = Software Sleep.

A one-second delay before IOAllowPowerChange still allowed normal sleep. This is promising evidence, not an API guarantee. The properties are undocumented; the callback does not guarantee a full shutdown can finish before forced sleep; and forced clamshell sleep must not be treated as ordinary vetoable idle sleep. Apple Silicon and other macOS releases are untested.

Do not advertise lid protection as reliable until timing and behaviour are proven on supported hardware/OS combinations. If reliable action before forced sleep is not possible, mark the feature unsupported.

## Power-source evidence

IOPS power-source notifications and IOPSGetProvidingPowerSourceType detected AC → Battery and Battery → AC transitions on the test Mac. A diagnostic grace period expired as expected; reconnection cancelled it across repeated cycles. Diagnostics only printed a simulated shutdown message.

Prefer documented IOKit power-source APIs over private IORegistry properties. Test initial state, notifications, sleep/wake, adapter changes, and reconnection races.

## Independent CI and releases

- macOS validation belongs in a dedicated workflow with macos/** path filters.
- Do not add macOS runners to Linux validation matrices.
- Do not make Linux releases depend on macOS CI.
- Keep macOS packaging, signing, notarization, and release assets independent.
- Use macOS-only tags such as macos-vX.Y.Z; ensure Linux v* release triggers do not match them.
- Keep macOS versioning under macos/VERSION.

## Development sequence

1. Platform boundary and feasibility record.
2. Reproducible, non-destructive native diagnostic harnesses.
3. Power-source backend without shutdown.
4. Lid backend timing and compatibility investigation.
5. launchd lifecycle and least-privilege authorization.
6. Menu-bar UI.
7. Independent packaging, signing, notarization, and release workflow.
8. Apple Silicon and broader macOS compatibility.

Deliver focused changes on the macOS feature branch. Linux remains independently releasable throughout.


## First protection-engine implementation

The initial C engine now exists at `src/agent/power_guard_agent.c`, with a
native build script and a proposed root LaunchDaemon plist. It is intentionally
not installed or enabled by default.

Configuration is read from the system-wide Core Foundation preferences domain
`cloud.eth0.powerguard`. Both protections default to disabled. The engine
requires root, uses IOPowerSources notifications for AC transitions, cancels
the grace timer on reconnection, and invokes orderly shutdown without a shell.
Power-source protection remains disarmed when the service starts on battery
until AC has first been observed.

For lid protection, the engine requires both the observed closed clamshell
boolean and the observed `Clamshell Sleep` reason. Missing or mismatched
properties fail closed (no shutdown). It requests shutdown and delays sleep
acknowledgement by ten seconds, based on the test Mac experiment. This remains
dependent on undocumented properties and must be treated as compatibility
sensitive.

The first engine milestone still requires a successful native build and
real-machine validation. It is not yet a production-ready service: configuration
reload, lifecycle/termination hardening, secure privileged configuration
changes, UI integration, packaging, and broader compatibility testing remain.
