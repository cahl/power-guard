# Power Guard architecture

## Goals

Power Guard turns the existing AC-disconnect/lid-shutdown monitor into a maintainable Linux application that can be packaged for multiple distributions and used across desktop environments.

## Components

- **Monitor core:** root-owned, desktop-independent process. It owns the power and lid state machine and runs under systemd.
- **System service:** acquires a systemd lid-switch inhibitor only while lid protection is enabled and a lid-state interface is available. Disabling lid protection releases the inhibitor even when power-source protection remains active; stopping the service always releases it.
- **CLI:** unprivileged user-facing command for status, logs, diagnostics, and service control.
- **Privileged helper:** fixed allowlist of service actions, invoked through the dedicated `org.powerguard.manage` PolicyKit action. The policy requires administrator authentication and binds the action to the installed helper path. It must not accept arbitrary commands, paths, or unit names.
- **Tray UI:** unprivileged Python/Qt 6 desktop process using `QSystemTrayIcon`, integrating with StatusNotifierItem-compatible panels and traditional system trays. The tray uses the shared Power Guard shield silhouette and reflects both independent protection settings: green when the service is running with power-source and lid protection enabled, yellow when it is running with exactly one protection enabled, red when the service is stopped/failed or both protections are disabled, and grey when service status is unavailable. During an AC-disconnect grace period, the monitor publishes the remaining seconds through its world-readable runtime status file. The GUI can optionally show a prominent always-on-top countdown window; this is disabled by default and never controls or delays the root monitor's shutdown decision. The package also installs the branded application icon and a system-wide application-menu launcher. Users can hide or restore the menu entry and configure tray visibility and launch-at-login in Settings; no desktop shortcut is created.
- **Configuration:** root-owned `/etc/power-guard/power-guard.conf` for system-wide monitor settings, including independent `POWER_GUARD_POWER_SOURCE_ENABLED` and `POWER_GUARD_LID_ENABLED` switches (both default to `true`); per-user GUI preferences belong under `~/.config/power-guard/`.

## Power-source detection and selection

The generic default is `/sys/class/power_supply/AC/online`. Some hardware exposes a separate sysfs interface for each USB-C input. Selecting one of those paths allows a particular port to be monitored, but does not identify the physical charger: a power bank on that port is also treated as connected power.

The GUI's **Power source to monitor** selector enumerates suitable power-supply interfaces under `/sys/class/power_supply/`, shows a readable device label together with its underlying sysfs path, and retains the generic AC interface as the default. An advanced custom path field is restricted to the `online` attribute of a named device in that hierarchy. For example, the ThinkPad X1 Carbon Gen 13 used during development exposes `/sys/class/power_supply/ucsi-source-psy-USBC000:002/online` for one USB-C port.

The selector should offer:
- **Automatic / generic AC** — use `/sys/class/power_supply/AC/online` (default).
- **Detected power-supply interface** — choose an individual discovered interface, such as a USB-C port.
- **Custom path (advanced)** — optionally enter a specific sysfs `online` file for hardware not correctly identified by discovery.

Only paths under the power-supply sysfs hierarchy should be accepted. A selected path must resolve to a regular readable `online` attribute containing a supported value (`0` or `1`). The GUI does not write directly to the root-owned configuration. It requests a narrowly scoped privileged configuration update through the fixed-action helper, which validates the selection again before atomically updating the configuration. The monitor must validate the configured interface at startup and fail with a clear error if it is missing or unreadable; it must never silently treat a broken path as battery power.

Power-source and lid protection are independently configurable. The monitor must not require a valid power interface when power-source protection is disabled. When lid protection is disabled, it must neither poll lid state nor acquire the systemd lid-switch inhibitor, allowing the desktop to apply its normal lid policy. Runtime status must distinguish **Disabled** from **Disarmed** (enabled but not yet armed) and **Unavailable** (enabled but no lid interface exists).

Changing the monitored source while protection is running needs explicit, predictable behavior. The preferred implementation is to validate and stage the new value, then restart the monitor service so its initial armed/disarmed state is derived from the newly selected source. The UI should explain that changing sources can change whether the AC-disconnect trigger is armed.

## Security model

- The monitor and privileged helper are installed root-owned and are not writable by ordinary users.
- The tray and CLI run as the logged-in user.
- No GUI process runs as root.
- Privileged operations are limited to a fixed list of Power Guard systemd actions and a separately validated configuration-update operation.
- The service is **not enabled or started during package installation**. The user must explicitly enable protection.
- Do not use shell evaluation of GUI-provided strings or expose arbitrary systemctl invocation.

## Desktop integration

A StatusNotifierItem/AppIndicator is the preferred cross-desktop tray protocol. KDE Plasma, XFCE, Cinnamon, MATE, and compatible panels can host tray items. GNOME may require an AppIndicator extension. Window managers and panels without a tray host cannot display a tray icon; CLI access remains available. The package installs a system-wide application-menu entry using the shared Power Guard SVG icon. The user can hide or restore the entry through Settings; no icon is placed directly on the desktop.

The first packaged release should target Ubuntu/Debian. RPM and Arch packaging follow once installation, upgrade, removal, and service lifecycle behavior have been tested.

## Compatibility and migration

The original `ac-disconnect-shutdown.sh` remains in the repository unchanged as the known-working standalone version. The new monitor is developed separately under `src/monitor/`. Migration from the old `ac-disconnect-shutdown.service` must be explicit and must not silently enable or disable either service.
