# Technical Verification: ThreadX 6.5.2 POSIX Demo Compiled Against PX5 RTOS v5.0 Headers

**Source tested:** `C:\Projects\SCD-TX\demos\board_tx652_posix\demo_posix.c` (Run 4/4, 260 lines)  
**Target headers:** `px5_rtos_for_sifive_hifive1_iar_2023_03_15.zip` -> `source/*.h` (PX5 RTOS v5.0)  
**Compiler:** MSYS2 `riscv64-unknown-elf-gcc` 16.1.0 (`-O2 -Wall -Wextra -march=rv32imac_zicsr -mabi=ilp32`)

## Result Summary

- **~85% of the application compiled unchanged** against PX5's native POSIX headers: `pthread_create`, `pthread_join`, `pthread_self`, `pthread_equal`, `pthread_attr_init`, `pthread_mutex_*`, `pthread_cond_*`, `sem_init`/`post`/`wait`/`trywait`/`destroy`, `mq_send`/`receive`/`close`, `clock_gettime(CLOCK_REALTIME, ...)`, and `nanosleep()`.
- Fixing **5 small, concrete deltas** produced **`0 errors, 0 warnings`** and a clean `10,820 B` RV32 object file (`demo_posix_px5_adapted.o`).

## Exact 5 Portability Deltas Found

1. **Modular headers and standard C types:** ThreadX 6.5.2's `pthread.h` implicitly pulls in `semaphore.h`, `mqueue.h`, and ThreadX typedefs (`ULONG`, `UCHAR`, `UINT`). PX5 requires standard modular POSIX headers (`<semaphore.h>`, `<mqueue.h>`, `<fcntl.h>`) and `<stdint.h>` types.
2. **Thread stack & priority attributes:** ThreadX POSIX uses `pthread_attr_setstack(&attr, addr, sz)` and `pthread_attr_setschedparam(&attr, &sp)`. PX5 v5.0 uses `pthread_attr_setstackaddr()` + `pthread_attr_setstacksize()` and its `px5_pthread_attr_setpriority(&attr, prio)` extension (no `struct sched_param` in this 2023 v5.0 header).
3. **Fixed 4-argument `mq_open()` (non-variadic for MISRA C):** Standard POSIX allows 2-arg `mq_open("/scd_q", O_RDONLY)`; PX5 defines `px5_mq_open(name, op, mode, attr)` with 4 fixed arguments, so `mq_open("/scd_q", O_RDONLY, 0, NULL)` is required.
4. **Two POSIX calls absent in this v5.0 eval header:** `sem_getvalue()` and `mq_unlink()`.
5. **Startup & IAR-only eval binary:** ThreadX boots via `tx_application_define()` + `posix_initialize(pool)`; PX5 promotes `main()` directly to the first thread (`px5_pthread_start()`). The SiFive evaluation zip ships IAR-compiled objects (`px5.o` and `px5_binding.o` referencing `intrinsics.h`, `__iar_memset`, `__iar_memset_word`, and `CSTACK$$Base`), so linking and running on QEMU with GCC requires PX5's GCC RISC-V binding.

## Engineering Takeaway for SCD

Starting new modules on **standard POSIX** on top of Eclipse ThreadX 6.5.2 (using `<stdint.h>`, explicit `<semaphore.h>`/`<mqueue.h>`/`<fcntl.h>`, 4-arg `mq_open`, and a 5-line thread-creation helper) creates a practical, compiler-verified portability bridge to PX5 RTOS or embedded Linux without rewriting core application logic.
