# ICS2025 — NEMU + AbstractMachine

NJU "Introduction to Computer Systems" programming assignment (PA).
Guide: https://nju-projectn.github.io/ics-pa-gitbook/ics2025/

## Project structure

```
.
├── nemu/               # NEMU emulator (main student project)
│   ├── src/nemu-main.c # entrypoint
│   ├── src/{cpu,device,engine,isa,memory,monitor,utils}/
│   ├── include/        # shared headers (common.h, macro.h, debug.h, ...)
│   ├── Kconfig         # build configuration tree
│   ├── configs/        # defconfig presets (riscv64-am_defconfig, etc.)
│   ├── scripts/{config,native,build}.mk
│   └── tools/{kconfig,qemu-diff,spike-diff,kvm-diff,...}/
├── abstract-machine/   # hardware abstraction layer
│   ├── am/             # core runtime — per-ISA + per-platform source
│   ├── klib/           # minimal libc subset (runs on AM target)
│   └── scripts/        # per-arch mk files (e.g. riscv64-nemu.mk)
├── fceux-am/           # NES emulator ported to AM (untracked)
├── init.sh             # clones subprojects from NJU-ProjectN GitHub org
├── flake.nix           # Nix FHS devshell for NixOS
└── Makefile            # root: git_commit helper + submit target
```

Not yet cloned: `nanos-lite`, `navy-apps`, `am-kernels`. Use `bash init.sh <name>`.

## Build

### Environment variables
```
NEMU_HOME=$PWD/nemu
AM_HOME=$PWD/abstract-machine
NAVY_HOME=$PWD/navy-apps    # when cloned
```

### NEMU (native ELF, main build)
```bash
# 1. Configure (one time)
make -C nemu riscv64-am_defconfig   # or riscv32/mips32
#    or interactively:
make -C nemu menuconfig

# 2. Build
make -C nemu -j$(nproc)

# 3. Run
make -C nemu run IMG=<path-to-elf>
#    or directly:
./nemu/build/riscv64-nemu-interpreter [--log=file] [--diff=ref.so] <image>
```

**Key gotcha**: After changing `.config` (via menuconfig or defconfig), run
`make clean` before rebuilding. Config is read-only after compilation starts;
stale objects use the old config.

**Key build args** (`ARGS` env):
- `--log=<file>` — trace log output
- `--diff=<ref.so>` — differential testing reference
- `--batch` — non-interactive mode
- `--port=<port>` — DiffTest socket port (default 1234)

#### Build targets in nemu/Makefile
| Target | What it does |
|---|---|
| `menuconfig` | Interactive config via kconfig |
| `<arch>_defconfig` | Load preset from configs/ (e.g. `riscv64-am_defconfig`) |
| `run` | Build + execute with git_commit |
| `gdb` | Build + launch under gdb |
| `clean` | Remove build/ |
| `distclean` | clean + remove .config + generated files |
| `clean-all` | distclean + clean all tools |

### Abstract Machine (bare-metal/lib)
```bash
make ARCH=riscv64-nemu    # produces build/<name>-riscv64-nemu.elf + .bin
make ARCH=riscv64-nemu archive   # produces build/<name>-riscv64-nemu.a
```

Valid ARCH values (from `scripts/*.mk`): `riscv32-nemu`, `riscv64-nemu`,
`mips32-nemu`, `x86_64-qemu`, `x86-nemu`, `x86-qemu`, `native`, `spike`,
`loongarch32r-nemu`, `minirv-nemu`, `minirv-npc`, `riscv32e-nemu`,
`riscv32e-npc`, `minirv-logisim`.

### NixOS (FHS devshell)
```bash
nix develop .#    # enters FHS chroot with all deps + env vars set
```
Automatically symlinks `riscv64-unknown-linux-gnu-*` → `riscv64-linux-gnu-*`
in `/usr/local/bin` to match AM's hardcoded `CROSS_COMPILE` prefix.

## Kconfig build config

NEMU uses a Kconfig-based system (borrowed from Linux). Conditional compilation
uses `CONFIG_*` macros via `#include <generated/autoconf.h>`.

Key config options:
- **ISA**: x86, mips32, riscv (32/64), loongarch32r → defines `CONFIG_ISA`,
  `__GUEST_ISA__`, word_t width
