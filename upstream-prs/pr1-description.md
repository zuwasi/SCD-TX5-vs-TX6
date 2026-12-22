# Draft PR #1 — Prevent GCC Loop-Distribution Self-Recursion in RISC-V `memset()`

- **Target repository:** `eclipse-threadx/threadx`
- **Base branch:** `dev`
- **Suggested branch name:** `fix/riscv-memset-loop-distribution`
- **Patch file:** `C:\Projects\SCD-TX\upstream-prs\pr1-riscv-memset-recursion.patch`
- **PR Title (63 chars, past-tense verb per `CONTRIBUTING.md`):**
  `Prevented GCC loop-distribution self-recursion in RISC-V memset`

## PR Description (Ready to Paste — One Line per Paragraph per `CONTRIBUTING.md`)

Several bare-metal RISC-V example board files provide a standalone byte-fill `memset()` implementation using a plain `unsigned char *` or `char *` loop.

Under GCC 16 with `-O2` (and without `-fno-tree-loop-distribute-patterns`), GCC's `-ftree-loop-distribute-patterns` pass recognizes the loop as a `memset` idiom and replaces the body with a tail call to `memset()` itself (`beqz a2, .L2; zext.b a1, a1; auipc t1, 0; jr t1`), causing an infinite self-call hang at boot on any non-zero `memset()` call.

Using `volatile unsigned char *` for the target pointer prevents loop-distribution idiom recognition portably across GCC, Clang, and IAR without requiring compiler-specific flags or attributes, while compiling into a compact 7-instruction byte-store loop.

Verified with `riscv64-unknown-elf-gcc 16.1.0 -O2 -Wall -Wextra -march=rv32imac_zicsr -mabi=ilp32` (`objdump -d` confirms `sb`/`addi`/`bne` loop with zero self-call and zero warnings) and runtime boot verification on QEMU 11.1.4 `virt` (`riscv32` and `riscv64`).

## Commit Message

```text
Prevented GCC loop-distribution self-recursion in RISC-V memset

Under GCC 16 at -O2 without -fno-tree-loop-distribute-patterns, the
standalone memset() byte loops in RISC-V example board.c files compile
into an unconditional tail call back to memset(), hanging at boot.

Qualified the destination byte pointer as volatile unsigned char * in
all six affected RISC-V example board.c files so compilers emit a
standard byte-store loop instead of a recursive memset call.

Verified disassembly with riscv64-unknown-elf-gcc 16.1.0 -O2 -Wall
-Wextra (clean 7-instruction loop, zero warnings) and QEMU 11.1.4 virt
execution on RV32 and RV64.

Assisted-by: Gemini (google-vertex/gemini-4-neon)
```

## Disassembly Proof (GCC 16.1.0 `-O2`, `-march=rv32imac_zicsr -mabi=ilp32`)

**Before (upstream `dev`):**
```asm
00000000 <memset>:
   0: c619       beqz   a2,e <.L2>
   2: 0ff5f593   zext.b a1,a1
   6: 00000317   auipc  t1,0x0         # R_RISCV_CALL_PLT -> memset
   a: 00030067   jr     t1             # infinite self-call loop!
   e: 8082       ret
```

**After (patch applied):**
```asm
00000000 <memset>:
   0: ca01       beqz   a2,10 <.L2>
   2: 962a       add    a2,a2,a0
   4: 87aa       mv     a5,a0
00000006 <.L3>:
   6: 00b78023   sb     a1,0(a5)
   a: 0785       addi   a5,a5,1
   c: fec79de3   bne    a5,a2,6 <.L3>
  10: 8082       ret
```
