{
  lib,
  stdenvNoCC,
  coreutils,
  gawk,
  gnused,
  systemd,
  util-linux,
  python3,
  qt6,
  makeWrapper,
  src,
}:

let
  pythonEnv = python3.withPackages (ps: [ ps.pyqt6 ]);
in
stdenvNoCC.mkDerivation {
  pname = "power-guard";
  version = "0.1.15";

  inherit src;

  nativeBuildInputs = [ qt6.wrapQtAppsHook makeWrapper ];
  dontWrapQtApps = true;
  buildInputs = [ pythonEnv qt6.qtbase ];

  dontBuild = true;

  postPatch = ''
    # Resolve conventional Linux filesystem paths explicitly for the Nix store.
    substituteInPlace src/monitor/power-guard-monitor \
      --replace-fail '/etc/power-guard/power-guard.conf' '/var/lib/power-guard/power-guard.conf' \
      --replace-fail '/usr/bin/logger' '${util-linux}/bin/logger' \
      --replace-fail '/usr/bin/chmod' '${coreutils}/bin/chmod' \
      --replace-fail '/usr/bin/mv' '${coreutils}/bin/mv' \
      --replace-fail '/usr/bin/stat' '${coreutils}/bin/stat' \
      --replace-fail '/usr/bin/systemd-inhibit' '${systemd}/bin/systemd-inhibit' \
      --replace-fail '/usr/bin/env' '${coreutils}/bin/env' \
      --replace-fail '/usr/bin/systemctl' '${systemd}/bin/systemctl'

    substituteInPlace src/privileged/systemctl-helper \
      --replace-fail '/etc/power-guard' '/var/lib/power-guard' \
      --replace-fail '/usr/bin/systemctl' '${systemd}/bin/systemctl' \
      --replace-fail '/usr/bin/stat' '${coreutils}/bin/stat' \
      --replace-fail '/usr/bin/mktemp' '${coreutils}/bin/mktemp' \
      --replace-fail '/usr/bin/rm' '${coreutils}/bin/rm' \
      --replace-fail '/usr/bin/awk' '${gawk}/bin/awk' \
      --replace-fail '/usr/bin/chown' '${coreutils}/bin/chown' \
      --replace-fail '/usr/bin/chmod' '${coreutils}/bin/chmod' \
      --replace-fail '/usr/bin/mv' '${coreutils}/bin/mv'

    substituteInPlace src/cli/power-guard \
      --replace-fail '/usr/libexec/power-guard/systemctl-helper' "$out/libexec/power-guard/systemctl-helper" \
      --replace-fail '/etc/power-guard/power-guard.conf' '/var/lib/power-guard/power-guard.conf' \
      --replace-fail '/usr/bin/sed' '${gnused}/bin/sed' \
      --replace-fail '/usr/bin/head' '${coreutils}/bin/head'

    substituteInPlace src/gui/power-guard-gui \
      --replace-fail '#!/usr/bin/python3' '#!${pythonEnv}/bin/python3' \
      --replace-fail '/etc/power-guard/power-guard.conf' '/var/lib/power-guard/power-guard.conf' \
      --replace-fail '/usr/libexec/power-guard/systemctl-helper' "$out/libexec/power-guard/systemctl-helper" \
      --replace-fail '/usr/bin/logger' '${util-linux}/bin/logger' \
      --replace-fail '/usr/bin/systemctl' '${systemd}/bin/systemctl' \
      --replace-fail '/usr/bin/journalctl' '${systemd}/bin/journalctl' \
      --replace-fail '/usr/bin/power-guard-gui' "$out/bin/power-guard-gui"

    substituteInPlace polkit/org.powerguard.policy \
      --replace-fail '/usr/libexec/power-guard/systemctl-helper' "$out/libexec/power-guard/systemctl-helper"

    substituteInPlace systemd/power-guard.service \
      --replace-fail '/usr/libexec/power-guard/power-guard-monitor' "$out/libexec/power-guard/power-guard-monitor" \
      --replace-fail 'After=multi-user.target' 'After=local-fs.target systemd-tmpfiles-setup.service'

    substituteInPlace packaging/power-guard.desktop \
      --replace-fail '/usr/bin/power-guard-gui' "$out/bin/power-guard-gui"
  '';

  postFixup = ''
    # Qt's hook skips non-ELF Python scripts, so wrap the GUI entry point explicitly.
    wrapQtApp "$out/bin/power-guard-gui"
  '';

  installPhase = ''
    runHook preInstall

    install -Dm755 src/monitor/power-guard-monitor \
      "$out/libexec/power-guard/power-guard-monitor"
    install -Dm755 src/privileged/systemctl-helper \
      "$out/libexec/power-guard/systemctl-helper"
    install -Dm755 src/cli/power-guard "$out/bin/power-guard"
    install -Dm755 src/gui/power-guard-gui "$out/bin/power-guard-gui"

    install -Dm644 config/power-guard.conf \
      "$out/share/power-guard/power-guard.conf"
    install -Dm644 systemd/power-guard.service \
      "$out/lib/systemd/system/power-guard.service"
    install -Dm644 polkit/org.powerguard.policy \
      "$out/share/polkit-1/actions/org.powerguard.policy"
    install -Dm644 packaging/power-guard.desktop \
      "$out/share/applications/power-guard.desktop"
    install -Dm644 packaging/power-guard.svg \
      "$out/share/icons/hicolor/scalable/apps/power-guard.svg"

    runHook postInstall
  '';

  doInstallCheck = true;
  installCheckPhase = ''
    runHook preInstallCheck

    test -x "$out/bin/power-guard"
    test -x "$out/bin/power-guard-gui"
    test -x "$out/libexec/power-guard/power-guard-monitor"
    test -x "$out/libexec/power-guard/systemctl-helper"
    test -f "$out/lib/systemd/system/power-guard.service"
    grep -Fq "$out/libexec/power-guard/power-guard-monitor" \
      "$out/lib/systemd/system/power-guard.service"
    test -f "$out/share/polkit-1/actions/org.powerguard.policy"
    test -f "$out/share/applications/power-guard.desktop"

    grep -Fq '/var/lib/power-guard/power-guard.conf' \
      "$out/libexec/power-guard/power-guard-monitor"
    grep -Fq "$out/libexec/power-guard/systemctl-helper" \
      "$out/share/polkit-1/actions/org.powerguard.policy"
    grep -Fq "$out/bin/power-guard-gui" \
      "$out/share/applications/power-guard.desktop"

    runHook postInstallCheck
  '';

  meta = {
    description = "Linux AC-disconnect and laptop-lid shutdown protection";
    homepage = "https://github.com/cahl/power-guard";
    # The upstream repository currently has no declared software license.
    license = lib.licenses.unfree;
    platforms = lib.platforms.linux;
    mainProgram = "power-guard-gui";
  };
}
