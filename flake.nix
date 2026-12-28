{
  description = "hypr-access — compositor-level accessibility plugins for Hyprland";

  inputs = {
    # The nixpkgs revision Access OS's Nix stack pins. Its hyprland is
    # exactly 0.57.2, the version these plugins target; building
    # against anything else produces a .so the loader rejects.
    nixpkgs.url = "github:NixOS/nixpkgs/08188e72276848880a783b2a36619fe3766f3173";
  };

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
    in
    {
      packages.${system} = {
        default = self.packages.${system}.hypr-access-announcer;

        hypr-access-announcer = pkgs.hyprlandPlugins.mkHyprlandPlugin {
          pluginName = "hypr-access-announcer";
          version = "0.1.0";
          src = ./.;
          nativeBuildInputs = [ pkgs.cmake ];
          # speechd is speech-dispatcher: provides libspeechd for the
          # announcer's persistent-connection backend and spd-say for
          # the spawn backend. The build works without it too (the
          # CMake step treats libspeechd as optional), it is included
          # here so the Nix build exercises the full feature set.
          buildInputs = [ pkgs.speechd ];
          meta = {
            description = "Hyprland plugin that speaks window focus changes and workspace switches through speech-dispatcher";
            homepage = "https://github.com/Boo15mario/hypr-access";
            license = pkgs.lib.licenses.bsd3;
          };
        };
      };

      devShells.${system}.default = pkgs.mkShell {
        inputsFrom = [ self.packages.${system}.hypr-access-announcer ];
        packages = [ pkgs.cmake pkgs.pkg-config ];
      };
    };
}
