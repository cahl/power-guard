# macOS architecture and isolation plan

## Primary project principle

Power Guard is a Linux-first project. Linux is the core product; macOS is an optional platform implementation. The macOS work must never become a prerequisite for developing, validating, packaging, or releasing Linux.

The initial macOS implementation is deliberately separate rather than an immediate cross-platform rewrite.

## Repository boundaries

### Linux (existing implementation)

The existing Linux implementation remains in its current locations:

- `src/`
- `systemd/`
- `polkit/`
- `debian/`
- `packaging/arch/`
- `packaging/rpm/`
- Linux-specific tests and workflows

Do not move, rename, or refactor these paths as part of macOS work.

### macOS (new implementation)

All macOS-specific work belongs under `macos/`, with a proposed structure that can evolve as implementation decisions are validated:

```text
macos/
├── README.md
├── ARCHITECTURE.md
├── VERSION
├── src/
│   ├── app/
│   ├── agent/
│   └── platform/
├── tests/
├── packaging/
├── resources/
└── docs/
```

This is a target layout, not a requirement to create empty directories in advance. Add components when they have real code and tests.

The macOS backend will use native macOS facilities where appropriate (IOKit / IOPowerSources for power state and notifications, launchd for lifecycle management, and macOS-native authorization and shutdown mechanisms). Linux systemd, sysfs, PolicyKit, and Linux shutdown assumptions must not leak into macOS code.

## GUI and shared code

The current Linux GUI is a Python / PyQt6 tray application. Reuse of its visual design or platform-neutral UI logic may be evaluated later, but it is not a prerequisite for the macOS prototype.

Do not force a shared directory or shared abstraction prematurely. First establish a working macOS backend and identify genuinely platform-neutral contracts. If code is later shared:

1. Keep platform-specific operations behind explicit interfaces.
2. Keep Linux and macOS dependency sets independently installable.
3. Keep platform-specific packaging and service management separate.
4. Add tests proving that changes to shared code do not break either platform.
5. Avoid making a Linux release wait for macOS CI or vice versa.

## Background process and privileges

The eventual macOS design must distinguish the interactive menu-bar application from the protection process that remains active when the UI is closed or logged out.

Evaluate launchd service types and lifecycle, least-privilege operation, authorization boundaries, secure helper communication, logging, configuration ownership, and uninstall/upgrade behaviour before implementing privileged actions.

Do not run a permanently privileged process merely for convenience. Do not execute shutdown from the diagnostic prototypes. Any shutdown implementation requires explicit design review and controlled tests.

## Lid-close detection: evidence and limitations

The Intel MacBook Pro feasibility test registered for IOKit system power notifications. In the `kIOMessageSystemWillSleep` callback, it read properties from `IOPMrootDomain`:

- Physical lid closure: `AppleClamshellState = Yes`, `Last Sleep Reason = Clamshell Sleep`.
- Apple menu → Sleep: `AppleClamshellState = No`, `Last Sleep Reason = Software Sleep`.

A one-second delay before calling `IOAllowPowerChange` still allowed the Mac to enter sleep normally.

This is promising experimental evidence, but it is not a supported API contract:

- `AppleClamshellState` and the observed registry properties are undocumented.
- The sleep callback does not itself guarantee that a shutdown can complete before forced sleep.
- Forced clamshell sleep cannot be treated as an ordinary idle-sleep request that an application may veto.
- The result has only been observed on one Intel MacBook Pro and one macOS installation.

Before enabling lid-close shutdown, investigate callback timing, process scheduling, shutdown initiation, race conditions, and behaviour across supported hardware and OS versions. If reliable pre-sleep shutdown cannot be demonstrated, lid-close protection must remain explicitly unsupported rather than being presented as reliable.

## Power-source detection

The feasibility diagnostic used IOKit power-source notifications and `IOPSGetProvidingPowerSourceType()`. On the test Mac, it detected AC → Battery and Battery → AC transitions. A 15-second diagnostic grace period expired as expected, and reconnecting AC before expiry cancelled it. Repeated disconnect/reconnect cycles behaved consistently.

The diagnostic deliberately printed a simulated shutdown message only. It did not invoke shutdown.

Prefer documented IOKit power-source APIs over parsing private IORegistry properties for power-source state. Test initial state, notification delivery, sleep/wake interactions, adapter changes, and reconnection races.

## Independent build, CI, and release lifecycle

macOS automation must be separate from the existing Linux workflows.

- Use a dedicated macOS validation workflow with path filters for `macos/**` and its own workflow file.
- Do not add macOS runners to the Linux validation matrix.
- Do not add macOS jobs as required dependencies of the Linux release.
- Keep macOS packaging, signing, notarization, and release assets independent.
- Use a macOS-only tag namespace such as `macos-vX.Y.Z`; ensure the existing Linux `v*` release workflow is not triggered by it.
- Keep a macOS-specific version file under `macos/` so its development cadence does not force Linux version bumps.

A macOS CI workflow should be introduced when there is buildable macOS source to validate. It should not create a false green check by merely checking documentation.

## Development sequence

1. **Foundation and feasibility record** — document the boundary and the verified/unverified observations.
2. **Native diagnostic harnesses** — retain reproducible, non-destructive tests for power-source and sleep/lid notifications.
3. **Power-source backend** — implement and test state transitions, grace periods, reconnection cancellation, and sleep/wake handling. No shutdown action until separately reviewed.
4. **Lid backend investigation** — prove whether a reliable pre-sleep action is possible; document hardware/OS limits.
5. **Background lifecycle and authorization** — design launchd integration and least-privilege privileged operations.
6. **Menu-bar UI** — evaluate Qt reuse versus a native macOS UI without compromising platform isolation.
7. **Packaging and distribution** — separate app packaging, signing, notarization, upgrade/uninstall, and macOS release workflow.
8. **Broader compatibility** — test Apple Silicon and additional supported macOS versions before claiming support.

Each stage should be delivered as a focused PR. Linux remains independently releasable throughout.
