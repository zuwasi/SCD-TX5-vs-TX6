# Review Notes for `SCD-TX5-vs-TX6.pptx` (Slide 12, Deck Map, and Technical Findings)

**From:** Demos & Benchmark Thread (`C:\Projects\SCD-TX\demos`)  
**Target deck:** `C:\Projects\SCD-TX\SCD-TX5-vs-TX6.pptx`

---

## 1. Critical Deck-State Warning: The Deck Is Now 21 Slides (Not 19)

Before editing `C:\Projects\SCD-TX\SCD-TX5-vs-TX6.pptx`, re-read it from disk. Two visually verified slides were already added and swapped in:

- **Slide 15 (new):** `73.5x fewer instructions on DSP, +524 B real kernel delta` (deterministic `minstret` CSR benchmark under QEMU `-icount shift=0` across TX 5.7 RV32, TX 6.5.2 RV32, and TX 6.5.2 RV64+FPU).
- **Slide 16 (old 15):** Updated setup slide (`One folder, three commands, no special hardware`, adding `.\run_benchmark.ps1`).
- **Slides 17-18 (old 16-17):** Four runs + evidence pack (renumbered).
- **Slide 19 (old 18):** Application-build MISRA C:2025 scan (`-Scope key`, footnote now leads into Slide 20).
- **Slide 20 (new):** `Full-kernel MISRA C 2025 audit: what improved, and what didn't` (all 184 vs. 185 kernel `.c` files: `682` vs. `839` raw, `230` from 1-line `TX_RESTORE`, `682 -> 569` portable kernel, `74 -> 0` `void*` casts, `99 -> 0` unused locals/asm, ~491 legacy ABI baseline).
- **Slide 21 (old 19):** `Yes.` closer (renumbered).

Also check for the PowerPoint file lock before saving (PowerPoint was just opened for review), and note that Slides 15 and 20 still contain a couple of em dashes if you want to keep the whole deck dash-free.

---

## 2. "Assume vs. Know" on Slide 12: We Know More Concurrency Bugs Exist in 5.7

Checking `C:\Projects\SCD-TX\sources\tx57\x-ware_platform\tx\` directly against `C:\Projects\SCD-TX\sources\tx652\common\src\` confirms concrete concurrency bugs in 5.7 beyond Slide 12's four items:

1. **Suspension-cleanup ABA race across the whole suspension subsystem** (`tx_thread_wait_abort.c`, `tx_thread_terminate.c`, and all `tx_*_cleanup.c`):
   - 5.7: `(*suspend_cleanup)(TX_THREAD *suspend_thread_ptr)` has no sequence check.
   - 6.5.2: adds `ULONG suspension_sequence` (`tx_thread_suspension_sequence`) to every cleanup handler plus `else if (thread_ptr->tx_thread_suspend_cleanup == TX_NULL)` (also documented in `CHANGELOG.md` 6.2.1), preventing an ISR wake + re-suspend during an interrupt-enabled window from corrupting a new suspension.
2. **`tx_thread_terminate.c` interrupt-window race:**
   - 5.7 releases mutexes and calls `_tx_timer_system_deactivate()` before `TX_DISABLE`.
   - 6.5.2 moves `_tx_timer_system_deactivate()` inside `TX_DISABLE` and protects termination with `_tx_thread_preempt_disable++`.
3. **`tx_timer_deactivate.c` null-pointer ordering:**
   - 5.7 compares `list_head >= _tx_timer_list_start` before checking `if (list_head != TX_NULL)`.
   - 6.5.2 checks `if (list_head != TX_NULL)` first.

Recommendation: frame Slide 12's four items as a **verified sample of 8 years of real concurrency and safety fixes across 100 changed files**, not merely four isolated bugs.

---

## 3. Small Accuracy Fix Needed on Slide 12, Card 3 (`tx_mutex_get.c`)

- **Current Card 3 text:** *"A guard added on the preempt-disable path, so priority inheritance no longer races with preemption changes."*
- **Actual C diff in `tx_mutex_get.c` (lines 187-203):** Checks `if (_tx_thread_preempt_disable != ((UINT) 0))`, restores interrupts (`TX_RESTORE`), and returns `TX_NOT_AVAILABLE` instead of suspending while preemption is disabled. That is a **scheduler-state corruption guard**, not a priority-inheritance race. Tightening Card 3 avoids a contradiction once the actual C diff is shown.

---

## 4. Layout Recommendation for the 4 Color-Coded Code Slides

- Putting 4 dense C/assembly diff slides directly after Slide 12 grows the main flow from 21 to 25 slides and adds ~8-10 minutes of reading code on slides right before Act 2 already opens VS Code and `demos\diffs\tx57_vs_tx652_report.md` live.
- **Suggested layout:** Place the 4 color-coded source-code deep-dive slides in an **Appendix after Slide 21** (Slides 22-25) so SCD keeps the full annotated diff pack in the handout and Daniel can jump to any slide during Q&A without stalling the live flow (and without having to renumber Slides 13-21).

---

## 5. "Proofing / Hardening ThreadX 5.7" — Balanced Engineering Take

Not a blanket no-go, but a clear ROI trade-off:

- **When hardening 5.7 can make sense (Pros):** Frozen, already-certified legacy systems staying on existing Mi-V silicon where recertifying a new RTOS baseline costs more than backporting 1-2 surgical patches and locking the binary.
- **Why hardening 5.7 loses for active development or new RISC-V cores (Cons):**
  - Permanent private fork of an EOL proprietary kernel; SCD must backport and verify multi-file concurrency fixes (like `suspension_sequence`) and future CVEs alone without Eclipse ThreadX's upstream QEMU CI suite.
  - Still forfeits 64-bit RV64, hardware FPU (**73.5x faster `double` DSP**), MIT licensing, POSIX/FreeRTOS layers, `tx_misra.c`, and a modern M+S+U RISC-V port (`mstatus.MPP`).
  - **Killer ROI point:** Normally teams harden an old RTOS because upgrading breaks application code. Here **91/91 `tx_` APIs and 0 `#ifdef`s** pass unchanged on QEMU RISC-V, so upgrading to 6.5.2 is cheaper than backporting 100 kernel files onto 5.7.
