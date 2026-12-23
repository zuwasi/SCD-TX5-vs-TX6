<#
.SYNOPSIS
  Launch Parasoft C/C++test Professional 2026.2 Eclipse IDE on the SCD ThreadX 6.5.2 workspace.
#>
$ErrorActionPreference = "Stop"
$CppTestExe = "C:\parasoft-standalone-2026_2\cpptest\cpptest.exe"
$Workspace  = "C:\Projects\SCD-TX\eclipse-workspace"

if (-not (Test-Path $CppTestExe)) {
    throw "Parasoft C/C++test launcher not found at '$CppTestExe'."
}
Start-Process -FilePath $CppTestExe -ArgumentList @("-data", $Workspace) -WorkingDirectory "C:\parasoft-standalone-2026_2\cpptest"
