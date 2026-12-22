# SCD Training Demos: ThreadX 5.7 vs. Eclipse ThreadX 6.5.2 on QEMU RISC-V (GCC)

Four reproducible QEMU RISC-V demos built with MSYS2 UCRT64 GCC 16.1.0, CMake, and Ninja:

1. **ThreadX 5.7 (`RV32`, shared app)**: Express Logic ThreadX 5.7 (`G5.8.5.0` RISC-V port) running `common/demo_app.c` on `qemu-system-riscv32 -machine virt`.
2. **Eclipse ThreadX 6.5.2 (`RV32`, identical app)**: `v6.5.2.202603b_rel` running the exact same `common/demo_app.c` (0 version `#ifdef`s) on `qemu-system-riscv32 -machine virt`.
3. **Eclipse ThreadX 6.5.2 `RV64 + Hard-Float FPU` (6.5.2-only)**: 64-bit `rv64imafdc_zicsr / lp64d` proving `ALIGN_TYPE` 64-bit pointer safety and bit-exact IEEE-754 double-precision FPU context switches on `qemu-system-riscv64 -machine virt`.
4. **Eclipse ThreadX 6.5.2 `Bare-Metal POSIX` (6.5.2-only)**: `pthread_create`/`join`, `pthread_mutex` + `pthread_cond`, `sem_init`/`post`/`wait`, `mq_open`/`send`/`receive`, and `clock_gettime`/`nanosleep` running directly on ThreadX 6.5.2 with zero Linux on `qemu-system-riscv32 -machine virt`.

## Layout

- `common/demo_app.c`: Shared 7-check RTOS application (timer ticks, Preemption-Threshold, Mutex priority inheritance, message queue, counting semaphore, event flags, byte/block pools + periodic timer).
- `board_tx57/`: QEMU `virt` adapter and CMake build for `C:\Projects\SCD-TX\sources\tx57` (source tree stays untouched).
- `board_tx652/`: QEMU `virt` adapter and CMake build for `C:\Projects\SCD-TX\sources\tx652` (`risc-v32/gnu`).
- `board_tx652_rv64/`: 64-bit RV64 + FPU demo (`risc-v64/gnu`, `demo_rv64_fpu.c`).
- `board_tx652_posix/`: Bare-metal POSIX compatibility layer demo (`posix-threadx`, `demo_posix.c`).
- `cmake/riscv32_msys2.cmake`, `cmake/riscv64_msys2.cmake`: MSYS2 GCC 16.1 toolchain files.
- `diffs/tx57_vs_tx652_report.md`: Generated kernel source diff report (`diffs/generate_diff_report.py`).

## Quick Run (PowerShell)

```powershell
& C:\Projects\SCD-TX\demos\build_and_run.ps1
```

Pass `-Clean` for a full clean configure and build.

## Static Analysis (Parasoft C/C++test)

Every build exports a native Windows `compile_commands.json`:
- `C:\Projects\SCD-TX\demos\build\tx57\compile_commands.json`
- `C:\Projects\SCD-TX\demos\build\tx652\compile_commands.json`
- `C:\Projects\SCD-TX\demos\build\tx652_rv64\compile_commands.json`
- `C:\Projects\SCD-TX\demos\build\tx652_posix\compile_commands.json`
