# Power Guard

**Linux AC-disconnect and laptop-lid shutdown protection.**

Power Guard is being developed from a working, desktop-independent Linux monitor into an installable application with a system service, command-line controls, and a cross-desktop tray interface.

> **Development status: early foundation — not yet a production release.**
> The monitor core, service definition, CLI foundation, and initial Debian packaging metadata are in place. A first Qt 6 system-tray application and settings dialog are now included. The package and service lifecycle still require CI validation and real-machine testing.

## Intended behaviour

- Shut down after a configurable grace period when the selected external power source is disconnected.
- Shut down immediately when the laptop lid transitions from open to closed.
- Cancel a pending AC shutdown if the selected power source is restored.
- Keep lid monitoring active while the AC grace-period countdown runs.
- Release the lid-switch inhibitor when protection is stopped, restoring the desktop's normal lid behaviour.

The original working standalone script is retained at [ac-disconnect-shutdown.sh](ac-disconnect-shutdown.sh) as a reference and compatibility fallback. Its complete pre-refactor Ubuntu/GNOME installation guide is preserved in [docs/legacy-install-guide.md](docs/legacy-install-guide.md).

## Project structure

```text
power-guard/
├── config/
│   └── power-guard.conf
├── debian/
│   ├── changelog
│   ├── control
│   ├── postinst
│   ├── postrm
│   ├── power-guard.install
│   └── rules
├── docs/
│   ├── architecture.md
│   └── legacy-install-guide.md
├── polkit/
│   └── org.powerguard.policy
├── src/
│   ├── cli/
│   │   └── power-guard
│   ├── gui/
│   │   └── power-guard-gui
│   ├── monitor/
│   │   └── power-guard-monitor
│   └── privileged/
│       └── systemctl-helper
├── systemd/
│   └── power-guard.service
└── tests/
    ├── test-gui.py
    ├── test-monitor-syntax.sh
    └── test-policy.py
```

## Power-source configuration

The initial generic Linux default is:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/AC/online"
```

The tray application's **Settings → Power source to monitor** selector discovers available power-supply interfaces and lets the user select the generic AC interface or an individual device/port. An advanced custom path field is also available, restricted to a device's `online` attribute under `/sys/class/power_supply/`.

For example, one USB-C port interface observed on the ThinkPad X1 Carbon Gen 13 used during development was:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
```

The selector shows device labels and the actual sysfs path. The generic AC interface remains the default. Saving a different source passes through the restricted privileged helper, which validates the sysfs attribute and atomically updates the root-owned configuration. If protection is running, the helper restarts the service; if protection is stopped, it remains stopped.

The interface represents a power-supply endpoint or port, not the identity of the physical charger. A power bank connected to the monitored port also counts as connected power.

The GUI validates the selection before requesting the change, the privileged helper validates it again, and the monitor validates it at startup. The confirmation dialog explains that the new source's current online/offline state determines whether the AC-disconnect trigger is armed. Invalid or missing paths are never silently interpreted as battery power.

## Security and activation

- The monitor and privileged helper are intended to be installed root-owned.
- The CLI and tray interface run as the logged-in user.
- The GUI must never run as root.
- Privileged service actions are restricted to a fixed allowlist and a dedicated PolicyKit action that requires administrator authentication.
- Updating the system-wide monitored power source requires a narrowly scoped, validated privileged operation; the GUI must not write the root-owned configuration directly.
- Package installation deliberately does **not** enable or start the service.
- Review the power interface and grace period before explicitly enabling protection.

## Running the tray application

After installing the package, start the tray application from a terminal with:

```bash
power-guard-gui
```

On its first manual launch, Power Guard enables its per-user launch-at-login entry by default. This does not enable or start the system protection service. The tray application's **Settings** dialog lets you change that preference, hide the tray icon, and optionally create an application-menu entry. No desktop shortcut is created.

The tray process and the system protection service are independent. Quitting the tray application does not stop protection.

## Desktop support

The tray application uses Qt 6 `QSystemTrayIcon`, which integrates with StatusNotifierItem-compatible panels and traditional system trays. This is supported by many KDE Plasma, XFCE, Cinnamon, and MATE panels. GNOME may require an AppIndicator extension. Power Guard is tray-first: package installation does not create a desktop shortcut or application-menu launcher. Tray visibility and launch-at-login behaviour are configurable in Settings. An application-menu entry is optional and off by default; no desktop shortcut is ever created automatically. Panels without tray support cannot display a tray icon, so CLI access remains available.

## Build status

The Debian packaging directory is an initial skeleton, not yet a validated installable package. Before a release, the project still needs:

1. Real desktop-session testing of the Qt tray application, especially GNOME and KDE/StatusNotifierItem integration.
2. Correctly scoped PolicyKit authorization and service-control/configuration-update tests.
3. Debian package build, install, upgrade, and removal tests.
4. Hardware integration tests for source transitions, lid events, missing interfaces, and inhibitor release.
5. A tested Ubuntu/Debian release before RPM and Arch packaging are added.

See [docs/architecture.md](docs/architecture.md) for design decisions and security boundaries.
