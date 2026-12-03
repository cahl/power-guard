# Power Guard architecture

## Goals

Power Guard turns the existing AC-disconnect/lid-shutdown monitor into a maintainable Linux application that can be packaged for multiple distributions and used across desktop environments.

## Components

- **Monitor core:** root-owned, desktop-independent process. It owns the power and lid state machine and runs under systemd.
- **System service:** acquires a systemd lid-switch inhibitor while protection is running. Stopping the service releases the inhibitor so the desktop's normal lid policy resumes.
- **CLI:** unprivileged user-facing command for status, logs, diagnostics, and service control.
- **Privileged helper:** fixed allowlist of service actions, invoked through PolicyKit authentication. It must not accept arbitrary commands, paths, or unit names.
- **Tray UI (planned):** unprivileged desktop process. The initial target is a StatusNotifierItem/AppIndicator-compatible implementation. Tray-first is the default: no desktop shortcut or application-menu launcher is installed or created automatically. Tray visibility and launch-at-login will be user-configurable; an application-menu launcher will be an optional preference, never a desktop shortcut.
- **Configuration:** root-owned `/etc/power-guard/power-guard.conf` for system-wide monitor settings; per-user GUI preferences belong under `~/.config/power-guard/`.

## Power-source detection

The generic default is `/sys/class/power_supply/AC/online`. Some hardware exposes a separate sysfs interface for each USB-C input. Selecting one of those paths allows a particular port to be monitored, but does not identify the physical charger: a power bank on that port is also treated as connected power.

The monitor must validate that the configured interface exists and is readable before it starts. It must exit with an error instead of silently treating a missing interface as battery power.

## Security model

- The monitor and privileged helper are installed root-owned and are not writable by ordinary users.
- The tray and CLI run as the logged-in user.
- No GUI process runs as root.
- Privileged operations are limited to a fixed list of Power Guard systemd actions.
- The service is **not enabled or started during package installation**. The user must explicitly enable protection.
- Do not use shell evaluation of GUI-provided strings or expose arbitrary systemctl invocation.

## Desktop integration

A StatusNotifierItem/AppIndicator is the preferred cross-desktop tray protocol. KDE Plasma, XFCE, Cinnamon, MATE, and compatible panels can host tray items. GNOME may require an AppIndicator extension. Window managers and panels without a tray host cannot display a tray icon; CLI access remains available. A future optional application-menu entry may provide an additional launch method, but no icon will be placed directly on the desktop.

The first packaged release should target Ubuntu/Debian. RPM and Arch packaging follow once installation, upgrade, removal, and service lifecycle behavior have been tested.

## Compatibility and migration

The original `ac-disconnect-shutdown.sh` remains in the repository unchanged as the known-working standalone version. The new monitor is developed separately under `src/monitor/`. Migration from the old `ac-disconnect-shutdown.service` must be explicit and must not silently enable or disable either service.
