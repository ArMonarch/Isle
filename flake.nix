{
  description = "Islé, a floating island-style title bar plugin for Hyprland";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixos-unstable";

    hyprland = {
      url = "github:hyprwm/Hyprland/v0.57.2";
      inputs.nixpkgs.follows = "nixpkgs";
    };

    systems.url = "github:nix-systems/default-linux";

    flake-parts = {
      url = "github:hercules-ci/flake-parts";
      inputs.nixpkgs-lib.follows = "nixpkgs";
    };
  };

  outputs =
    { flake-parts, ... }@inputs:
    flake-parts.lib.mkFlake { inherit inputs; } {
      systems = import inputs.systems;

      perSystem =
        {
          pkgs,
          lib,
          system,
          inputs',
          ...
        }:
        {
          _module.args.pkgs = import inputs.nixpkgs {
            inherit system;
            overlays = [ inputs.hyprland.overlays.hyprland-packages ];
          };

          devShells.default = pkgs.mkShell.override { stdenv = pkgs.clangStdenv; } {
            packages = with pkgs; [
              meson
              ninja
              pkg-config
              clang-tools
            ];

            buildInputs = [
              pkgs.hyprland
              pkgs.aquamarine
              pkgs.hyprcursor
              pkgs.hyprgraphics
              pkgs.hyprlang
              pkgs.hyprutils
              pkgs.wayland
              pkgs.libxkbcommon
              pkgs.libinput
              pkgs.xcbutilwm
              pkgs.xcbutilerrors
              pkgs.glslang
            ];

            hardeningDisable = [ "fortify" ];

            ISLE_HYPRLAND = "${inputs'.hyprland.packages.hyprland-debug}/bin/Hyprland";

            shellHook =
              let
                fish_prompt = ./nix/prompt.fish;
              in
              ''
                echo "Initialized Islé Development Environment"
                echo "  ├── hyprland headers ${pkgs.hyprland.version}"
                echo "  ├── $(c++ --version | head -n1)"
                echo "  ├── meson $(meson --version), ninja $(ninja --version)"
                echo "  └── $(clangd --version | head -n1)"

                case $- in
                  *i*) exec ${lib.getExe pkgs.fish} -C 'source ${fish_prompt}' ;;
                esac
              '';
          };

          formatter = pkgs.alejandra;
        };
    };
}
