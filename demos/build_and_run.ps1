<#
.SYNOPSIS
  Build and run all 4 SCD ThreadX training demos on QEMU RISC-V (GCC):
    1. Express Logic ThreadX 5.7        (RV32, common/demo_app.c)
    2. Eclipse ThreadX 6.5.2            (RV32, identical common/demo_app.c)
    3. Eclipse ThreadX 6.5.2 RV64 + FPU (RV64 lp64d, 64-bit ALIGN_TYPE + hard-float FPU)
    4. Eclipse ThreadX 6.5.2 POSIX      (RV32, bare-metal POSIX pthreads/cond/sem/mq)
#>
param(
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"

$DemoRoot = $PSScriptRoot
$Tc32     = Join-Path $DemoRoot "cmake\riscv32_msys2.cmake"
$Tc64     = Join-Path $DemoRoot "cmake\riscv64_msys2.cmake"

$Build57    = Join-Path $DemoRoot "build\tx57"
$Build652   = Join-Path $DemoRoot "build\tx652"
$BuildRv64  = Join-Path $DemoRoot "build\tx652_rv64"
$BuildPosix = Join-Path $DemoRoot "build\tx652_posix"

if ($Clean -and (Test-Path (Join-Path $DemoRoot "build"))) {
    Remove-Item -Recurse -Force (Join-Path $DemoRoot "build")
}

function Build-Target([string]$Title, [string]$SrcDir, [string]$BuildDir, [string]$ToolchainFile) {
    Write-Host "`n=== $Title ===" -ForegroundColor Cyan
    cmake -S $SrcDir -B $BuildDir -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$ToolchainFile" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON | Out-Null
    cmake --build $BuildDir
    if ($LASTEXITCODE -ne 0) { throw "$Title failed." }
}

Build-Target "[1/4] Build ThreadX 5.7 (RV32IMA/C soft-float)"           (Join-Path $DemoRoot "board_tx57")        $Build57    $Tc32
Build-Target "[2/4] Build Eclipse ThreadX 6.5.2 (RV32IMA/C soft-float)"   (Join-Path $DemoRoot "board_tx652")       $Build652   $Tc32
Build-Target "[3/4] Build Eclipse ThreadX 6.5.2 RV64 + FPU (lp64d)"       (Join-Path $DemoRoot "board_tx652_rv64")  $BuildRv64  $Tc64
Build-Target "[4/4] Build Eclipse ThreadX 6.5.2 Bare-Metal POSIX (RV32)"  (Join-Path $DemoRoot "board_tx652_posix") $BuildPosix $Tc32

$Elf57    = Join-Path $Build57    "demo_tx57.elf"
$Elf652   = Join-Path $Build652   "demo_tx652.elf"
$ElfRv64  = Join-Path $BuildRv64  "demo_tx652_rv64.elf"
$ElfPosix = Join-Path $BuildPosix "demo_tx652_posix.elf"

Write-Host "`n=== ELF Footprint Comparison (GCC 16.1.0, -O2) ===" -ForegroundColor Cyan
riscv64-unknown-elf-size $Elf57 $Elf652 $ElfRv64 $ElfPosix

function Invoke-QemuDemo([string]$QemuExe, [string]$Label, [string]$ElfPath, [string]$LogPath) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $QemuExe
    $psi.Arguments = "-display none -monitor none -serial stdio -smp 1 -bios none -m 128M -machine virt -kernel `"$ElfPath`""
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true

    $proc = [System.Diagnostics.Process]::Start($psi)
    $outTask = $proc.StandardOutput.ReadToEndAsync()
    $errTask = $proc.StandardError.ReadToEndAsync()
    $finished = $proc.WaitForExit(15000)

    Write-Host "`n=== $Label ===" -ForegroundColor Green
    if (-not $finished) {
        $proc.Kill()
        throw "$Label timed out after 15s."
    }
    $output = $outTask.Result
    Set-Content -Path $LogPath -Value $output -Encoding UTF8
    Write-Host $output
    if ($proc.ExitCode -ne 0) {
        throw "$Label exited with non-zero status $($proc.ExitCode)."
    }
}

$Qemu32 = "C:\msys64\ucrt64\bin\qemu-system-riscv32.exe"
$Qemu64 = "C:\msys64\ucrt64\bin\qemu-system-riscv64.exe"

Write-Host "`n=== Executing All 4 Demos on QEMU RISC-V virt ===" -ForegroundColor Cyan
Invoke-QemuDemo $Qemu32 "RUN 1/4: ThreadX 5.7 (QEMU riscv32 virt - shared demo_app.c)"             $Elf57    (Join-Path $DemoRoot "build\tx57_run.log")
Invoke-QemuDemo $Qemu32 "RUN 2/4: Eclipse ThreadX 6.5.2 (QEMU riscv32 virt - identical demo_app.c)"  $Elf652   (Join-Path $DemoRoot "build\tx652_run.log")
Invoke-QemuDemo $Qemu64 "RUN 3/4: Eclipse ThreadX 6.5.2 RV64 + FPU (QEMU riscv64 virt - 6.5.2 only)" $ElfRv64  (Join-Path $DemoRoot "build\tx652_rv64_run.log")
Invoke-QemuDemo $Qemu32 "RUN 4/4: Eclipse ThreadX 6.5.2 POSIX (QEMU riscv32 virt - 6.5.2 only)"      $ElfPosix (Join-Path $DemoRoot "build\tx652_posix_run.log")

Write-Host "All 4 demos built and passed on QEMU RISC-V virt." -ForegroundColor Green
