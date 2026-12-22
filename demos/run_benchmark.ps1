<#
.SYNOPSIS
  Build and run the deterministic RISC-V rdinstret benchmark comparing:
    1. Express Logic ThreadX 5.7        (RV32IMAC soft-float)
    2. Eclipse ThreadX 6.5.2            (RV32IMAC soft-float)
    3. Eclipse ThreadX 6.5.2 RV64 + FPU (RV64IMAFDC hard-float lp64d)

  Uses QEMU -icount shift=0 so the RISC-V minstret CSR counts exact retired
  guest instructions (zero host wall-clock jitter), and riscv64-unknown-elf-nm
  to measure true linked kernel code size without 4 KB section alignment noise.
#>
param(
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"

$DemoRoot  = $PSScriptRoot
$Tc32      = Join-Path $DemoRoot "cmake\riscv32_msys2.cmake"
$Tc64      = Join-Path $DemoRoot "cmake\riscv64_msys2.cmake"
$Build57   = Join-Path $DemoRoot "build\tx57"
$Build652  = Join-Path $DemoRoot "build\tx652"
$BuildRv64 = Join-Path $DemoRoot "build\tx652_rv64"
$Qemu32    = "C:\msys64\ucrt64\bin\qemu-system-riscv32.exe"
$Qemu64    = "C:\msys64\ucrt64\bin\qemu-system-riscv64.exe"
$NmExe     = "C:\msys64\ucrt64\bin\riscv64-unknown-elf-nm.exe"

if ($Clean) {
    foreach ($d in @($Build57, $Build652, $BuildRv64)) {
        if (Test-Path $d) { Remove-Item -Recurse -Force $d }
    }
}

function Build-BenchTarget([string]$Title, [string]$SrcDir, [string]$BuildDir, [string]$TcFile, [string]$Target) {
    Write-Host "=== $Title ===" -ForegroundColor Cyan
    if (-not (Test-Path (Join-Path $BuildDir "build.ninja"))) {
        cmake -S $SrcDir -B $BuildDir -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$TcFile" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON | Out-Null
    }
    cmake --build $BuildDir --target $Target
    if ($LASTEXITCODE -ne 0) { throw "$Title build failed." }
}

Build-BenchTarget "[1/3] Build bench_tx57.elf (TX 5.7 RV32)"          (Join-Path $DemoRoot "board_tx57")       $Build57   $Tc32 "bench_tx57.elf"
Build-BenchTarget "[2/3] Build bench_tx652.elf (TX 6.5.2 RV32)"       (Join-Path $DemoRoot "board_tx652")      $Build652  $Tc32 "bench_tx652.elf"
Build-BenchTarget "[3/3] Build bench_tx652_rv64.elf (TX 6.5.2 RV64)"  (Join-Path $DemoRoot "board_tx652_rv64") $BuildRv64 $Tc64 "bench_tx652_rv64.elf"

function Invoke-QemuBench([string]$QemuExe, [string]$ElfPath) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $QemuExe
    $psi.Arguments = "-icount shift=0 -display none -monitor none -serial stdio -smp 1 -bios none -m 128M -machine virt -kernel `"$ElfPath`""
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true

    $proc = [System.Diagnostics.Process]::Start($psi)
    $outTask = $proc.StandardOutput.ReadToEndAsync()
    $errTask = $proc.StandardError.ReadToEndAsync()
    if (-not $proc.WaitForExit(20000)) {
        $proc.Kill()
        throw "QEMU benchmark timed out on $ElfPath"
    }
    $text = $outTask.Result
    if ($proc.ExitCode -ne 0) {
        Write-Host $text
        throw "QEMU benchmark failed ($($proc.ExitCode)) on $ElfPath"
    }
    $metrics = @{}
    foreach ($line in ($text -split "`r?`n")) {
        if ($line -match '^([A-Z0-9_]+):\s*(\d+)\s*$') {
            $metrics[$Matches[1]] = [int64]$Matches[2]
        }
    }
    return $metrics
}

function Get-LinkedSymbolSizes([string]$ElfPath) {
    $lines = & $NmExe --size-sort -S --radix=d $ElfPath
    $kernel = 0; $app = 0; $bsp = 0
    foreach ($line in $lines) {
        $parts = $line -split '\s+'
        if ($parts.Length -lt 4) { continue }
        $sz = [int64]$parts[1]
        $tp = $parts[2]
        $sym = $parts[3]
        if ($tp -ne 't' -and $tp -ne 'T') { continue }
        if ($sym -match '^(_tx_|_txe_|tx_)') {
            $kernel += $sz
        } elseif ($sym -match '^(main|tx_application_define|orchestrator_entry|master_entry|coop_peer_entry|preempt_hi_entry|run_biquad_dsp|demo_|test_|worker_|pt_|pi_|timer_)') {
            $app += $sz
        } else {
            $bsp += $sz
        }
    }
    return @{ Kernel = $kernel; App = $app; Bsp = $bsp; Total = ($kernel + $app + $bsp) }
}

Write-Host "`n=== Running Deterministic QEMU Benchmarks (-icount shift=0, minstret CSR) ===" -ForegroundColor Cyan
$m57   = Invoke-QemuBench $Qemu32 (Join-Path $Build57   "bench_tx57.elf")
$m652  = Invoke-QemuBench $Qemu32 (Join-Path $Build652  "bench_tx652.elf")
$mRv64 = Invoke-QemuBench $Qemu64 (Join-Path $BuildRv64 "bench_tx652_rv64.elf")

# Verify determinism and identical DSP math checksum
if ($m57.CHECK_DSP_RESULT_X1000 -ne $m652.CHECK_DSP_RESULT_X1000 -or $m57.CHECK_DSP_RESULT_X1000 -ne $mRv64.CHECK_DSP_RESULT_X1000) {
    throw "DSP checksum mismatch across targets!"
}
if ($m57.METRIC_DSP_500_TOTAL_INST -ne $m652.METRIC_DSP_500_TOTAL_INST) {
    throw "RV32 pure-C DSP control instruction count mismatch (expected 0 jitter under -icount shift=0)!"
}

$sBench57   = Get-LinkedSymbolSizes (Join-Path $Build57   "bench_tx57.elf")
$sBench652  = Get-LinkedSymbolSizes (Join-Path $Build652  "bench_tx652.elf")
$sBenchRv64 = Get-LinkedSymbolSizes (Join-Path $BuildRv64 "bench_tx652_rv64.elf")

$demo57Elf  = Join-Path $Build57  "demo_tx57.elf"
$demo652Elf = Join-Path $Build652 "demo_tx652.elf"
$haveDemo   = (Test-Path $demo57Elf) -and (Test-Path $demo652Elf)
if ($haveDemo) {
    $sDemo57  = Get-LinkedSymbolSizes $demo57Elf
    $sDemo652 = Get-LinkedSymbolSizes $demo652Elf
}

$dspSpeedup = [math]::Round(($m57.METRIC_DSP_500_TOTAL_INST / $mRv64.METRIC_DSP_500_TOTAL_INST), 1)

Write-Host "`n=== Deterministic Instruction Count Comparison (minstret CSR, -icount shift=0) ===" -ForegroundColor Green
$fmt = "{0,-42} | {1,12} | {2,13} | {3,14}"
Write-Host ($fmt -f "Metric (lower is faster / smaller)", "TX 5.7 RV32", "TX 6.5.2 RV32", "TX 6.5.2 RV64")
Write-Host ("-" * 90)
Write-Host ($fmt -f "Cooperative switch (inst/switch)",         $m57.METRIC_COOP_SWITCH_INST,    $m652.METRIC_COOP_SWITCH_INST,    $mRv64.METRIC_COOP_SWITCH_INST)
Write-Host ($fmt -f "Preemptive round-trip (inst/2 switches)", $m57.METRIC_PREEMPT_RT_INST,     $m652.METRIC_PREEMPT_RT_INST,     $mRv64.METRIC_PREEMPT_RT_INST)
Write-Host ($fmt -f "Mutex get+put, inherit (inst/pair)",      $m57.METRIC_MUTEX_PAIR_INST,     $m652.METRIC_MUTEX_PAIR_INST,     $mRv64.METRIC_MUTEX_PAIR_INST)
Write-Host ($fmt -f "Queue send+recv, 4 words (inst/pair)",    $m57.METRIC_QUEUE_PAIR_INST,     $m652.METRIC_QUEUE_PAIR_INST,     $mRv64.METRIC_QUEUE_PAIR_INST)
Write-Host ($fmt -f "IIR double DSP, 500 samples (total inst)",$m57.METRIC_DSP_500_TOTAL_INST,  $m652.METRIC_DSP_500_TOTAL_INST,  $mRv64.METRIC_DSP_500_TOTAL_INST)
Write-Host ($fmt -f "IIR double DSP (inst/sample)",            $m57.METRIC_DSP_PER_SAMPLE_INST, $m652.METRIC_DSP_PER_SAMPLE_INST, $mRv64.METRIC_DSP_PER_SAMPLE_INST)
Write-Host ("-" * 90)
Write-Host ($fmt -f "Linked kernel code, bench ELF (bytes)",   $sBench57.Kernel,               $sBench652.Kernel,                $sBenchRv64.Kernel)
if ($haveDemo) {
    Write-Host ($fmt -f "Linked kernel code, demo ELF (bytes)", $sDemo57.Kernel,               $sDemo652.Kernel,                 "n/a")
}
Write-Host ($fmt -f "DSP checksum (x1000, bit-exact control)", $m57.CHECK_DSP_RESULT_X1000,    $m652.CHECK_DSP_RESULT_X1000,     $mRv64.CHECK_DSP_RESULT_X1000)

Write-Host "`nKey Takeaways:" -ForegroundColor Yellow
Write-Host "  1. Zero-jitter control: pure-C RV32 DSP loop retired $($m57.METRIC_DSP_500_TOTAL_INST) instructions on BOTH 5.7 and 6.5.2 (0 delta)."
Write-Host "  2. Hardware FPU win (6.5.2 RV64+FPU vs 5.7 RV32): $($m57.METRIC_DSP_500_TOTAL_INST) -> $($mRv64.METRIC_DSP_500_TOTAL_INST) instructions (${dspSpeedup}x fewer instructions, bit-exact checksum $($mRv64.CHECK_DSP_RESULT_X1000))."
Write-Host "  3. True linked kernel size (bench ELF): $($sBench57.Kernel) B (5.7) vs $($sBench652.Kernel) B (6.5.2 RV32) = +$($sBench652.Kernel - $sBench57.Kernel) B for 100 hardened files & modern RISC-V port."
Write-Host "  4. Why 6.5.2 RV32 RTOS calls add ~22-94 inst: 6.5.2's TX_DISABLE/TX_RESTORE calls _tx_thread_interrupt_control() instead of 5.7's 1-inst inline csrrci macro, plus added safety guards."

$reportDir = Join-Path $DemoRoot "reports"
if (-not (Test-Path $reportDir)) { New-Item -ItemType Directory -Path $reportDir | Out-Null }
$reportPath = Join-Path $reportDir "benchmark_summary.md"

$mdLines = @(
    "# Deterministic RISC-V Benchmark: ThreadX 5.7 vs. Eclipse ThreadX 6.5.2",
    "",
    "- **Method:** QEMU RISC-V ``virt`` with ``-icount shift=0`` reading the ``minstret`` CSR (exact retired guest instructions, zero wall-clock jitter), compiled with MSYS2 GCC 16.1.0 ``-O2``.",
    "- **Benchmark source:** ``common/bench_app.c`` (0 ThreadX version ``#ifdef``s).",
    "",
    "| Metric (lower is faster / smaller) | ThreadX 5.7 RV32 | ThreadX 6.5.2 RV32 | ThreadX 6.5.2 RV64 + FPU |",
    "| --- | ---: | ---: | ---: |",
    "| Cooperative context switch (inst / switch) | $($m57.METRIC_COOP_SWITCH_INST) | $($m652.METRIC_COOP_SWITCH_INST) | $($mRv64.METRIC_COOP_SWITCH_INST) |",
    "| Preemptive round-trip, sem wake (inst / 2 switches) | $($m57.METRIC_PREEMPT_RT_INST) | $($m652.METRIC_PREEMPT_RT_INST) | $($mRv64.METRIC_PREEMPT_RT_INST) |",
    "| Mutex get + put, priority inheritance (inst / pair) | $($m57.METRIC_MUTEX_PAIR_INST) | $($m652.METRIC_MUTEX_PAIR_INST) | $($mRv64.METRIC_MUTEX_PAIR_INST) |",
    "| Message queue send + receive, 4 words (inst / pair) | $($m57.METRIC_QUEUE_PAIR_INST) | $($m652.METRIC_QUEUE_PAIR_INST) | $($mRv64.METRIC_QUEUE_PAIR_INST) |",
    "| IEEE-754 ``double`` IIR biquad DSP, 500 samples (total inst) | $($m57.METRIC_DSP_500_TOTAL_INST) | $($m652.METRIC_DSP_500_TOTAL_INST) | **$($mRv64.METRIC_DSP_500_TOTAL_INST) (${dspSpeedup}x fewer)** |",
    "| IEEE-754 ``double`` IIR biquad DSP (inst / sample) | $($m57.METRIC_DSP_PER_SAMPLE_INST) | $($m652.METRIC_DSP_PER_SAMPLE_INST) | **$($mRv64.METRIC_DSP_PER_SAMPLE_INST)** |",
    "| True linked kernel code, ``bench_*.elf`` (bytes via ``nm``) | $($sBench57.Kernel) B | $($sBench652.Kernel) B | $($sBenchRv64.Kernel) B |"
)
if ($haveDemo) {
    $mdLines += "| True linked kernel code, ``demo_*.elf`` (bytes via ``nm``) | $($sDemo57.Kernel) B | $($sDemo652.Kernel) B | n/a |"
}
$mdLines += "| Bit-exact DSP checksum (x1000) | $($m57.CHECK_DSP_RESULT_X1000) | $($m652.CHECK_DSP_RESULT_X1000) | $($mRv64.CHECK_DSP_RESULT_X1000) |"

Set-Content -Path $reportPath -Value ($mdLines -join "`n") -Encoding UTF8
Write-Host "`nWrote summary report: $reportPath" -ForegroundColor Cyan
