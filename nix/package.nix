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
  version = "0.1.21";
  pythonEnv = python3.withPackages (ps: [ ps.pyqt6 ]);
in
stdenvNoCC.mkDerivation {
  pname = "power-guard";
  inherit version src;

  nativeBuildInputs = [ qt6.wrapQtAppsHook makeWrapper ];
  dontWrapQtApps = true;
  buildInputs = [ pythonEnv qt6.qtbase ];

  dontBuild = true;

  postPatch = ''
    # Only generated integration metadata needs absolute Nix store paths.
    substituteInPlace polkit/org.powerguard.policy \
      --replace-fail '/usr/libexec/power-guard/systemctl-helper' "$out/libexec/power-guard/systemctl-helper"

    substituteInPlace systemd/power-guard.service \
      --replace-fail '/usr/libexec/power-guard/power-guard-monitor' "$out/libexec/power-guard/power-guard-monitor" \
      --replace-fail 'After=multi-user.target' 'After=local-fs.target systemd-tmpfiles-setup.service'

    substituteInPlace packaging/power-guard.desktop \
      --replace-fail '/usr/bin/power-guard-gui' "$out/bin/power-guard-gui"
  '';

  postFixup = ''
    runtimePath=${lib.makeBinPath [ coreutils gawk gnused systemd util-linux ]}
    for program in \
      "$out/libexec/power-guard/power-guard-monitor" \
      "$out/libexec/power-guard/systemctl-helper" \
      "$out/bin/power-guard"; do
      wrapProgram "$program" \
        --set POWER_GUARD_CONFIG /var/lib/power-guard/power-guard.conf \
        --set POWER_GUARD_HELPER "$out/libexec/power-guard/systemctl-helper" \
        --prefix PATH : "$runtimePath"
    done

    # Qt's hook skips non-ELF Python scripts, so wrap the GUI entry point explicitly.
    wrapQtApp "$out/bin/power-guard-gui"
    wrapProgram "$out/bin/power-guard-gui" \
      --set POWER_GUARD_CONFIG /var/lib/power-guard/power-guard.conf \
      --set POWER_GUARD_HELPER "$out/libexec/power-guard/systemctl-helper" \
      --set POWER_GUARD_GUI_EXECUTABLE "$out/bin/power-guard-gui" \
      --set POWER_GUARD_VERSION "${version}" \
      --prefix PATH : "$runtimePath"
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

    grep -Fq 'POWER_GUARD_CONFIG' \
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
