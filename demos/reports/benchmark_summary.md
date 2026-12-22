# Deterministic RISC-V Benchmark: ThreadX 5.7 vs. Eclipse ThreadX 6.5.2

- **Method:** QEMU RISC-V `virt` with `-icount shift=0` reading the `minstret` CSR (exact retired guest instructions, zero wall-clock jitter), compiled with MSYS2 GCC 16.1.0 `-O2`.
- **Benchmark source:** `common/bench_app.c` (0 ThreadX version `#ifdef`s).

| Metric (lower is faster / smaller) | ThreadX 5.7 RV32 | ThreadX 6.5.2 RV32 | ThreadX 6.5.2 RV64 + FPU |
| --- | ---: | ---: | ---: |
| Cooperative context switch (inst / switch) | 92 | 114 | 141 |
| Preemptive round-trip, sem wake (inst / 2 switches) | 352 | 450 | 495 |
| Mutex get + put, priority inheritance (inst / pair) | 132 | 226 | 228 |
| Message queue send + receive, 4 words (inst / pair) | 133 | 184 | 187 |
| IEEE-754 `double` IIR biquad DSP, 500 samples (total inst) | 653879 | 653879 | **8896 (73.5x fewer)** |
| IEEE-754 `double` IIR biquad DSP (inst / sample) | 1307 | 1307 | **17** |
| True linked kernel code, `bench_*.elf` (bytes via `nm`) | 8770 B | 9294 B | 10166 B |
| True linked kernel code, `demo_*.elf` (bytes via `nm`) | 13496 B | 14548 B | n/a |
| Bit-exact DSP checksum (x1000) | 466868 | 466868 | 466868 |
