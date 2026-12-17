<#
.SYNOPSIS
    Headless one-click installer for Fly Picture (Windows 10/11 x64, per-user HKCU).
#>
[CmdletBinding()]
param(
    [switch]$NoRefresh
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

$candidates = @(
    (Join-Path $RepoRoot "build\FlyPicture.exe"),
    (Join-Path $RepoRoot "FlyPicture.exe"),
    (Join-Path $PSScriptRoot "FlyPicture.exe")
)
$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1

if (-not $exe) {
    Write-Host "[Fly Picture] Binary not found. Running scripts\build.ps1 first..." -ForegroundColor Cyan
    & (Join-Path $PSScriptRoot "build.ps1")
    $exe = Join-Path $RepoRoot "build\FlyPicture.exe"
}

$argsList = @("--install")
if ($NoRefresh) { $argsList += "--no-refresh" }

Write-Host "[Fly Picture] Installing via $exe $($argsList -join ' ') ..." -ForegroundColor Cyan
$proc = Start-Process -FilePath $exe -ArgumentList $argsList -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    throw "FlyPicture.exe --install exited with code $($proc.ExitCode)"
}

Write-Host "[Fly Picture] Installed successfully! Open File Explorer to enjoy instant designer thumbnails." -ForegroundColor Green