- **RV64 / RVE**: sub-options only visible when ISA=riscv (from `src/isa/riscv32/Kconfig`)
- **Engine**: interpreter → `CONFIG_ENGINE`
- **Target**: native ELF (`CONFIG_TARGET_NATIVE_ELF`, default), shared object
  (`CONFIG_TARGET_SHARE`), AM (`CONFIG_TARGET_AM`)
- **CONFIG_MBASE** / **CONFIG_MSIZE**: physical memory base + size (default: 0x80000000, 128MB)
- **CONFIG_DEVICE**: enable/disable all device emulation
- **CONFIG_TRACE/ITRACE**: instruction tracing & log output
- **CONFIG_DIFFTEST**: differential testing
- **CONFIG_CC_LTO**, **CONFIG_CC_DEBUG**, **CONFIG_CC_ASAN**: compiler options
- **CONFIG_RT_CHECK**: runtime bounds checking on register indices

Cross-check `CONFIG_*` values in `nemu/include/config/auto.conf` after config.

## Source build system

NEMU uses `filelist.mk` files (not manual SRCS lists):
```makefile
SRCS-y += src/nemu-main.c
DIRS-y += src/cpu src/monitor src/utils
DIRS-$(CONFIG_MODE_SYSTEM) += src/memory
DIRS-BLACKLIST-$(CONFIG_TARGET_AM) += src/monitor/sdb
```
Add new .c files by adding to an existing `filelist.mk` or adding the directory
to `DIRS-y`. The engine directory is resolved dynamically via `$(ENGINE)`.

## Program structure

### Execution flow (native ELF target)
```
main()                          # src/nemu-main.c
  -> init_monitor(argc, argv)  # src/monitor/monitor.c
       -> parse_args()         # --batch, --log, --diff, --port
       -> init_rand()
       -> init_log()
       -> init_mem()
       -> init_device()        # ifdef CONFIG_DEVICE
       -> init_isa()
       -> load_img()
       -> init_difftest()
       -> init_sdb()           # debugger REPL (blacklisted for CONFIG_TARGET_AM)
       -> init_disasm()        # ifdef CONFIG_ITRACE (uses capstone)
       -> welcome()            # prints logo, then assert(0) — "remove me" exercise!
  -> engine_start()            # src/engine/interpreter/init.c
       -> sdb_mainloop()       # REPL; --batch mode calls cpu_exec(-1)
```

### Execution flow (AM target)
```
main()
  -> am_init_monitor()          # simplified: no args, no SDB, no difftest
  -> engine_start()
       -> cpu_exec(-1)          # runs forever until nemu_trap
```

### CPU execution loop
```
cpu_exec(n)
  -> execute(n)
       -> exec_once(&s, cpu.pc)
            -> s->isa.inst = inst_fetch(&s->snpc, 4)  # in isa_exec_once
            -> decode_exec(s)                          # INSTPAT matching
                 -> R(rd) = ..., Mw(...), etc.
            -> cpu.pc = s->dnpc
       -> trace_and_difftest(&s, cpu.pc)
```

### nemu_trap (program termination)
Each ISA defines a trap instruction that calls `NEMUTRAP(pc, code)`:
- **riscv**: `ebreak` with exit code in `a0`
- **x86**: `int3` with exit code in `eax`
- **mips32**: `sdbbp` with exit code in `v0`
- **loongarch32r**: `break 0` with exit code in `a0`

The AM header `nemu.h` provides the `nemu_trap(code)` macro that emits the
correct instruction for each ISA. The AM boot sequence is:
```
start.S -> _trm_init() -> main(mainargs) -> halt(code) -> nemu_trap(code)
```

### ISAs share source via Kconfig include
The riscv64 directory has its own Kconfig (`src/isa/riscv64/Kconfig`) sourced
conditionally from the top-level Kconfig:
```kconfig
if ISA_riscv
source "src/isa/riscv32/Kconfig"   # yes, riscv32 — both 32 and 64 share it
endif
```
This means **both riscv32 and riscv64** use the same Kconfig file, with the
`RV64` option distinguishing them.

## Code conventions

### Instruction decoding: `INSTPAT` pattern matching

