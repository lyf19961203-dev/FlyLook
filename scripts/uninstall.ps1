<#
.SYNOPSIS
    Clean headless uninstaller for FlyLook (removes HKCU bindings, CLSIDs, tray auto-start, and deployed binaries).
#>
[CmdletBinding()]
param(
    [switch]$NoRefresh
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

$candidates = @(
    (Join-Path $env:LOCALAPPDATA "FlyLook\FlyLook.exe"),
    (Join-Path $RepoRoot "build\FlyLook.exe"),
    (Join-Path $RepoRoot "FlyLook.exe")
)
$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $exe) {
    Write-Warning "FlyLook.exe not found. Nothing to uninstall."
    exit 0
}

$argsList = @("--uninstall")
if ($NoRefresh) { $argsList += "--no-refresh" }

Write-Host "[FlyLook] Uninstalling via $exe $($argsList -join ' ') ..." -ForegroundColor Cyan
$proc = Start-Process -FilePath $exe -ArgumentList $argsList -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    throw "FlyLook.exe --uninstall exited with code $($proc.ExitCode)"
}

Write-Host "[FlyLook] Uninstalled cleanly. System associations and designer apps remain untouched." -ForegroundColor Green
