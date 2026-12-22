<#
.SYNOPSIS
  Launch Parasoft C/C++test 2026.2 Eclipse IDE directly on the SCD ThreadX 6.5.2 workspace.
#>
$ErrorActionPreference = "Stop"
$EclipseExe = "C:\parasoft-standalone-2026_2\cpptest\ide\eclipse\eclipse.exe"
$Workspace  = "C:\Projects\SCD-TX\eclipse-workspace"

if (-not (Test-Path $EclipseExe)) {
    throw "Parasoft Eclipse not found at '$EclipseExe'."
}
Start-Process -FilePath $EclipseExe -ArgumentList @("-data", $Workspace)