Defined in `include/cpu/decode.h`. Used in `src/isa/<isa>/inst.c`:
```c
INSTPAT_START(name);
INSTPAT("??????? ????? ????? ??? ????? 01101 11", auipc, U, R(rd) = pc + imm);
INSTPAT("??????? ????? ????? 000 ????? 00100 11", addi,  I, R(rd) = src1 + imm);
INSTPAT_END(name);
```
Pattern: binary string with `0`, `1`, `?` (wildcard). The `INSTPAT_INST(s)` and
`INSTPAT_MATCH(s, ...)` macros handle instruction fetch and operand decode.

**RISCV-specific decode pattern** (from `src/isa/riscv64/inst.c`):
The `decode_operand()` function resolves `rd`, `src1`, `src2`, `imm` based on
type (`TYPE_I`, `TYPE_U`, `TYPE_S`). Type `TYPE_N` means no operand decoding.
Each INSTPAT entry specifies the type as the 3rd argument.

### Preprocessor metaprogramming (`include/macro.h`)
- `MUXDEF(macro, X, Y)` — X if macro defined, Y otherwise
- `IFDEF(macro, ...)` / `IFNDEF(macro, ...)` — conditional code inclusion
- `BITS(x, hi, lo)`, `SEXT(x, len)` — bit extraction & sign extension
- `isdef(macro)` — runtime check if macro is defined (uses strcmp)
- `concat(x, y)` — token pasting
- `io_read(reg)` / `io_write(reg, ...)` — AM IOE convenience wrappers

### Debugging macros (`include/debug.h`)
```c
Log("format", ...);      // blue [file:line func] message to stderr+log
Assert(cond, ...);       // abort with register dump if cond false
panic("...");            // unconditional Assert(0, ...)
TODO();                  // panic("please implement me") — canonical marker
```

### Key types and type resolution
- `word_t` = `MUXDEF(CONFIG_ISA64, uint64_t, uint32_t)`
- `vaddr_t` = `word_t`
- `paddr_t` = `MUXDEF(PMEM64, uint64_t, uint32_t)` where PMEM64 is true when
  `CONFIG_MBASE + CONFIG_MSIZE > 0x100000000ul`
- `FMT_WORD` / `FMT_PADDR` — printf format strings for the above
- `#include <isa-def.h>` resolves to `src/isa/<isa>/include/isa-def.h` at build
  time via `-I` flags
- `CPU_state` and `ISADecodeInfo` are typedef'd via `concat(__GUEST_ISA__, _*)`
- `R(0)` (x0/$zero) is reset to 0 after every instruction in decode_exec

### C/CFLAGS
- C: `-std=gnu11`, C++: `-std=c++17`
- `-Wall -Werror` enforced
- Compiler: gcc by default, clang selectable via menuconfig (not for AM target)

### Two build paths
```c
#ifdef CONFIG_TARGET_AM
  // Uses klib instead of libc, no readline/getopt, no SDB, no difftest
  #include <klib.h>
#else
  // Native ELF with full debugger, readline, getopt
  #include <assert.h>  // glibc
  #include <stdlib.h>
#endif
```

## AM device memory map (from `am/src/platform/nemu/include/nemu.h`)

```
DEVICE_BASE = 0xa0000000  (0x0 for x86-nemu)
MMIO_BASE   = 0xa0000000

SERIAL_PORT     = DEVICE_BASE + 0x3f8
KBD_ADDR        = DEVICE_BASE + 0x060
RTC_ADDR        = DEVICE_BASE + 0x048
VGACTL_ADDR     = DEVICE_BASE + 0x100
AUDIO_ADDR      = DEVICE_BASE + 0x200
DISK_ADDR       = DEVICE_BASE + 0x300
FB_ADDR         = MMIO_BASE   + 0x1000000
AUDIO_SBUF_ADDR = MMIO_BASE   + 0x1200000
```

## Abstract Machine

### Execution modes (`am.h`)
- **TRM** — Turing Machine (heap, putch, halt)
- **IOE** — I/O devices (ioe_init, ioe_read/write)
- **CTE** — Context handling (cte_init, yield, iset)
- **VME** — Virtual memory (protect, map, ucontext)
- **MPE** — Multi-processing (mpe_init, cpu_count, atomic_xchg)

### klib (kernel lib)
When `CONFIG_TARGET_AM`, klib provides minimal `memset`/`memcpy`/`printf`/
`assert`/`malloc` etc. Native builds use glibc. Toggle via `#ifdef CONFIG_TARGET_AM`.

