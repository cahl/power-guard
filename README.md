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

The original working standalone script is retained at [ac-disconnect-shutdown.sh](ac-disconnect-shutdown.sh) as a reference and compatibility fallback.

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
├── src/
│   ├── cli/
│   │   └── power-guard
│   ├── monitor/
│   │   └── power-guard-monitor
│   └── privileged/
│       └── systemctl-helper
├── systemd/
│   └── power-guard.service
└── tests/
    └── test-monitor-syntax.sh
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

The selector shows device labels and the actual sysfs path. The generic AC interface remains the default. Saving a different source uses the restricted privileged helper to validate and atomically update the root-owned configuration; if protection is running, the service is restarted so it reads the new source.

The interface represents a power-supply endpoint or port, not the identity of the physical charger. A power bank connected to the monitored port also counts as connected power.

A selected interface must be validated before it is saved and again when the monitor starts. Changing the source while protection is active should restart the monitor in a controlled way, with the UI explaining that the new source's current online/offline state determines whether the AC-disconnect trigger is armed. Invalid or missing paths must never be silently interpreted as battery power.

## Security and activation

- The monitor and privileged helper are intended to be installed root-owned.
- The CLI and future tray interface run as the logged-in user.
- The GUI must never run as root.
- Privileged service actions are restricted to a fixed allowlist.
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

The tray application uses Qt 6 `QSystemTrayIcon`, which integrates with StatusNotifierItem-compatible panels and traditional system trays. This is supported by many KDE Plasma, XFCE, Cinnamon, and MATE panels. GNOME may require an AppIndicator extension. Power Guard will be tray-first: package installation will not create a desktop shortcut or application-menu launcher. The tray icon visibility and launch-at-login behaviour are configurable in Settings. The application-menu entry is optional and off by default. An optional application-menu launcher may be offered separately; it will never be placed directly on the desktop automatically. Panels without tray support cannot display a tray icon, so CLI access remains available.

## Build status

The Debian packaging directory is an initial skeleton, not yet a validated installable package. Before a release, the project still needs:

1. A tray application and settings interface, including preferences for tray visibility, launch at login, optional application-menu launcher, and monitored power-source selection.
2. Correct PolicyKit authorization wiring and service-control/configuration-update tests.
3. Debian package build/install/upgrade/removal tests.
4. Integration tests for service lifecycle, power-source discovery and validation, missing hardware interfaces, and lid-inhibitor release.
5. A tested Ubuntu/Debian release before RPM and Arch packaging are added.

See [docs/architecture.md](docs/architecture.md) for design decisions and security boundaries.
