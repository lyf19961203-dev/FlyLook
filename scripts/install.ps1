<#
.SYNOPSIS
    Headless one-click installer for FlyLook (Windows 10/11 x64, per-user HKCU).
#>
[CmdletBinding()]
param(
    [switch]$NoRefresh
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

$candidates = @(
    (Join-Path $RepoRoot "build\FlyLook.exe"),
    (Join-Path $RepoRoot "FlyLook.exe"),
    (Join-Path $PSScriptRoot "FlyLook.exe")
)
$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $exe) {
    Write-Host "[FlyLook] Binary not found. Running scripts\build.ps1 first..." -ForegroundColor Cyan
    & (Join-Path $PSScriptRoot "build.ps1")
    $exe = Join-Path $RepoRoot "build\FlyLook.exe"
}

$argsList = @("--install")
if ($NoRefresh) { $argsList += "--no-refresh" }

Write-Host "[FlyLook] Installing via $exe $($argsList -join ' ') ..." -ForegroundColor Cyan
$proc = Start-Process -FilePath $exe -ArgumentList $argsList -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    throw "FlyLook.exe --install exited with code $($proc.ExitCode)"
}

Write-Host "[FlyLook] Installed successfully! Press Space in File Explorer to preview artwork instantly." -ForegroundColor Green
