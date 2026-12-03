# Power Guard

**Linux AC-disconnect and laptop-lid shutdown protection.**

Power Guard is being developed from a working, desktop-independent Linux monitor into an installable application with a system service, command-line controls, and a cross-desktop tray interface.

> **Development status: early foundation — not yet a production release.**
> The monitor core, service definition, CLI foundation, and initial Debian packaging metadata are in place. The graphical tray application, complete package lifecycle, and broad distribution testing are still planned.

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

The planned GUI will include a **Power source to monitor** setting. It will discover available power-supply interfaces and let the user select the generic AC interface or an individual device/port. A custom sysfs `online` path may also be offered under advanced settings.

For example, one USB-C port interface observed on the ThinkPad X1 Carbon Gen 13 used during development was:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
```

The selector will show friendly device labels as well as the actual path, so users do not need to guess Linux sysfs names. The generic AC interface remains the default.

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

## Desktop support

The planned tray interface will target the StatusNotifierItem/AppIndicator protocol. This is supported by many KDE Plasma, XFCE, Cinnamon, and MATE panels. GNOME may require an AppIndicator extension. Power Guard will be tray-first: package installation will not create a desktop shortcut or application-menu launcher. The tray icon and launch-at-login behaviour will be configurable in the future preferences UI. An optional application-menu launcher may be offered separately; it will never be placed directly on the desktop automatically. Panels without tray support cannot display a tray icon, so CLI access remains available.

## Build status

The Debian packaging directory is an initial skeleton, not yet a validated installable package. Before a release, the project still needs:

1. A tray application and settings interface, including preferences for tray visibility, launch at login, optional application-menu launcher, and monitored power-source selection.
2. Correct PolicyKit authorization wiring and service-control/configuration-update tests.
3. Debian package build/install/upgrade/removal tests.
4. Integration tests for service lifecycle, power-source discovery and validation, missing hardware interfaces, and lid-inhibitor release.
5. A tested Ubuntu/Debian release before RPM and Arch packaging are added.

See [docs/architecture.md](docs/architecture.md) for design decisions and security boundaries.
