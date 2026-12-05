# Power Guard

**Linux AC-disconnect and laptop-lid shutdown protection.**

Power Guard is a tray-first Linux application built around an independent systemd monitor. It can shut down a laptop when a selected external power input remains disconnected beyond a configurable grace period, or when the lid transitions from open to closed.

Version **0.1.1** is the corrected first multi-distribution package release candidate. The earlier `v0.1.0` tag exposed a version-variable propagation bug in the Arch release container; this release candidate fixes that workflow issue. It remains an early release: the Debian package has been built and inspected in CI and the application has been exercised on the developer's Ubuntu laptop. RPM and Arch packages are built in distribution-native CI containers. Hardware and desktop integration can vary, so review the configuration before enabling protection.

## Features

- Monitor the generic aggregated AC power interface or select an individual power-supply endpoint under `/sys/class/power_supply/`.
- Configure an AC-disconnect grace period from 0 to 3600 seconds. Reconnecting the selected source cancels the countdown.
- Shut down immediately on a subsequent lid open-to-closed transition.
- Keep lid monitoring active while an AC countdown runs.
- Release the systemd lid-switch inhibitor when protection stops, restoring the desktop's normal lid handling.
- Qt 6 system-tray interface with green (active), red (stopped), and grey (unknown) status icons.
- Tray menu shows service state, startup enablement, and the live armed state of the power-source and lid triggers.
- Settings for tray visibility, launch at login, application-menu entry, monitored source, and grace period.
- CLI commands for status, service control, logs, and diagnostics.
- Privileged operations use a fixed-action helper and a dedicated PolicyKit action; the GUI and CLI run unprivileged.

The original working standalone script is retained at [ac-disconnect-shutdown.sh](ac-disconnect-shutdown.sh) as a reference and compatibility fallback. Its pre-refactor installation guide remains in [docs/legacy-install-guide.md](docs/legacy-install-guide.md).

## Power-source configuration

The default is the generic aggregated AC interface:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/AC/online"
```

The tray application's **Settings → Power source to monitor** selector discovers readable power-supply `online` attributes and lets the user choose the generic AC interface or an individual device/port. An advanced custom path is also supported, restricted to `/sys/class/power_supply/DEVICE/online`.

For example, one USB-C port interface observed on a ThinkPad X1 Carbon Gen 13 during development was:

```bash
POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
```

A power-supply endpoint identifies a port/interface, not the physical identity of the charger. A power bank connected to the monitored port also counts as connected power. The generic AC interface remains the default.

The selected source is validated by the GUI, the privileged helper, and the monitor. Invalid or unreadable values are not silently interpreted as battery power. Changing the source or grace period restarts the monitor only if protection is currently running.

## Installation

### Ubuntu 24.04 LTS and newer — APT repository

The signed APT repository is published at `https://cahl.github.io/power-guard/`. It supports Ubuntu 24.04 LTS and later Ubuntu releases, including interim releases. The repository becomes available after the one-time setup described in [docs/apt-repository.md](docs/apt-repository.md) has been completed.

Once the repository is live, install Power Guard with:

```bash
sudo install -d -m 0755 /usr/share/keyrings
curl -fsSL https://cahl.github.io/power-guard/public.key \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/power-guard-archive-keyring.gpg

sudo tee /etc/apt/sources.list.d/power-guard.sources >/dev/null <<'EOF'
Types: deb
URIs: https://cahl.github.io/power-guard/
Suites: stable
Components: main
Signed-By: /usr/share/keyrings/power-guard-archive-keyring.gpg
EOF

sudo apt update
sudo apt install power-guard
```

The package depends on `python3-pyqt6`, which Ubuntu provides in the `universe` component. Ensure `universe` is enabled. The repository's package is architecture-independent and is built on Ubuntu 24.04 to preserve compatibility with the minimum supported release.

See [docs/apt-repository.md](docs/apt-repository.md) for repository setup, signing, release automation, and removal instructions.

### Other Debian-based systems

