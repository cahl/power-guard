{
  description = "Power Guard Linux package and NixOS module";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = nixpkgs.lib.genAttrs systems;
    in
    {
      packages = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system; };
          powerGuard = pkgs.callPackage ./nix/package.nix {
            src = self;
          };
        in
        {
          default = powerGuard;
          power-guard = powerGuard;
        });

      nixosModules.default = { config, lib, pkgs, ... }:
        import ./nix/module.nix {
          inherit config lib pkgs;
          package = self.packages.\${pkgs.system}.default;
        };
    };
}
