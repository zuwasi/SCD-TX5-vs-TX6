# Instructor Demo Runbook: ThreadX 5.7 vs. Eclipse ThreadX 6.5.2 (QEMU RISC-V + GCC + Parasoft)

**Audience:** SCD embedded engineering team  
**Deck:** `C:\Projects\SCD-TX\SCD-TX5-vs-TX6.pptx` (run this after Slide 9, *What's Next*)  
**Working folder:** `C:\Projects\SCD-TX\demos`  
**Total live time:** ~29 minutes (~22 minutes without full-kernel Parasoft discussion)

---

## 0. Before Class (Pre-Flight Checklist - 5 min)

Run these checks on the presentation laptop before walking into the room:

1. **Verify Parasoft C/C++test Standard 2026.2** (tested green on this laptop):
   - Dry-run once before class: `.\run_parasoft.ps1 -Scope key` (~15 s, exits `0`, writes `reports\parasoft_tx57_key\report.html` and `reports\parasoft_tx652_key\report.html`).
   - Full-kernel baseline reports are already pre-generated in `reports\parasoft_tx57_kernel\report.html` and `reports\parasoft_tx652_kernel\report.html` (via `.\run_parasoft.ps1 -Scope kernel`, ~3 min).
2. **Pre-warm all 4 QEMU RISC-V demos and the deterministic benchmark** so on-stage rebuilds take ~1 second:
   ```powershell
   cd C:\Projects\SCD-TX\demos
   .\build_and_run.ps1
   .\run_benchmark.ps1
   ```
   Confirm all 4 demos print `PASSED` and the benchmark table prints `73.5x fewer instructions` with checksum `466868`.
3. **Pre-open Parasoft C/C++test Eclipse IDE** (with `tx652-demo` and Felt Fixinator ready):
   ```powershell
   .\open_eclipse_demo.ps1
   ```
   - Launches `C:\parasoft-standalone-2026_2\cpptest\cpptest.exe -data C:\Projects\SCD-TX\eclipse-workspace` (always use `cpptest.exe`, not `ide\eclipse\eclipse.exe`, so the **Parasoft** menu and C/C++test perspective load).
   - If you practiced Felt Fixinator earlier, run `C:\Projects\SCD-TX\eclipse-workspace\tx652-demo\reset_demo_app.bat` to restore the original 54-finding `src\demo_app.c`.
   - Start your local LLM server (`http://127.0.0.1:8080`) if demonstrating live AI remediation in Felt Fixinator.
4. **Open 4 tabs/windows side by side** (big font, 16-18 pt for projection):
   - **Window 1:** PowerShell terminal in `C:\Projects\SCD-TX\demos`
   - **Window 2:** VS Code / editor with `common\demo_app.c`, `common\bench_app.c`, and `diffs\tx57_vs_tx652_report.md` open
   - **Window 3:** Browser ready for Parasoft HTML reports (`reports\parasoft_tx57_key\report.html` and `reports\parasoft_tx652_key\report.html`)
   - **Window 4:** Parasoft C/C++test Eclipse IDE open on `C:\Projects\SCD-TX\eclipse-workspace` (`tx652-demo`)

---

## Act 1 - The Opening Proof: Same Application, Two Kernels (4 min)

**Goal:** Answer the hook question from Slide 1 (*"Can a ThreadX 5 application run unchanged on ThreadX 6.52?"*) with live execution on QEMU RISC-V.

### What to do

1. Show `C:\Projects\SCD-TX\demos\common\demo_app.c` in the editor (scroll briefly through lines 1-30 and `orchestrator_entry`):
   ```powershell
   Select-String -Path .\common\demo_app.c -Pattern '#if'
   ```
   *(Returns zero matches - proving literally 0 version `#ifdef`s.)*

2. Run the full 4-demo script (or just Runs 1 & 2 first):
   ```powershell
   .\build_and_run.ps1
   ```
   Point the room at **RUN 1/4 (ThreadX 5.7)** and **RUN 2/4 (Eclipse ThreadX 6.5.2)** plus the `riscv64-unknown-elf-size` table:
   - TX 5.7 (`G5.8.5.0`): `.text = 17,712 B` (linked kernel `_tx_*` = `13,496 B`), **7/7 PASS**, `OS ticks elapsed: 18`, `App timer callbacks: 9`
   - TX 6.5.2 (`v6.5.2.202603b`): `.text = 22,128 B` (linked kernel `_tx_*` = `14,548 B`, only **+1,052 B**; `size` shows +4.4 KB due to 4 KB linker page alignment `0x4000 -> 0x5000`), **7/7 PASS**, `OS ticks elapsed: 18`, `App timer callbacks: 9`

### What to say

> "Remember our opening question on Slide 1: can a ThreadX 5 application run unchanged on ThreadX 6.52? Here is the answer, not on a slide, but running live on QEMU RISC-V with GCC 16.
>
> This file - `common/demo_app.c` - has **zero `#ifdef`s**. It tests seven core RTOS behaviors: hardware CLINT timer ticks, **Preemption-Threshold** from Slide 7 (priority 8 with threshold 4 blocks priority 6 while letting priority 2 preempt), **Mutex priority inheritance** preventing priority inversion, a FIFO message queue, a counting semaphore, `TX_AND_CLEAR` event flags, and byte/block pools with a periodic timer.
>
> Look at Run 1 and Run 2: Express Logic ThreadX 5.7 and Eclipse ThreadX 6.5.2 execute the exact same C file on the exact same QEMU `riscv32 virt` hardware, with the exact same GCC compiler. Both pass 7 out of 7, tick for tick: 18 OS ticks, 9 timer callbacks.
>
> And notice the footprint: `size` looks 4.4 KB larger only because `.text` crossed a 4 KB linker page boundary (`0x4000` to `0x5000`). True linked kernel code grows by just **1,052 bytes** - which brings us straight to what actually changed under the hood."

---

## Act 2 - Under the Hood: Real Source Diffs, 5.7 vs. 6.5.2 (4 min)

**Goal:** Show SCD engineers concrete, line-level evidence that 6.5.2 kept the API intact while fixing real bugs and modernizing for 64-bit, MISRA, and modern RISC-V.

### What to do

1. Regenerate or open the diff report live:
   ```powershell
   python .\diffs\generate_diff_report.py
   ```
   Open `C:\Projects\SCD-TX\demos\diffs\tx57_vs_tx652_report.md` in your editor and walk through **the core diffs** (plus optional concurrency deep dives):

   - **Table in Section 1 (Headline Numbers):**
     - **91 / 91** public `tx_*` API services in `tx_api.h` -> **0 removed, 0 broken**.
     - **184 / 184** portable C kernel filenames preserved, plus **1 new file**: `tx_misra.c`.
     - **100 / 184** kernel `.c` files have real code changes (comments stripped).
   - **Diff A (`tx_thread_stack_analyze.c`):** Show the new `(stack_highest > stack_lowest)` overflow guard and multi-word fill probing (`TX_THREAD_STACK_ANALYZE_FILL_WORDS`).
   - **Diff B (`tx_byte_pool_search.c`):** Show `ULONG` casts replaced by `ALIGN_TYPE` (64-bit pointer safety) and `total_theoretical_available` (coalesced fragment fix).
   - **Diff C (`tx_mutex_get.c`):** Show the new `_tx_thread_preempt_disable != 0` guard returning `TX_NOT_AVAILABLE` before suspending.
   - **Diff E (Live RISC-V port gotcha we hit building this demo):** Open `board_tx57\CMakeLists.txt` lines 10-25 and show `0x80 -> 0x1880`.
   - **Diffs F & G (If asked *"are more bugs hiding in 5.7?"*):** Show Section 3.F (`tx_thread_wait_abort.c`: `ULONG suspension_sequence` ABA race fix + `TX_NULL` cleanup guard) and Section 3.G (`tx_thread_terminate.c`: `_tx_timer_system_deactivate()` moved inside `TX_DISABLE` + `_tx_thread_preempt_disable++` re-entrancy guard).

### What to say

> "If the API did not break, why upgrade from 5.7 to 6.5.2? Let's look at the actual diff between the two kernel trees on this laptop.
>
> First, the numbers: 91 out of 91 public `tx_*` APIs are untouched. Every single one of the 184 kernel `.c` filenames is still there, plus one brand-new file: `tx_misra.c`. Yet 100 of those 184 files received real engineering fixes.
>
> Look at three examples any embedded engineer immediately respects:
> 1. In `tx_thread_stack_analyze.c`, 5.7's binary search did not check `stack_highest > stack_lowest` - if a stack overflowed or a TCB corrupted, unsigned pointer subtraction could wrap and hang the caller. 6.5.2 guards that and probes multiple consecutive fill words instead of stopping on an unwritten hole.
> 2. In `tx_byte_pool_search.c`, 5.7 cast block headers to `ULONG` - fine on 32-bit, broken on 64-bit LP64 - and rejected allocations early before accounting for coalesced free fragments. 6.5.2 replaces those casts with `ALIGN_TYPE` and fixes the coalescing check.
> 3. In `tx_mutex_get.c`, 6.5.2 checks `_tx_thread_preempt_disable` before suspending and returns `TX_NOT_AVAILABLE` instead of corrupting scheduler state.
>
> And if anyone asks whether those are the only bugs in 5.7: look at Sections 3.F and 3.G in the diff report. 6.5.2 also closes a suspension-cleanup ABA race with `suspension_sequence` (`tx_thread_wait_abort.c`) and moves timer deactivation inside `TX_DISABLE` during thread termination (`tx_thread_terminate.c`). And we hit a RISC-V port difference **live** while porting 5.7 to QEMU `virt`: the 2017 Mi-V port in 5.7 only sets `mstatus.MPIE` (`0x80`) before `mret`, assuming an M-mode-only softcore. On modern M+S+U RISC-V cores like QEMU `virt` or Microchip PolarFire SoC, `mret` drops into U-mode and immediately faults unless `MPP=Machine` (`0x1880`) is set. ThreadX 6.5.2 ships compliant with the current RISC-V Privileged Spec out of the box - we had to patch 5.7's build-time copy just to boot it alongside 6.5.2."

---

## Act 3 - What SCD Gains on 6.5.2 #1: 64-Bit RV64 + Hardware FPU (3 min)

**Goal:** Connect the `ALIGN_TYPE` kernel diff directly to hardware: moving from 32-bit Mi-V to 64-bit PolarFire SoC with hardware double-precision FPU.

### What to do

1. Point to **RUN 3/4** in the `build_and_run.ps1` output (or run it standalone):
   ```powershell
   & "C:\msys64\ucrt64\bin\qemu-system-riscv64.exe" -display none -monitor none -serial stdio -smp 1 -bios none -m 128M -machine virt -kernel .\build\tx652_rv64\demo_tx652_rv64.elf
   ```
2. Highlight `board_tx652_rv64\demo_rv64_fpu.c` (specifically `run_fpu_workload`) and the live output:
   - `Pointer size (bytes): 8`, `ALIGN_TYPE size (bytes): 8`
   - `Hardware 64-bit FPU enabled (rv64imafdc / lp64d)`
   - `FPU context switches (A+B): 782` across 6 hardware CLINT timer ticks - **bit-exact** IEEE-754 double result!
   - Binary `.text` size: **17,908 bytes** for a full 64-bit RTOS + FPU image.

### What to say

> "Here is something ThreadX 5.7 simply cannot do. Run 3 is Eclipse ThreadX 6.5.2 compiled for **64-bit RISC-V (`rv64imafdc / lp64d`)** running on `qemu-system-riscv64`.
>
> Check 1 proves 8-byte pointers and 8-byte `ALIGN_TYPE` alignment in the byte pool - directly exercising the 64-bit refactoring we just saw in the diff.
>
> Check 3 launches two time-sliced threads that keep eight live IEEE-754 `double` accumulators in hardware FPU registers while being preempted by hardware timer ticks and yields - **782 concurrent FPU context switches**, bit-for-bit exact against a single-threaded reference. That is the exact upgrade path from 32-bit Mi-V softcores to 64-bit PolarFire SoC silicon, plus 6.5.2 adds `wfi` idle power saving, Execution Profile Kit hooks, and RISC-V Vector Extension (RVV) support."

---

## Act 4 - What SCD Gains on 6.5.2 #2: Bare-Metal POSIX Layer (3 min)

**Goal:** Deliver on Slide 8's promise of the MIT-licensed POSIX layer (no Linux, tiny footprint, tested on RISC-V32 in upstream CI).

### What to do

1. Point to **RUN 4/4** in the `build_and_run.ps1` output (or run it standalone):
   ```powershell
   & "C:\msys64\ucrt64\bin\qemu-system-riscv32.exe" -display none -monitor none -serial stdio -smp 1 -bios none -m 128M -machine virt -kernel .\build\tx652_posix\demo_tx652_posix.elf
   ```
2. Open `board_tx652_posix\demo_posix.c` briefly so the room sees standard `pthread_create`, `pthread_join`, `pthread_mutex_lock`, `pthread_cond_wait`/`signal`, `sem_init`/`post`/`wait`, `mq_open`/`send`/`receive`, and `clock_gettime`/`nanosleep`.
3. Point to `.text = 25,940 B` and `RESULT: ALL 5 POSIX CHECKS PASSED`.
4. **Optional Q&A link to Slide 26 (PX5 portability bridge):** Mention that we compile-checked `demo_posix.c` directly against PX5 v5.0 headers (`px5_rtos_for_sifive_hifive1_iar_2023_03_15.zip`) with GCC 16 (`-Wall -Wextra`): ~85% of the app compiled unchanged and reached `0 errors, 0 warnings` (10,820 B RV32 object) after 5 small deltas (modular headers/`<stdint.h>`, PX5 stack/priority setters, 4-arg `mq_open`, `sem_getvalue`/`mq_unlink`, and `main()` startup; full notes in `C:\Projects\SCD-TX\reviews\px5-posix-portability.md`).

### What to say

> "Now look at Run 4. Everything in `demo_posix.c` is standard POSIX: `pthread_create`, `pthread_join`, `pthread_mutex`, `pthread_cond_wait`, `sem_init`, `mq_open`, `clock_gettime`, `nanosleep`.
>
> There is **no Linux kernel here**. That entire binary - ThreadX 6.5.2 plus the POSIX compatibility layer plus the demo - is **25.9 KB of code**, running bare-metal on QEMU `riscv32`. And in 6.5.2, Eclipse ThreadX runs its own POSIX regression suite on QEMU RISC-V32 in CI.
>
> For SCD, that means you do not have to choose between RTOS determinism and hiring Linux-trained engineers or reusing POSIX C libraries - both sit cleanly on top of the same MIT-licensed kernel. Even better, we verified this exact file against PX5 RTOS v5.0 headers with GCC 16: roughly 85% compiled unchanged and hit zero warnings after five small call-site edits, so new POSIX modules written on 6.5.2 today stay portable to PX5 RTOS or Linux tomorrow. (And a FreeRTOS compatibility layer ships right beside it in the same repo.)"

---

## Act 5 - Deterministic RISC-V Benchmark: `rdinstret` & True Kernel Size (3 min)

**Goal:** Give skeptical embedded engineers exact, zero-jitter retired instruction counts (`minstret` CSR under QEMU `-icount shift=0`) for context switches, RTOS primitives, IEEE-754 `double` DSP math, and true linked kernel size.

### What to do

1. Run the deterministic benchmark across ThreadX 5.7 RV32, ThreadX 6.5.2 RV32, and ThreadX 6.5.2 RV64+FPU:
   ```powershell
   .\run_benchmark.ps1
   ```
2. Walk the room through the verified side-by-side table (also saved in `reports\benchmark_summary.md`):

   | Metric (QEMU `-icount shift=0`, `minstret` CSR, GCC 16 `-O2`) | TX 5.7 RV32 | TX 6.5.2 RV32 | TX 6.5.2 RV64 + FPU |
   | --- | ---: | ---: | ---: |
   | Cooperative context switch (`tx_thread_relinquish`, inst/switch) | 92 | 114 | 141 |
   | Preemptive round-trip (`tx_semaphore_put` wake, inst/2 switches) | 352 | 450 | 495 |
   | Mutex get + put, priority inheritance (inst/pair) | 132 | 226 | 228 |
   | Message queue send + receive, 4 words (inst/pair) | 133 | 184 | 187 |
   | IEEE-754 `double` IIR biquad DSP, 500 samples (total inst) | 653,879 | 653,879 | **8,896 (73.5x fewer)** |
   | IEEE-754 `double` IIR biquad DSP (inst/sample) | 1,307 | 1,307 | **17** |
   | True linked kernel code (`bench_*.elf`, bytes via `nm`) | 8,770 B | 9,294 B (+524 B) | 10,166 B |
   | True linked kernel code (`demo_*.elf`, bytes via `nm`) | 13,496 B | 14,548 B (+1,052 B) | n/a |
   | DSP checksum (`x1000`, bit-exact control) | 466868 | 466868 | 466868 |

### What to say

> "Never trust wall-clock milliseconds on an emulator - so we did not use them. Instead, `run_benchmark.ps1` runs one shared C file (`common/bench_app.c`, zero ThreadX version `#ifdef`s) under QEMU `-icount shift=0` and reads the RISC-V `minstret` retired instruction counter.
>
> First, check our control: the exact same pure-C `double` IIR biquad filter retires **literally 653,879 instructions on both 5.7 RV32 and 6.5.2 RV32** - zero instructions of jitter, and all three targets produce the exact same checksum `466868`.
>
> Now look at three numbers that matter for SCD:
> 1. **True kernel footprint:** Filtering out the 4 KB linker page boundary via `nm`, 6.5.2 adds just **+524 bytes** on the benchmark binary (`8,770` to `9,294 B`) and **+1,052 bytes** on the 7-check demo (`13,496` to `14,548 B`). Even full 64-bit RV64+FPU is only **10.2 KB** of kernel code.
> 2. **RTOS primitive cost:** Both kernels stay tight O(1) (~92 to 141 instructions per cooperative switch). Why does 6.5.2 RV32 execute 22 to 94 extra instructions per call? Because 5.7's `tx_port.h` inlined a 1-instruction `csrrci` macro for `TX_DISABLE`/`TX_RESTORE`, whereas 6.5.2 calls out-of-line `_tx_thread_interrupt_control()` - the exact same macro Parasoft will flag in Act 6 - plus added runtime safety guards.
> 3. **Real workload payoff:** Moving that 500-sample `double` sensor DSP loop from 5.7 RV32 soft-float to 6.5.2 RV64 + hardware FPU drops instruction count from **653,879 to 8,896 - 73.5x fewer instructions** (`1,307` down to `17` per sample) while adding only **27 instructions** per context switch to save and restore all 32 64-bit FPU registers."

---

## Act 6 - Static Verification with Parasoft C/C++test (5 min)

**Goal:** Fulfill Slide 4's promise (*"Parasoft C/C++test will be used to statically verify code on both kernel versions"*) using the native Windows `compile_commands.json` exported by CMake, and share both the fast live comparison and the verified full-kernel audit.

### What to do

1. Show that CMake already generated both compilation databases cleanly on Windows:
   ```powershell
   Get-Item .\build\tx57\compile_commands.json, .\build\tx652\compile_commands.json | Select-Object FullName, Length
   ```
2. Run Parasoft C/C++test Standard 2026.2 (`MISRA C 2025`, compiler `alteragcc_15-riscv32`) live on the 5 key files (~15 s) and open both HTML reports side by side:
   ```powershell
   .\run_parasoft.ps1 -Scope key -OpenReports
   ```
   *(Offline full-kernel scan of all 184/185 kernel `.c` files: `.\run_parasoft.ps1 -Scope kernel -OpenReports`, ~3 min.)*
3. Compare the verified live `-Scope key` summary AND the pre-run `-Scope kernel` (all 184/185 portable kernel files) breakdown:

   | Scope / Metric (`builtin://MISRA C 2025`, `alteragcc_15-riscv32`) | ThreadX 5.7 | ThreadX 6.5.2 | What Changed |
   | --- | ---: | ---: | --- |
   | **Live `-Scope key` (5 files total)** | **79** | **87** | **`demo_app.c`: 54 vs 54 (zero app regressions)** |
   | `tx_byte_pool_search.c` (in `-Scope key`) | 11 | 6 | **-45%**: `ALIGN_TYPE` removed raw `void*` casts |
   | **Full kernel `-Scope kernel` (184 vs 185 `.c` files, raw total)** | **682** | **839** | Includes 230 findings from 1 RISC-V32 port macro (`TX_RESTORE`) + 40 in `tx_misra.c` comments |
   | **Portable kernel excluding 1-line `TX_RESTORE` + `tx_misra.c` banners** | **682** | **569** | **-113 findings (-16.6%)** across shared kernel code |
   | `MISRAC2025-RULE_11_5-b` (unsafe `void*` to object pointer cast) | **74** | **0** | **100% eliminated** across the entire kernel |
   | `MISRAC2025-RULE_2_8-c` (unused local `interrupt_save` variable) | **95** | **0** | **100% eliminated** across the entire kernel |
   | `MISRAC2025-DIR_4_2-a` (uncommented inline assembly) | **4** | **0** | **100% eliminated** |
   | New 6.5.2 safety-guard advisories (`Rule 18.2/18.3`, `Dir 4.1`, `Rule 14.3`) | 0 | 63 | Triggered by new stack/timer bounds & ISR-race checks |
   | Legacy 1996 ThreadX ABI baseline (`_tx_*` names, non-`const` params, `++`) | ~495 | ~491 | Unchanged to preserve 91/91 API compatibility |

### What to say

> "Everything we built with CMake + Ninja automatically exported a native `compile_commands.json` for our RISC-V GCC toolchain - zero manual project re-entry.
>
> Live on stage we run Parasoft C/C++test Standard 2026.2 with **MISRA C 2025** on the 5 key files in 15 seconds, and we also ran the full 184-vs-185-file kernel audit ahead of class so we can show you the exact truth rather than marketing claims:
> 1. **Your application code (`demo_app.c`):** **54 findings on 5.7, 54 findings on 6.5.2** - zero regressions when swapping the kernel.
> 2. **What 6.5.2 genuinely eliminated across the whole kernel:** Unsafe `void*` pointer conversions (Rule 11.5) drop from **74 to 0**. Unused `interrupt_save` local variables (Rule 2.8) drop from **95 to 0**. Uncommented inline assembly drops **4 to 0**. Plus 6.5.2 adds `tx_misra.c` (`-DTX_MISRA_ENABLE`) for formal certification artifacts.
> 3. **Why you should NOT assume 6.5.2 is magically MISRA-zero out of the box:** On the raw 185-file scan, 6.5.2 reports **839 vs 682** because **230 findings (27%)** come from a single missing `(void)` cast in the RISC-V32 `TX_RESTORE` port macro (`tx_port.h`), **40** are function-banner comments in `tx_misra.c`, and **63** are pointer-comparison / ISR-race advisories triggered by the brand-new safety guards we praised in Act 2. Subtract just that 1-line port macro and the comment banners, and the portable kernel drops **682 to 569 (-16.6%)** - with the remaining ~491 findings being 1996 ThreadX naming and non-`const` ABI conventions intentionally preserved so your 91/91 APIs never break.
>
> That is the real engineering takeaway for SCD: **upgrading to 6.5.2 removes whole classes of unsafe pointer casts, and running Parasoft MISRA C 2025 in CI immediately pinpoints a 1-line port macro worth 230 findings so you fix it once and document clean deviations.**"

---

## Act 7 - Live IDE Workflow: Eclipse + Parasoft C/C++test + Felt Fixinator (4 min)

**Goal:** Show how an SCD developer works day to day inside **Parasoft C/C++test 2026.2 Eclipse** on Eclipse ThreadX 6.5.2: cross-compile for RISC-V, execute on QEMU inside the Eclipse Console, run MISRA C:2025 analysis directly from the IDE, and remediate violations with the **Felt Fixinator** plugin without breaking RTOS behavior.

### What to do

1. Launch Parasoft C/C++test Eclipse on the dedicated 6.5.2 workspace (if not already open):
   ```powershell
   .\open_eclipse_demo.ps1
   ```
   - Workspace: `C:\Projects\SCD-TX\eclipse-workspace` | Project: `tx652-demo` (standalone copy of `demo_app.c` and `platform_tx652.c` linked against `C:\Projects\SCD-TX\sources\tx652`, so AI edits never modify the master 5.7-vs-6.5.2 demo).
2. **Build inside Eclipse:** Select `tx652-demo` -> press `Ctrl+B` (or **Project -> Clean...** then **Build Project**).
   - Point out the Console: CDT runs `mingw32-make.exe` -> CMake + Ninja -> `riscv64-unknown-elf-gcc` (~2 s full rebuild, <0.3 s incremental, `22,128` text bytes, `0 errors`).
3. **Run on QEMU inside Eclipse:** Click **Run -> External Tools -> Build and Run TX 6.5.2 on QEMU RISC-V**.
   - Point out `RESULT: ALL 7 CHECKS PASSED` directly inside the Eclipse Console.
4. **Run Parasoft MISRA C:2025 inside Eclipse:** Right-click **`tx652-demo/src`** (or **`src/demo_app.c`** alone for a focused 54-finding demo) -> **Parasoft -> Test Using -> Builtin -> MISRA C 2025**.
   - Uses compiler `alteragcc_15-riscv32` and `tx652-demo.bdf` (**81** findings on `src`: **54** in `demo_app.c`, **27** in `platform_tx652.c`, `0` failed runs).
   - Report writes automatically to `C:\Projects\SCD-TX\eclipse-workspace\tx652-demo\reports\report.xml`.
5. **Remediate with Felt Fixinator:** Open the **Felt Fixinator** view in Eclipse.
   - Felt Fixinator auto-detects `tx652-demo\reports\report.xml` (`MISRA C 2025`, `riscv32`, `CMake+Ninja` build verification via `cmake --build build`).
   - Pick 1-2 clean violations in `src/demo_app.c` (e.g., `MISRAC2025-RULE_17_7-a` unused return values or `MISRAC2025-RULE_8_13-a` `const` parameter), apply the fix, let Felt Fixinator verify the build, then re-run **Build and Run TX 6.5.2 on QEMU RISC-V** (`7/7 PASSED`) and re-scan `src/demo_app.c` to show the violation count drop.
   - *(After class or between runs, double-click `tx652-demo\reset_demo_app.bat` to restore the original `src\demo_app.c`.)*

### What to say

> "CLI scripts are great for CI, but your engineers spend their day inside an IDE. Here is the exact same Eclipse ThreadX 6.5.2 RV32 project open inside **Parasoft C/C++test 2026.2 Eclipse**.
>
> Watch the full inner loop in under a minute: `Ctrl+B` cross-compiles the entire ThreadX 6.5.2 kernel and app for RISC-V in two seconds; one click in External Tools boots the ELF on QEMU RISC-V right in the Eclipse Console (`7/7 PASSED`); right-clicking `src/demo_app.c` runs **MISRA C 2025** with the exact RISC-V compiler profile (`54` findings, zero parse errors).
>
> Now watch **Felt Fixinator**: it picks up that Parasoft XML report automatically, proposes compliant fixes for the selected MISRA rules, rebuilds the RISC-V ELF through CMake+Ninja to prove it compiles cleanly, and then we re-run QEMU (`7/7 PASSED`) and re-scan to watch the violation count drop. That closes the loop from **migration -> static compliance -> verified remediation**."

---

## Act 8 - Closing Summary & Q&A Handoff (2 min)

### What to say

> "To wrap up the live demos in one sentence:
> - **What stays the same:** Your `tx_` application code (`91/91` APIs, `0` `#ifdef`s, identical tick behavior on QEMU RISC-V, zero `demo_app.c` MISRA regressions).
> - **What you gain immediately:** MIT open-source licensing, CMake + QEMU CI, 100 hardened kernel files (+524 to +1,052 B true kernel code), 64-bit RV64 + hardware FPU (**73.5x fewer instructions** on `double` DSP), bare-metal POSIX and FreeRTOS layers, `wfi` idle power saving, SMP, Modules, full-kernel `void*` cast elimination (`74 -> 0`) verified with Parasoft C/C++test, and an Eclipse IDE + Felt Fixinator remediation workflow.
> - **Recommended first step for SCD:** Take one representative ThreadX 5 module, compile it unchanged against 6.5.2 with GCC + CMake, run it under QEMU (`-icount shift=0`) + Parasoft MISRA C 2025, and measure the exact delta before scheduling board bring-up."

---

## Troubleshooting Quick Reference

| Symptom | Fast Fix |
| --- | --- |
| `cpptestcli` exits with code `134` (`License not set`) | Renew the license in local DTP (`https://localhost:8443/licenseserver`) or update `parasoft\license.local.properties`. |
| `cmake` or `qemu-system-riscv32` not found in a new shell | Run via `.\build_and_run.ps1` or `.\run_benchmark.ps1` (both prepend `C:\msys64\ucrt64\bin` automatically). |
| Need a guaranteed fresh build during Q&A | Run `.\build_and_run.ps1 -Clean` (~15 s for all 4 demos) and `.\run_benchmark.ps1` (~3 s). |
| Want full 184/185-file kernel MISRA C:2025 scan | Run `.\run_parasoft.ps1 -Scope kernel -OpenReports` (~3 min). |
| Want MISRA C:2023 instead of MISRA C:2025 | Pass `-Config "builtin://MISRA C 2023 (MISRA C 2012)"` to `.\run_parasoft.ps1`. |
| **Parasoft** menu missing in Eclipse | Always launch via `.\open_eclipse_demo.ps1` (`cpptest.exe`), not `ide\eclipse\eclipse.exe`; or switch to **Window -> Perspective -> Open Perspective -> Other -> C/C++test**. |
| Reset `demo_app.c` after Felt Fixinator edits | Run `C:\Projects\SCD-TX\eclipse-workspace\tx652-demo\reset_demo_app.bat`. |