Download the `.deb` package from the [GitHub Releases page](https://github.com/cahl/power-guard/releases) and install it with:

```bash
sudo apt install ./power-guard_*.deb
```

### Fedora

```bash
sudo dnf install ./power-guard-*.noarch.rpm
```

### Arch Linux

```bash
sudo pacman -U ./power-guard-*.pkg.tar.zst
```

The exact asset filename is shown on the release page. Verify downloaded assets against the accompanying `SHA256SUMS` file before installing.

Package installation deliberately does **not** enable or start protection. This prevents a package install from unexpectedly changing shutdown behaviour. Review the selected power source and grace period in Settings, then explicitly start protection and enable it at boot if desired.

## First launch and tray behaviour

Start Power Guard from the application menu or run:

```bash
power-guard-gui
```

The package installs a system-wide application-menu entry, so Power Guard is available from the desktop application launcher immediately after installation; no terminal launch is required. The **Create an application-menu entry** setting can hide or restore that packaged entry for the current user. The application also creates a per-user launch-at-login entry by default on first launch; this can be changed in **Settings**. No desktop shortcut is created. The tray application and system protection service are independent: quitting the GUI does not stop monitoring.

The tray uses Qt 6 `QSystemTrayIcon` and integrates with StatusNotifierItem-compatible panels and traditional system trays. KDE Plasma, XFCE, Cinnamon, and MATE commonly provide compatible hosts. GNOME may require an AppIndicator extension. If no tray host is available at login, the application waits and retries rather than displaying a startup error and exiting. CLI access remains available regardless of tray support.

## Command-line interface

```text
power-guard status
power-guard enable
power-guard disable
power-guard start
power-guard stop
power-guard restart
power-guard logs
power-guard doctor
```

- `enable` enables protection at boot but does not start it immediately.
- `disable` disables protection at boot and stops the service.
- `start` and `stop` control the service immediately.
- `stop` releases the lid-switch inhibitor so normal desktop lid handling resumes.
- `doctor` checks the configured power interface.

## Service behaviour and safety

- Boot with the selected source connected: arm the AC trigger.
- Boot with the selected source disconnected: leave the AC trigger disarmed; do not shut down.
- Connect the selected source while running on battery: arm the AC trigger.
- Disconnect an armed source: start the configured grace period.
- Reconnect before expiry: cancel the countdown.
- Keep the lid trigger independent of the AC countdown.
- Boot with the lid closed: leave the lid trigger disarmed. A later open-to-closed transition triggers shutdown.
- If no ACPI lid state interface exists, lid monitoring is reported as unavailable while AC monitoring remains available.

The monitor runs as a root-owned systemd service. Its configuration directory and file must be root-owned and not group- or world-writable before the monitor sources the configuration. The GUI and CLI are unprivileged. Service actions and configuration updates pass through a narrowly scoped PolicyKit action and fixed-action helper.

Review the configured power source carefully. Monitoring the aggregated AC interface may treat any connected input as external power; selecting an individual port monitors that port rather than identifying a particular charger.

## Package formats and release process

The repository maintains packaging for:

- Debian/Ubuntu: `.deb` (architecture `all`)
- Fedora-compatible distributions: `.rpm` (noarch)
- Arch Linux: `.pkg.tar.zst` (architecture `any`)

Pull requests and pushes to `main` validate the RPM and Arch package builds alongside the existing Debian validation. Pushing a version tag such as `v0.1.1` triggers the release workflow, which checks that the Debian, RPM, and Arch version metadata agree, builds all three packages, creates a source archive, generates SHA-256 checksums, and publishes a GitHub Release. When the APT repository is configured, the same workflow also publishes and signs the Debian package, then explicitly deploys the updated repository snapshot to GitHub Pages.

The APT repository data is maintained on the `gh-pages` branch of this repository. Only the generated package repository and landing page are served by GitHub Pages; the source code remains on `main`.

## Project structure

```text
power-guard/
├── .github/workflows/
│   ├── validate.yml
│   ├── packages.yml
│   ├── release.yml
│   └── deploy-pages.yml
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
│   ├── apt-repository.md
│   └── legacy-install-guide.md
├── packaging/
│   ├── apt/
│   │   ├── index.html
│   │   └── conf/
│   │       └── distributions
│   ├── arch/
│   │   ├── PKGBUILD
│   │   └── power-guard.install
│   └── rpm/
│       └── power-guard.spec
├── polkit/
│   └── org.powerguard.policy
├── src/
│   ├── cli/
│   ├── gui/
│   ├── monitor/
│   └── privileged/
├── systemd/
│   └── power-guard.service
└── tests/
```

See [docs/architecture.md](docs/architecture.md) for the architecture and security boundaries.
