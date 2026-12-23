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
- `sources/tx652/` - reference only: the demos build against a local clone of
  eclipse-threadx/threadx at tag `v6.5.2.202603b_rel` (MIT, Copyright Microsoft
  Corporation, bundled in the tree); clone it yourself with
  `git clone -b v6.5.2.202603b_rel https://github.com/eclipse-threadx/threadx.git`
  into `sources/tx652` to reproduce the runs
- `sources/tx57/` - the ThreadX 5.7 snapshot used for the side-by-side diff
  comparison. It predates the open-source release and carries no license file;
  it is included here at the repository owner's discretion for training and
  comparison purposes only, and is not covered by this repository's MIT license.
- `upstream-prs/` - the two upstream draft PRs opened against Eclipse ThreadX 6.5.2:
  GCC 16 `memset` loop-distribution recursion across the RISC-V `board.c` files
  (#910) and the `TX_RESTORE` missing `(VOID)` cast across the RISC-V port headers
  (#911), each with its patch and description
- `reviews/` - technical review notes, including the PX5 POSIX portability check
- `demos/diffs/` and `generate_diff_report.py` output - the 5.7 vs 6.5.2 diff report

## License

Original content in this repository (the deck, demos, reports, runbook, patches, and
review notes) is licensed under the MIT License, see `LICENSE`.

The ThreadX 6.5.2 source the demos build against comes from the upstream
eclipse-threadx/threadx repository and remains under its own bundled MIT license.

One directory tree is deliberately not published here:

- `PX5-RTOSX/` contains vendor documents, a private email exchange, and a binary-only
  evaluation kit that are not ours to redistribute.

`sources/tx652/` is not vendored because it is a pristine clone of the upstream
repository; see the tag above.

## CI

A GitHub Actions workflow (`.github/workflows/check-excluded.yml`) fails any push or
pull request that tracks a file matching the exclusion list above. Run
`scripts/check-excluded.sh` locally for the same check.