### Per-arch AM build
Each `scripts/<arch>.mk` includes an ISA makefile from `scripts/isa/` and a
platform makefile from `scripts/platform/`. Example for riscv64-nemu:
```
scripts/isa/riscv.mk       # CROSS_COMPILE, CFLAGS, LDFLAGS
scripts/platform/nemu.mk   # AM_SRCS, linker.ld, NEMUFLAGS, image rule
```
The `image` target runs objcopy to produce a `.bin` binary, then `insert-arg`
embeds `mainargs` into the binary. The `run` target invokes NEMU with the `.bin`.

## Git workflow

### Commits are made by the build system, not manually
The root `Makefile` defines a `git_commit` function auto-called by `make run`:
```makefile
STUID = 231220000          # ← must update these
STUNAME = 张三            # ← must update these
```
Commits use author `tracer-ics2025 <tracer@njuics.org>` with student info,
uname, and uptime in the message.

### .gitignore is inverted
```
*.*             # ignore everything
*               # ignore everything (including extensionless files)
!*/
!/nemu/*
!/abstract-machine/*
!/nexus-am/*
!/nanos-lite/*
!/navy-apps/*
!Makefile
!README.md
!.gitignore
!init.sh
!flake.nix
!flake.lock
!AGENTS.md
/fceux-am       # explicitly git-ignored
/am-kernels     # explicitly git-ignored
```
New files or directories **won't be tracked** unless explicitly added to
`.gitignore` with `!/path/to/file`. When initializing subprojects via `init.sh`,
they are either git-tracked (`.git` removed, committed to root repo) or
git-ignored (entry added to `.gitignore`). Projects `fceux-am` and `am-kernels`
are untracked.

### init.sh branches
- `NJU-ProjectN/nemu` → branch `ics2024`
- `NJU-ProjectN/abstract-machine` → branch `ics2024`
- `NJU-ProjectN/fceux-am` → branch `ics2021` (untracked)
- `NJU-ProjectN/am-kernels` → branch `ics2021` (untracked)
- `NJU-ProjectN/nanos-lite` → branch `ics2021`
- `NJU-ProjectN/navy-apps` → branch `ics2024`

## Testing & debugging

### Built-in SDB ("simple debugger")
- `help` — list commands
- `c` / `continue` — continue execution
- `si [N]` — execute N instructions stepwise
- `info r` — print registers
- `info w` — print watchpoints
- `x N EXPR` — scan N memory units at EXPR
- `p EXPR` — evaluate expression
- `w EXPR` — set watchpoint on EXPR
- `d N` — delete watchpoint N
- `q` / `quit` — exit NEMU

**Expression evaluator**: `src/monitor/sdb/expr.c` using recursive descent.
Supports hex/int numbers, registers ($0–$31, $pc, etc.), dereference (*),
unary/binary ops. Standalone test harness in `tools/gen-expr/`.

### Differential testing
Enabled via `CONFIG_DIFFTEST` in menuconfig. NEMU compares its register state
against a reference (QEMU / Spike / KVM) after each instruction. Significant
slowdown.

### Assert & panic
`Assert(cond, ...)` and `panic(...)` call `assert_fail_msg()` which dumps
register state + execution stats. This is the primary test failure mechanism.

### Tools
- `tools/gen-expr/` — standalone expression evaluator test harness
- `tools/qemu-diff/` — DiffTest reference (QEMU)
- `tools/spike-diff/` — DiffTest reference (Spike, RISC-V only)
- `tools/kvm-diff/` — DiffTest reference (KVM, x86 only)
- `tools/capstone/` — capstone disassembler (used by ITRACE)
- `tools/kconfig/` — Kconfig frontend (conf + mconf, built from source)
- `tools/fixdep/` — dependency post-processing for build.mk

### Common pitfalls
- `welcome()` in `src/monitor/monitor.c` calls `assert(0)` — you **must** remove
  this line (it's the "please remove me" exercise). NEMU will immediately crash
  at startup until you do.
- After `make menuconfig`, always `make clean` before rebuild if objects exist.
- `CONFIG_RT_CHECK` enables runtime checks on register indices (used by `gpr(idx)`).
  Disable for performance after debugging.
- `CONFIG_DEVICE` off means no keyboard, VGA, timer, serial, etc. — the AM `putch`
  will not work.
- The ISA `CONFIG_ISA` value is set from the Kconfig choice, but the effective
  build ISA also depends on `CONFIG_RV64` for riscv. Check `auto.conf` for the
  resolved string.
