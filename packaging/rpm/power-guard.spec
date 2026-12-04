Name:           power-guard
Version:        0.1.0
Release:        6%{?dist}
Summary:        AC disconnect and laptop lid shutdown protection

License:        GPL-3.0-or-later
URL:            https://github.com/cahl/power-guard
Source0:        %{name}-%{version}.tar.gz

BuildArch:      noarch
BuildRequires:  systemd-rpm-macros

Requires:       bash
Requires:       systemd
Requires:       polkit
Requires:       util-linux
Requires:       python3
Requires:       python3-qt6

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

%changelog
* Fri Dec 04 2026 Power Guard contributors <cahl@users.noreply.github.com> - 0.1.0-6
- Retry tray initialization while the desktop notification-area host starts.
- Add validated multi-distribution packaging foundation.
