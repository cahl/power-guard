{ config, lib, pkgs, package, ... }:

let
  inherit (lib) mkEnableOption mkIf mkOption types;
  cfg = config.services.power-guard;
in
{
  options.services.power-guard = {
    enable = mkEnableOption ''
      Power Guard AC-disconnect and laptop-lid shutdown protection.
      This installs the integration but leaves automatic startup disabled.
    '';

    startAtBoot = mkOption {
      type = types.bool;
      default = false;
      description = "Whether Power Guard protection should start automatically at boot. Review the selected power source and settings before enabling this option.";
    };

    package = mkOption {
      type = types.package;
      default = package;
      description = "The Power Guard package to install and run.";
    };
  };

  config = mkIf cfg.enable {
    environment.systemPackages = [ cfg.package ];

    security.polkit.enable = true;

    # Copy the default configuration only when it does not yet exist.
    # This preserves settings changed by the GUI across rebuilds/upgrades.
    systemd.tmpfiles.rules = [
      "d /var/lib/power-guard 0755 root root -"
      "C /var/lib/power-guard/power-guard.conf 0644 root root - ${cfg.package}/share/power-guard/power-guard.conf"
    ];

    systemd.services.power-guard = {
      description = "Power Guard AC and laptop lid protection";
      wantedBy = lib.optionals cfg.startAtBoot [ "multi-user.target" ];
      after = [ "local-fs.target" "systemd-tmpfiles-setup.service" ];
      path = with pkgs; [ coreutils gawk gnugrep systemd util-linux ];
      environment.POWER_GUARD_CONFIG = "/var/lib/power-guard/power-guard.conf";

      serviceConfig = {
        Type = "simple";
        ExecStart = "${cfg.package}/libexec/power-guard/power-guard-monitor";
        Restart = "on-failure";
        RestartSec = "2s";
        RuntimeDirectory = "power-guard";
        RuntimeDirectoryMode = "0755";
      };
    };
  };
}
