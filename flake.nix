{
  description = "ICS2025 / ysyx workbench development environment with FHS compatibility for NixOS";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { self, nixpkgs }:
    let
      # ──────────────────────────────────────────────────────────────────
      # System target — override if not x86_64-linux
      # ──────────────────────────────────────────────────────────────────
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};

      # ──────────────────────────────────────────────────────────────────
      # Common set of development packages
      # ──────────────────────────────────────────────────────────────────
      devPkgs = with pkgs; [
        # Core development tools
        gcc
        gnumake
        cmake
        gitFull
        gdb
        binutils
        patch
        diffutils
        file
        which

        # Libraries needed by NEMU
        #   - readline: debugger REPL
        #   - ncurses (+dev): menuconfig (kconfig mconf dialog)
        #   - SDL2 / SDL2_image: VGA / audio device emulation
        #   - zlib: snapshot / save states
        readline
        readline.dev     # headers — readline.out no longer bundles include/
        ncurses
        ncurses.dev
        SDL2
        SDL2.dev       # headers and sdl2-config for native AM builds
        SDL2_image
        zlib

        # Build system tools
        #   - flex / bison: kconfig lexer & parser generation
        #   - pkg-config: library discovery
        #   - dtc: device-tree-compiler (spike-diff, device tree support)
        flex
        bison
        pkg-config
        python3
        dtc

        # Utilities
        curl
        wget
        vim
        gawk

        # ysyx NPC — Verilator RTL simulation (一生一芯)
        verilator
        ccache

        # RISC-V cross toolchain for abstract-machine bare-metal targets.
        #
        # We use the *embedded* (newlib / bare-metal) variant because AM
        # programs run directly on the emulated CPU without an OS.  The
        # Linux-gnu toolchain (pkgsCross.riscv64) lacks 32‑bit multilib
        # headers (gnu/stubs-ilp32.h is missing), which breaks riscv32
        # builds.  The embedded toolchain with newlib avoids glibc’s
        # multi-arch stubs entirely and supports both rv32 and rv64 out
        # of the box.
        #
        # nixpkgs provides the compiler as riscv64-none-elf-*,
        # while AM's riscv.mk hardcodes CROSS_COMPILE = riscv64-linux-gnu-.
        # We bridge this naming gap in the profile (symlinks in /usr/local/bin).
        pkgsCross.riscv64-embedded.buildPackages.gcc
        pkgsCross.riscv64-embedded.buildPackages.binutils
      ];

      # ──────────────────────────────────────────────────────────────────
      # Shell profile — sourced inside the FHS chroot via /etc/profile
      # All paths are resolved at runtime ($PWD, dirname, etc.) so the
      # flake is relocatable and portable across machines.
      # ──────────────────────────────────────────────────────────────────
      shellProfile = ''
        # ------------------------------------------------------------------
        # Environment variables for ICS2025 / ysyx subprojects
        #
        # NEMU_HOME and AM_HOME are subdirectories of the project root
        # (the directory containing flake.nix).  Set them beforehand if you
        # need a different layout.
        #
        # NPC_HOME  defaults to ../ysyx-workbench/npc relative to the
        # project root, which is the convention for "一生一芯".
        # ------------------------------------------------------------------

        export NEMU_HOME="''${NEMU_HOME:-$PWD/nemu}"
        export AM_HOME="''${AM_HOME:-$PWD/abstract-machine}"

        _npc_default="$(dirname "$PWD")/ysyx-workbench/npc"
        export NPC_HOME="''${NPC_HOME:-$_npc_default}"
        unset _npc_default

        # ------------------------------------------------------------------
        # RISC-V cross-compiler naming bridge
        #
        # abstract-machine's scripts/isa/riscv.mk hardcodes:
        #   CROSS_COMPILE := riscv64-linux-gnu-
        #
        # nixpkgs' bare-metal RISC-V cross-compiler uses the triplet:
        #   riscv64-none-elf-
        #
        # We create symlinks in /usr/local/bin so that AM's hardcoded
        # prefix finds the actual toolchain binaries.
        # ------------------------------------------------------------------
        if command -v riscv64-none-elf-gcc &>/dev/null; then
          # Try /usr/local/bin first; fall back to ~/.local/bin if FHS chroot
          # mounts /usr/local read-only.
          if mkdir -p /usr/local/bin 2>/dev/null; then
            _bindir="/usr/local/bin"
          elif mkdir -p "$HOME/.local/bin" 2>/dev/null; then
            _bindir="$HOME/.local/bin"
            # Ensure it is on PATH for the rest of the session
            export PATH="$_bindir:$PATH"
          fi
          if [ -n "$_bindir" ]; then
            for _cmd in gcc g++ ld ar objdump objcopy readelf; do
              _target="$_bindir/riscv64-linux-gnu-$_cmd"
              if [ ! -e "$_target" ]; then
                ln -sf "$(command -v riscv64-none-elf-$_cmd)" "$_target" 2>/dev/null || true
              fi
            done
          fi
          unset _bindir _cmd _target
        fi
      '';

      # FHS environment derivation (used as a package / nix run target)
      fhsEnv = pkgs.buildFHSEnv {
        name = "ysyx-ics2025";
        targetPkgs = _: devPkgs;
        profile = shellProfile;
        # sdl2-compat's sdl2-config script hardcodes -I/SDL2.
        # This symlink makes /SDL2 resolve to the actual headers.
        extraBwrapArgs = [ "--symlink" "usr/include/SDL2" "/SDL2" ];
      };
    in
    {
      # nix develop .#
      #   Enters the FHS development shell with all tools in PATH,
      #   the three env vars set, and RISC-V cross-compiler wired up.
      devShells.${system}.default = fhsEnv.env;

      # nix run .#
      #   Runs a shell inside the FHS chroot directly (useful for
      #   scripts that expect standard FHS paths like /usr/bin/gcc).
      packages.${system}.default = fhsEnv;
    };
}
