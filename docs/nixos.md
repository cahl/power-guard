
# NixOS installation

Power Guard provides a Nix flake package and a NixOS module. The package includes
the Qt tray application, CLI, root-owned monitor, fixed-action PolicyKit helper,
PolicyKit action, desktop launcher, and icon.

## Add the flake input

Add Power Guard to the inputs in your system flake:

~~~nix
{
  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    power-guard.url = "github:cahl/power-guard";
  };

  outputs = { nixpkgs, power-guard, ... }: {
    nixosConfigurations.my-host = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ./configuration.nix
        power-guard.nixosModules.default
        {
          services.power-guard.enable = true;
        }
      ];
    };
  };
}
~~~

Replace my-host and the system architecture with the values for your machine.
Then rebuild:

~~~bash
sudo nixos-rebuild switch --flake .#my-host
~~~

The module installs Power Guard into the system profile, registers its
PolicyKit action, creates its persistent configuration on first activation,
and enables the system service at boot. Enabling
services.power-guard.enable is an explicit choice to enable protection;
merely adding the flake input or building the package does not start the
monitor.

## First launch

Open **Power Guard** from your desktop application menu, or run:

~~~bash
power-guard-gui
~~~

Review the selected power-supply interface and grace period before starting
protection. The CLI is also available:

~~~bash
power-guard status
power-guard doctor
~~~

## Configuration and persistence

The NixOS module stores the editable system configuration at:

~~~text
/var/lib/power-guard/power-guard.conf
~~~

The default configuration is copied there only when the file does not already
exist. GUI changes therefore survive NixOS rebuilds and package upgrades. The
GUI and CLI remain unprivileged; configuration changes and service operations
go through the fixed-action helper and PolicyKit.

The service runs as root, independently of the desktop session. Quitting the
tray application does not stop monitoring.

Because the module is declarative, setting
services.power-guard.enable = true means NixOS will keep the service enabled
at boot. If you disable startup from the GUI or CLI, a later
nixos-rebuild switch will restore the declaratively configured enabled
state. To stop using the module-managed service, set the option to false
and rebuild.

## Package without the NixOS module

The flake also exports the package directly:

~~~nix
power-guard.packages.${system}.default
~~~

The NixOS module is recommended because it also provisions the persistent
configuration, PolicyKit integration, and systemd service. Installing only
the package does not configure or enable the service.

## License metadata

The repository currently has no declared software license. The Nix package is
therefore marked unfree rather than assuming redistribution or usage rights.
The flake's package set permits only the Power Guard package; it does not
change the unfree policy for other packages.
