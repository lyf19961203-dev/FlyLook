<#
.SYNOPSIS
    Clean headless uninstaller for Fly Picture (removes HKCU bindings, CLSIDs, and deployed binaries).
#>
[CmdletBinding()]
param(
    [switch]$NoRefresh
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

$candidates = @(
    (Join-Path $env:LOCALAPPDATA "FlyPicture\FlyPicture.exe"),
    (Join-Path $RepoRoot "build\FlyPicture.exe"),
    (Join-Path $RepoRoot "FlyPicture.exe")
)
$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $exe) {
    Write-Warning "FlyPicture.exe not found. Nothing to uninstall."
    exit 0
}

$argsList = @("--uninstall")
if ($NoRefresh) { $argsList += "--no-refresh" }

Write-Host "[Fly Picture] Uninstalling via $exe $($argsList -join ' ') ..." -ForegroundColor Cyan
$proc = Start-Process -FilePath $exe -ArgumentList $argsList -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    throw "FlyPicture.exe --uninstall exited with code $($proc.ExitCode)"
}

Write-Host "[Fly Picture] Uninstalled cleanly. System associations and designer apps remain untouched." -ForegroundColor Green
