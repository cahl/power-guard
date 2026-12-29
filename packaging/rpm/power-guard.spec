Name:           power-guard
Version:        0.1.21
Release:        1%{?dist}
Summary:        AC disconnect and laptop lid shutdown protection

License:        NOASSERTION
URL:            https://github.com/cahl/power-guard
Source0:        %{name}-%{version}.tar.gz

BuildArch:      noarch
BuildRequires:  systemd-rpm-macros

Requires:       bash
Requires:       systemd
Requires:       polkit
Requires:       util-linux
Requires:       python3
Requires:       python3-pyqt6

%changelog
* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.21-1
- Improve visibility of the installed version in the Settings window.

%description
Power Guard monitors a configured Linux power-supply interface and laptop
lid state. It can shut down the system after a configurable AC disconnect
grace period or when the lid transitions from open to closed.

The tray application is an unprivileged Qt 6 client. The monitor runs as a
system service and privileged actions are mediated by PolicyKit.

%prep
%setup -q

%build
# Power Guard is an interpreted Python/ shell application; no compilation.

%install
install -Dpm 0755 src/monitor/power-guard-monitor \
    %{buildroot}%{_libexecdir}/power-guard/power-guard-monitor
install -Dpm 0755 src/privileged/systemctl-helper \
    %{buildroot}%{_libexecdir}/power-guard/systemctl-helper
install -Dpm 0755 src/cli/power-guard \
    %{buildroot}%{_bindir}/power-guard
install -Dpm 0755 src/gui/power-guard-gui \
    %{buildroot}%{_bindir}/power-guard-gui
install -Dpm 0644 config/power-guard.conf \
    %{buildroot}%{_sysconfdir}/power-guard/power-guard.conf
install -Dpm 0644 systemd/power-guard.service \
    %{buildroot}%{_unitdir}/power-guard.service
install -Dpm 0644 polkit/org.powerguard.policy \
    %{buildroot}%{_datadir}/polkit-1/actions/org.powerguard.policy
install -Dpm 0644 packaging/power-guard.desktop \
    %{buildroot}%{_datadir}/applications/power-guard.desktop
install -Dpm 0644 packaging/power-guard.svg \
    %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/power-guard.svg

%post
%systemd_post power-guard.service

%preun
%systemd_preun power-guard.service

%postun
%systemd_postun_with_restart power-guard.service

%files
%{_bindir}/power-guard
%{_bindir}/power-guard-gui
%{_libexecdir}/power-guard/power-guard-monitor
%{_libexecdir}/power-guard/systemctl-helper
%dir %{_sysconfdir}/power-guard
%config(noreplace) %{_sysconfdir}/power-guard/power-guard.conf
%{_unitdir}/power-guard.service
%{_datadir}/polkit-1/actions/org.powerguard.policy
%{_datadir}/applications/power-guard.desktop
%{_datadir}/icons/hicolor/scalable/apps/power-guard.svg

%changelog
* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.20-1
- Keep the installed version label visible at the top of the Settings window.

* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.19-1
- Display the installed Power Guard version in the Settings window.
- Detect Debian, RPM, and Arch package versions; use the Nix package version supplied by its wrapper.

* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.18-1
- Add a committed flake.lock so Nix can evaluate the flake from read-only GitHub sources.

* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.17-1
- Make application runtime paths configurable for NixOS.
- Use Nix wrappers for persistent configuration, helper, GUI, and runtime command paths.
- Retain conventional Linux paths as the default outside Nix.

* Tue Dec 29 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.16-1
- Add a Nix flake package for x86_64 and ARM64 Linux.
- Add a NixOS module with persistent configuration and explicit opt-in boot startup.
- Validate Nix package evaluation, module defaults, and package builds in CI.

* Sat Dec 26 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.15-1
- Fix tray GUI crash when protection is disabled and the monitor service is stopped.
- Read configured power-source and lid settings to show accurate inactive/disabled states.
- Add regression coverage for all configured trigger combinations.

* Thu Dec 24 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.14-1
- Add compact colour indicators to existing Linux tray-menu status rows.
- Show green, yellow, red, and grey dots for protection status.
- Preserve the existing QAction-based menu and runtime-derived P-shield state.

* Wed Dec 23 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.13-1
- Calculate the tray shield colour from actual runtime trigger states.
- Show yellow when exactly one trigger is armed, including boot without external power.
- Preserve green, red, and grey states for both armed, neither armed, and unavailable.

* Sun Dec 20 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.12-1
- Restore the known-working v0.1.8 Linux tray menu implementation.
- Revert experimental coloured tray-menu status rows and custom Qt context-menu handling.
- Keep rollback forward-versioned for safe package upgrades.

* Sun Dec 20 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.11-1
- Fix Linux tray status rows by displaying the Qt menu directly on tray-icon context activation.
- Avoid relying on native StatusNotifier export of custom widget actions.
- Preserve coloured status labels and existing P-shield icon behaviour.

* Sun Dec 20 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.10-1
- Fix blank Linux tray-menu protection status rows.
- Preserve semantic status colours and existing P-shield icon behaviour.
* Sun Dec 20 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.9-1
- Colour-code protection status text in the Linux tray menu.

* Wed Dec 09 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.8-1
- Add four-state tray status for full, partial, stopped, and unavailable protection states.
- Show yellow when exactly one protection is enabled.

* Tue Dec 08 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.7-1
- Make the AC-disconnect countdown an optional on-screen window.
- Disable the countdown window by default; require explicit user opt-in.
- Remove the unreliable tray-tooltip countdown mode.

* Tue Dec 08 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.6-1
- Add a configurable shutdown countdown for AC disconnect grace periods.
- Support an on-screen window, tray tooltip, or disabled display.
- Keep shutdown and cancellation decisions in the privileged system monitor.

* Sat Dec 05 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.5-1
- Add independent power-source and lid-close protection settings.
- Log changes to either protection setting in the system journal.
- Preserve enabled-by-default behaviour for upgrades.

* Sat Dec 05 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.4-1
- Use the branded shield as the status-coloured tray icon.
- Install the shared branded application icon.

* Sat Dec 05 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.3-1
- Install the application-menu launcher with the package.
- Preserve the per-user setting for hiding or restoring the menu entry.

* Sat Dec 05 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.2-1
- Prepare the first signed Ubuntu APT repository release.

* Sat Dec 05 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.1-1
- Fix version propagation into the Arch release container.
- Bump package metadata for the corrected first multi-distribution release.
