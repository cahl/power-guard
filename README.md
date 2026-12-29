# Power Guard

**Linux AC-disconnect and laptop-lid shutdown protection.**

Power Guard is a tray-first Linux application built around an independent systemd monitor. It can shut down a laptop when a selected external power input remains disconnected beyond a configurable grace period, or when the lid transitions from open to closed.

The four-state tray indicator reflects the monitor's actual runtime trigger states: green when power-source and lid protection are both armed, yellow when exactly one trigger is armed, red when neither trigger is armed, and grey when the service or runtime status is unavailable. An enabled protection is not necessarily armed; for example, power-source protection remains disarmed when the laptop boots without external power. Review the configuration and test the selected power source on your hardware before enabling protection.

## Features

- Monitor the generic aggregated AC power interface or select an individual power-supply endpoint under `/sys/class/power_supply/`.
- Configure an AC-disconnect grace period from 0 to 3600 seconds. Reconnecting the selected source cancels the countdown.
- Optionally show a large on-screen countdown window during an AC-disconnect grace period; this is disabled by default.
- Independently enable or disable power-source and lid-close protection in Settings.
- Shut down immediately on a subsequent lid open-to-closed transition when lid protection is enabled.
- Keep lid monitoring active while an AC countdown runs.
- Release the systemd lid-switch inhibitor when protection stops, restoring the desktop's normal lid handling.
- Qt 6 system-tray interface using the Power Guard shield, coloured green (both protections active), yellow (partial protection), red (stopped/disabled), or grey (unknown status).
- Tray menu shows service state, startup enablement, and each trigger state: Armed, Disarmed, Disabled, or Unavailable.
- Settings for independent power-source/lid protection, tray visibility, launch at login, application-menu entry, monitored source, grace period, and the optional countdown window.
- CLI commands for status, service control, logs, and diagnostics.
- System-journal audit entries for manual protection start/stop actions and changes to either protection setting.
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

The selected source is validated by the GUI, the privileged helper, and the monitor. Invalid or unreadable values are not silently interpreted as battery power. When power-source protection is disabled, the source is not required by the monitor. Changing the source, grace period, or either trigger setting restarts the monitor only if protection is currently running. Both triggers default to enabled for existing installations and upgrades.

## Installation

### Ubuntu 24.04 LTS and newer — APT repository

The signed APT repository is published at `https://power-guard.eth0.cloud/`. It supports Ubuntu 24.04 LTS and later Ubuntu releases, including interim releases. The repository becomes available after the one-time setup described in [docs/apt-repository.md](docs/apt-repository.md) has been completed.

Once the repository is live, install Power Guard with:

```bash
sudo install -d -m 0755 /usr/share/keyrings
curl -fsSL https://power-guard.eth0.cloud/public.key \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/power-guard-archive-keyring.gpg

sudo tee /etc/apt/sources.list.d/power-guard.sources >/dev/null <<'EOF'
Types: deb
URIs: https://power-guard.eth0.cloud/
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

### NixOS

Power Guard provides a Nix flake package and a NixOS module. Add
`power-guard.url = "github:cahl/power-guard/v0.1.18";` to your system flake inputs,
import `power-guard.nixosModules.default`, and enable the integration:

```nix
services.power-guard.enable = true;
```

Then rebuild your system with `sudo nixos-rebuild switch --flake .#your-host`.
This installs the GUI, CLI, PolicyKit integration, and systemd monitor without
starting protection automatically. Review the settings, then use
`sudo systemctl start power-guard.service` when ready. To opt in to automatic
startup after reviewing the configuration, also set
`services.power-guard.startAtBoot = true;`. Editable settings live under
`/var/lib/power-guard/` and survive rebuilds. See [docs/nixos.md](docs/nixos.md)
for complete flake configuration and details.

The exact asset filename is shown on the release page. Verify downloaded assets against the accompanying `SHA256SUMS` file before installing.

Installing a package alone deliberately does **not** enable or start protection. This prevents installation from unexpectedly changing shutdown behaviour. Review the selected power source and grace period in Settings, then explicitly start protection and enable it at boot if desired.

## First launch and tray behaviour

Start Power Guard from the application menu or run:

```bash
power-guard-gui
```

The package installs the branded Power Guard application icon and a system-wide application-menu entry, so the GUI is available from the desktop launcher immediately after installation. The **Create an application-menu entry** setting can hide or restore that packaged entry for the current user. The application also creates a per-user launch-at-login entry by default on first launch; this can be changed in **Settings**. No desktop shortcut is created. The tray application and system protection service are independent: quitting the GUI does not stop monitoring.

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
- Disable either trigger independently in Settings; disabled triggers are reported as **Disabled**, while enabled-but-not-currently-armed triggers remain **Disarmed**.
- The lid-switch inhibitor is acquired only while lid protection is enabled and a lid-state interface is available; disabling lid protection restores normal desktop lid handling even if power-source protection remains active.
- Boot with the lid closed: leave the lid trigger disarmed. A later open-to-closed transition triggers shutdown.
- If no ACPI lid state interface exists, lid monitoring is reported as unavailable while AC monitoring remains available.

The monitor runs as a root-owned systemd service. Its configuration directory and file must be root-owned and not group- or world-writable before the monitor sources the configuration. The GUI and CLI are unprivileged. Service actions and configuration updates pass through a narrowly scoped PolicyKit action and fixed-action helper.

Review the configured power source carefully. Monitoring the aggregated AC interface may treat any connected input as external power; selecting an individual port monitors that port rather than identifying a particular charger.

## Package formats and release process

The repository maintains packaging for:

- Debian/Ubuntu: `.deb` (architecture `all`)
- Fedora-compatible distributions: `.rpm` (noarch)
- Arch Linux: `.pkg.tar.zst` (architecture `any`)
- NixOS: Nix flake package and declarative NixOS module

Pull requests and pushes to `main` validate the RPM, Arch, and Nix flake builds alongside the existing Debian validation. The Nix workflow also evaluates the NixOS module. Pushing a version tag such as `v0.1.8` triggers the release workflow, which checks that the Debian, RPM, and Arch version metadata agree, builds all three packages, creates a source archive, generates SHA-256 checksums, and publishes a GitHub Release. When the APT repository is configured, the same workflow also publishes and signs the Debian package, then explicitly deploys the updated repository snapshot to GitHub Pages.

The APT repository data is maintained on the `gh-pages` branch of this repository. Only the generated package repository and landing page are served by GitHub Pages; the source code remains on `main`.

## Project structure

```text
power-guard/
├── .github/workflows/
│   ├── validate.yml
│   ├── packages.yml
│   ├── release.yml
│   ├── deploy-pages.yml
│   └── nix.yml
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
│   ├── legacy-install-guide.md
│   └── nixos.md
├── flake.nix
├── nix/
│   ├── module.nix
│   └── package.nix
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
