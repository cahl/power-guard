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

Some laptops expose individual USB-C power-supply interfaces. On the ThinkPad X1 Carbon Gen 13 used during development, one observed port interface was:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
```

The interface represents a power-supply endpoint or port, not the identity of the physical charger. A power bank connected to the monitored port also counts as connected power.

The monitor refuses to start if the configured interface is missing or unreadable. This avoids silently interpreting a broken configuration as battery operation and starting an unexpected shutdown countdown.

## Security and activation

- The monitor and privileged helper are intended to be installed root-owned.
- The CLI and future tray interface run as the logged-in user.
- The GUI must never run as root.
- Privileged service actions are restricted to a fixed allowlist.
- Package installation deliberately does **not** enable or start the service.
- Review the power interface and grace period before explicitly enabling protection.

## Desktop support

The planned tray interface will target the StatusNotifierItem/AppIndicator protocol. This is supported by many KDE Plasma, XFCE, Cinnamon, and MATE panels. GNOME may require an AppIndicator extension. Power Guard will be tray-first: package installation will not create a desktop shortcut or application-menu launcher. The tray icon and launch-at-login behaviour will be configurable in the future preferences UI. An optional application-menu launcher may be offered separately; it will never be placed directly on the desktop automatically. Panels without tray support cannot display a tray icon, so CLI access remains available.

## Build status

The Debian packaging directory is an initial skeleton, not yet a validated installable package. Before a release, the project still needs:

1. A tray application and settings interface, including preferences for tray visibility, launch at login, and an optional application-menu launcher.
2. Correct PolicyKit authorization wiring and service-control tests.
3. Debian package build/install/upgrade/removal tests.
4. Integration tests for service lifecycle, missing hardware interfaces, and lid-inhibitor release.
5. A tested Ubuntu/Debian release before RPM and Arch packaging are added.

See [docs/architecture.md](docs/architecture.md) for design decisions and security boundaries.
