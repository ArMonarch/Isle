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
        let
          isleBuildInputs = [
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

          isle = pkgs.clangStdenv.mkDerivation (finalAttrs: {
            pname = "islé";
            name = "isle-${finalAttrs.version}";
            version = "1.1";
            src = ./.;

            nativeBuildInputs = with pkgs; [
              meson
              ninja
              pkg-config
            ];

            buildInputs = isleBuildInputs;

            hardeningDisable = [ "fortify" ];

            env.LANG = "C.UTF-8";

            installPhase = ''
              runHook preInstall
              install -Dm755 libislé.so $out/lib/libislé.so
              runHook postInstall
            '';

            meta = {
              description = "Islé, a floating island-style title bar plugin for Hyprland";
              homepage = "https://github.com/ArMonarch/Isle";
              platforms = lib.platforms.linux;
            };
          });
        in
        {
          _module.args.pkgs = import inputs.nixpkgs {
            inherit system;
            overlays = [ inputs.hyprland.overlays.hyprland-packages ];
          };

          packages = {
            "islé" = isle;
            default = isle;
          };

          devShells.default = pkgs.mkShell.override { stdenv = pkgs.clangStdenv; } {
            packages = with pkgs; [
              meson
              ninja
              pkg-config
              clang-tools
            ];

            buildInputs = isleBuildInputs;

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
