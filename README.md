# ThreadX 5 vs 6.52: Training, Demos, and Upstream Contributions

A customer training package built by Engineering Software Lab (ESL) for a ThreadX 5.7
user evaluating a move to ThreadX 6.5.2: a 31-slide presentation, four runnable board
demos proving one application source runs unchanged on both kernels, a measured
benchmark, Parasoft MISRA scans of both kernels, a line-by-line diff report of real
kernel fixes, and two draft pull requests contributed upstream to Eclipse ThreadX.

## Layout

- `SCD-TX5-vs-TX6.pptx` - the training deck (31 slides)
- `demos/` - the four demos (5.7 bare metal, 6.5.2 bare metal, 6.5.2 RV64 FPU,
  6.5.2 POSIX), build scripts, Parasoft run scripts, and `DEMO-RUNBOOK.md` / PDF
  with the full reproduction steps
- `sources/tx652/` - Eclipse ThreadX 6.5.2 snapshot, kept verbatim with its bundled
  `LICENSE.txt` (MIT, Copyright Microsoft Corporation)
- `upstream-prs/` - the two upstream draft PRs opened against Eclipse ThreadX 6.5.2:
  GCC 16 `memset` loop-distribution recursion across the RISC-V `board.c` files
  (#910) and the `TX_RESTORE` missing `(VOID)` cast across the RISC-V port headers
  (#911), each with its patch and description
- `reviews/` - technical review notes, including the PX5 POSIX portability check
- `demos/diffs/` and `generate_diff_report.py` output - the 5.7 vs 6.5.2 diff report

## License

Original content in this repository (the deck, demos, reports, runbook, patches, and
review notes) is licensed under the MIT License, see `LICENSE`.

`sources/tx652/` is redistributed unchanged from Eclipse ThreadX and remains under
its own bundled license, `sources/tx652/LICENSE.txt`.

Two directory trees are deliberately not published here:

- `sources/tx57/` (ThreadX 5.7) predates the open-source release and carries no open
  license, so it cannot be redistributed under either the MIT or Eclipse license.
- `PX5-RTOSX/` contains vendor documents, a private email exchange, and a binary-only
  evaluation kit that are not ours to redistribute.
