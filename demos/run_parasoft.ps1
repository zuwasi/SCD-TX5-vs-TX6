<#
.SYNOPSIS
  Run Parasoft C/C++test Standard 2026.2 static analysis (MISRA C) against BOTH
  ThreadX 5.7 and Eclipse ThreadX 6.5.2 RISC-V32 builds using their CMake
  compile_commands.json files, then print a side-by-side summary.

.PARAMETER Scope
  'key'    (default) - scans demo_app.c + the 4 key changed kernel files (fast ~15s live demo)
  'kernel'           - scans all 184/185 portable kernel C files (tx_*.c, txe_*.c) with zero app/BSP files
  'full'             - scans all C files in each compile_commands.json (kernel + BSP + app)

.PARAMETER Config
  Parasoft test configuration URL. Defaults to "builtin://MISRA C 2025".
  Also supports "builtin://MISRA C 2023 (MISRA C 2012)" or "builtin://Recommended Rules".
#>
param(
    [ValidateSet("key", "kernel", "full")]
    [string]$Scope = "key",
    [string]$Config = "builtin://MISRA C 2025",
    [string]$Compiler = "alteragcc_15-riscv32",
    [string]$CppTestHome = "C:\parasoft\CPP_STD\cpptest",
    [switch]$OpenReports
)

$ErrorActionPreference = "Stop"
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"

$DemoRoot = $PSScriptRoot
$Cli      = Join-Path $CppTestHome "cpptestcli.exe"
if (-not (Test-Path $Cli)) {
    throw "cpptestcli.exe not found at '$Cli'. Pass -CppTestHome to override."
}

$Cc57  = Join-Path $DemoRoot "build\tx57\compile_commands.json"
$Cc652 = Join-Path $DemoRoot "build\tx652\compile_commands.json"
if (-not (Test-Path $Cc57) -or -not (Test-Path $Cc652)) {
    throw "Missing compile_commands.json. Run .\build_and_run.ps1 first."
}

# Locate machine-local license settings (kept outside source control)
$LicCandidates = @(
    (Join-Path $DemoRoot "parasoft\license.local.properties"),
    "C:\Projects\MLM-training\cli\license.local.properties"
)
$LicFile = $LicCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $LicFile) {
    throw "No license.local.properties found. Create parasoft\license.local.properties with your DTP/License Server settings."
}

$MergedSettings = Join-Path $env:TEMP "scd-tx-parasoft-settings.properties"
@(
    "parasoft.eula.accepted=true",
    "cpptest.report.csv.enabled=true",
    "console.verbosity.level=low",
    (Get-Content $LicFile -Raw).Trim()
) | Set-Content $MergedSettings -Encoding ASCII

$Rep57  = Join-Path $DemoRoot "reports\parasoft_tx57_$Scope"
$Rep652 = Join-Path $DemoRoot "reports\parasoft_tx652_$Scope"
New-Item -ItemType Directory -Force -Path $Rep57, $Rep652 | Out-Null

$KeyIncludes = @(
    "-include", "*/demo_app.c",
    "-include", "*/tx_thread_stack_analyze.c",
    "-include", "*/tx_byte_pool_search.c",
    "-include", "*/tx_mutex_get.c",
    "-include", "*/tx_thread_create.c"
)

$KernelIncludes = @(
    "-include", "*/tx_*.c",
    "-include", "*/txe_*.c"
)

function Invoke-ParasoftScan([string]$Label, [string]$CompileDb, [string]$OutDir, [string]$CsvPath) {
    Write-Host "`n=== Parasoft C/C++test: $Label ($Config, scope=$Scope) ===" -ForegroundColor Cyan
    $args = @(
        "-config", $Config,
        "-compiler", $Compiler,
        "-localsettings", $MergedSettings,
        "-input", $CompileDb,
        "-report", $OutDir,
        "-property", "cpptest.report.csv.file=$CsvPath"
    )
    if ($Scope -eq "key") {
        $args += $KeyIncludes
    } elseif ($Scope -eq "kernel") {
        $args += $KernelIncludes
    }

    & $Cli @args | Out-Host
    $code = $LASTEXITCODE
    if ($code -eq 134) {
        throw "Parasoft license activation failed (exit 134). Renew the DTP license on https://localhost:8443 or update parasoft\license.local.properties."
    }
    if ($code -ne 0) {
        throw "cpptestcli exited with code $code for $Label."
    }
}

$Csv57  = Join-Path $Rep57  "report.csv"
$Csv652 = Join-Path $Rep652 "report.csv"

Invoke-ParasoftScan "ThreadX 5.7 (RV32)"           $Cc57  $Rep57  $Csv57
Invoke-ParasoftScan "Eclipse ThreadX 6.5.2 (RV32)" $Cc652 $Rep652 $Csv652

Write-Host "`n=== Side-by-Side Parasoft Summary ($Config, scope=$Scope) ===" -ForegroundColor Green
foreach ($entry in @(
    @{ Name = "ThreadX 5.7";           Csv = $Csv57;  Html = (Join-Path $Rep57  "report.html") },
    @{ Name = "Eclipse ThreadX 6.5.2"; Csv = $Csv652; Html = (Join-Path $Rep652 "report.html") }
)) {
    $rows = @()
    if (Test-Path $entry.Csv) {
        $rows = @(Import-Csv $entry.Csv)
    }
    $appCount    = @($rows | Where-Object { $_.File -like "*demo_app.c" }).Count
    $kernelCount = $rows.Count - $appCount
    $voidCasts   = @($rows | Where-Object { $_.File -notlike "*demo_app.c" -and $_.Message -like "Pointer to void type*" }).Count
    Write-Host ("  {0,-22} | Total: {1,4} | demo_app.c: {2,3} | Kernel: {3,4} | Kernel void* casts: {4,3} | {5}" -f `
        $entry.Name, $rows.Count, $appCount, $kernelCount, $voidCasts, $entry.Html)
}

if ($OpenReports) {
    foreach ($h in @((Join-Path $Rep57 "report.html"), (Join-Path $Rep652 "report.html"))) {
        if (Test-Path $h) { Start-Process $h }
    }
}
