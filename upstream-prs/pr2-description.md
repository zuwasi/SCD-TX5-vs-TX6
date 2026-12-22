# Draft PR #2 — Cast Discarded `TX_RESTORE` Return Value to `VOID` in RISC-V Ports

- **Target repository:** `eclipse-threadx/threadx`
- **Base branch:** `dev`
- **Suggested branch name:** `fix/riscv-tx-restore-void-cast`
- **Patch file:** `C:\Projects\SCD-TX\upstream-prs\pr2-riscv-tx-restore-misra.patch`
- **PR Title (62 chars, past-tense verb per `CONTRIBUTING.md`):**
  `Cast discarded TX_RESTORE return value to VOID in RISC-V ports`

## PR Description (Ready to Paste — One Line per Paragraph per `CONTRIBUTING.md`)

In the RISC-V32 common header (`ports/risc-v32/common/tx_port_riscv32_common.h`), the RISC-V32 IAR port header (`ports/risc-v32/iar/inc/tx_port.h`), and the RISC-V64 GNU port header (`ports/risc-v64/gnu/inc/tx_port.h`), the non-inline `TX_RESTORE` macro invokes `_tx_thread_interrupt_control(interrupt_save);` without casting its `UINT` return value to `VOID`.

Because `TX_RESTORE` expands across nearly every portable kernel translation unit, discarding the non-void return value violates MISRA C:2012/2023/2025 Rule 17.7 and generates 230 static-analysis findings across the 185-file RISC-V32 kernel build (27% of all full-kernel findings under Parasoft C/C++test Standard 2026.2 `builtin://MISRA C 2025`).

Adding an explicit `(VOID)` cast in all three RISC-V port headers has zero impact on generated machine code while resolving all 230 Rule 17.7 violations.

Verified with `riscv64-unknown-elf-gcc 16.1.0 -O2` on QEMU 11.1.4 `virt` (RV32 and RV64) and Parasoft C/C++test Standard 2026.2 (`builtin://MISRA C 2025`, `alteragcc_15-riscv32`): Rule 17.7 `TX_RESTORE` findings dropped to 0 (4-file kernel verification dropped 33 to 19 total findings, 14 to 0 Rule 17.7 findings).

## Commit Message

```text
Cast discarded TX_RESTORE return value to VOID in RISC-V ports

The non-inline TX_RESTORE macro in the RISC-V32 and RISC-V64 port
headers called _tx_thread_interrupt_control(interrupt_save) without
casting the UINT return value to VOID, violating MISRA C Rule 17.7 on
every critical section across the kernel (230 findings in a full
185-file RV32 scan).

Added an explicit (VOID) cast to TX_RESTORE in
ports/risc-v32/common/tx_port_riscv32_common.h,
ports/risc-v32/iar/inc/tx_port.h, and ports/risc-v64/gnu/inc/tx_port.h.

Verified with Parasoft C/C++test Standard 2026.2 (MISRA C 2025,
alteragcc_15-riscv32: 14 to 0 TX_RESTORE Rule 17.7 findings on the key
kernel files) and QEMU 11.1.4 virt builds on RV32 and RV64.

Assisted-by: Gemini (google-vertex/gemini-4-neon)
```
