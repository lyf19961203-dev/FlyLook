<#
.SYNOPSIS
    Builds FlyLook (FlyLook.dll + FlyLook.exe) and creates dist\FlyLook-<Version>-win64.zip.
.DESCRIPTION
    Zero-Visual-Studio build powered by Zig (zig c++ & zig rc).
#>
[CmdletBinding()]
param(
    [string]$Version = "",
    [string]$ZigPath = "",
    [switch]$Launch
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$SrcDir   = Join-Path $RepoRoot "src"
$BuildDir = Join-Path $RepoRoot "build"
$DistDir  = Join-Path $RepoRoot "dist"

if (-not $Version) {
    $appSrc = Get-Content (Join-Path $SrcDir "FlyLookApp.cpp") -Raw -Encoding UTF8
    if ($appSrc -match 'kAppVersion\s*=\s*L"(v[0-9]+\.[0-9]+\.[0-9]+[^"]*)"') {
        $Version = $Matches[1]
    } else {
        throw "Could not auto-detect kAppVersion from src\FlyLookApp.cpp. Pass -Version explicitly."
    }
}
Write-Host "[FlyLook] Version: $Version" -ForegroundColor Cyan

function Resolve-ZigExe {
    param([string]$ExplicitPath)
    if ($ExplicitPath -and (Test-Path $ExplicitPath)) { return $ExplicitPath }
    $cmd = Get-Command zig -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    $wingetRoot = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-Path $wingetRoot) {
        $found = Get-ChildItem -Path $wingetRoot -Filter "zig.exe" -Recurse -ErrorAction SilentlyContinue |
                 Sort-Object FullName -Descending | Select-Object -First 1
        if ($found) { return $found.FullName }
    }
    throw "Zig compiler not found. Install via 'winget install zig.zig' or pass -ZigPath."
}

$Zig = Resolve-ZigExe -ExplicitPath $ZigPath
Write-Host "[FlyLook] Using Zig: $Zig" -ForegroundColor Cyan
& $Zig version

New-Item -ItemType Directory -Force $BuildDir | Out-Null
New-Item -ItemType Directory -Force $DistDir  | Out-Null

# 1. Compile Win32 resources (.rc -> .res)
$DllRes = Join-Path $BuildDir "FlyLookDll.res"
$AppRes = Join-Path $BuildDir "FlyLookApp.res"

Write-Host "[1/4] Compiling Win32 resources..." -ForegroundColor Cyan
& $Zig rc /nologo /c 65001 /i $SrcDir /fo $DllRes (Join-Path $SrcDir "FlyLookDll.rc")
if ($LASTEXITCODE -ne 0) { throw "Failed to compile FlyLookDll.rc" }

& $Zig rc /nologo /c 65001 /i $SrcDir /fo $AppRes (Join-Path $SrcDir "FlyLookApp.rc")
if ($LASTEXITCODE -ne 0) { throw "Failed to compile FlyLookApp.rc" }

# Close running FlyLook.exe BEFORE linking FlyLook.dll so neither DLL nor EXE is locked!
if (Get-Process FlyLook -ErrorAction SilentlyContinue) {
    taskkill /F /IM FlyLook.exe 2>$null | Out-Null
    Start-Sleep -Milliseconds 200
}

# 2. Build 64-bit native Shell Extension & HD Render Engine DLL (FlyLook.dll)
$OutDll = Join-Path $BuildDir "FlyLook.dll"
Write-Host "[2/4] Building FlyLook.dll (x64, zero-dependency C++17)..." -ForegroundColor Cyan
& $Zig c++ `
    -target x86_64-windows-gnu `
    -std=c++17 -shared -O2 -s `
    (Join-Path $SrcDir "FlyLook.cpp") `
    (Join-Path $SrcDir "FlyLook.def") `
    $DllRes `
    -o $OutDll `
    -lole32 -lshlwapi -lwindowscodecs -ld3d11 -ld2d1 -ldwrite -lgdi32 -luser32 -ladvapi32 -luuid
if ($LASTEXITCODE -ne 0) { throw "Failed to build FlyLook.dll" }

# 3. Build 64-bit Apple-Minimalist Direct2D Control Panel, Installer & Spacebar Viewer (FlyLook.exe)
$OutExe = Join-Path $BuildDir "FlyLook.exe"
Write-Host "[3/4] Building FlyLook.exe (x64, Direct2D + DirectWrite GUI & Spacebar Preview)..." -ForegroundColor Cyan
& $Zig c++ `
    -target x86_64-windows-gnu `
    -std=c++17 -municode -O2 -s `
    "-Wl,--subsystem,windows" `
    (Join-Path $SrcDir "FlyLookApp.cpp") `
    $AppRes `
    -o $OutExe `
    -lole32 -loleaut32 -lcomctl32 -lcomdlg32 -lshell32 -lshlwapi -lgdi32 -lmsimg32 -ldwmapi -ld2d1 -ldwrite -lwindowscodecs -lwinhttp -luser32 -ladvapi32 -luuid
if ($LASTEXITCODE -ne 0) { throw "Failed to build FlyLook.exe" }

# Verify FlyLook.exe is true GUI subsystem (2 = IMAGE_SUBSYSTEM_WINDOWS_GUI, zero console popup)
$exeBytes = [System.IO.File]::ReadAllBytes($OutExe)
$peOffset = [BitConverter]::ToInt32($exeBytes, 0x3C)
$subsys   = [BitConverter]::ToUInt16($exeBytes, $peOffset + 24 + 68)
if ($subsys -ne 2) { throw "FlyLook.exe PE subsystem is $subsys (expected 2 = WINDOWS_GUI)" }

# 4. Package release ZIP
$ZipName = "FlyLook-$Version-win64.zip"
$ZipPath = Join-Path $DistDir $ZipName
$StageDir = Join-Path $BuildDir "stage_zip"
if (Test-Path $StageDir) { Remove-Item $StageDir -Recurse -Force }
New-Item -ItemType Directory -Force $StageDir | Out-Null

Copy-Item $OutExe                              (Join-Path $StageDir "FlyLook.exe") -Force
Copy-Item $OutDll                              (Join-Path $StageDir "FlyLook.dll") -Force
Copy-Item (Join-Path $RepoRoot "README.md")    (Join-Path $StageDir "README.md")   -Force
Copy-Item (Join-Path $RepoRoot "LICENSE")      (Join-Path $StageDir "LICENSE")     -Force

if (Test-Path $ZipPath) { Remove-Item $ZipPath -Force }
Write-Host "[4/4] Packaging $ZipName ..." -ForegroundColor Cyan
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipPath -CompressionLevel Optimal
Remove-Item $StageDir -Recurse -Force

$dllInfo = Get-Item $OutDll
$exeInfo = Get-Item $OutExe
$zipInfo = Get-Item $ZipPath
Write-Host ""
Write-Host "Build succeeded!" -ForegroundColor Green
Write-Host ("  FlyLook.dll : {0:N1} KB" -f ($dllInfo.Length / 1KB))
Write-Host ("  FlyLook.exe : {0:N1} KB" -f ($exeInfo.Length / 1KB))
Write-Host ("  Release ZIP : {0} ({1:N1} KB)" -f $zipInfo.FullName, ($zipInfo.Length / 1KB))

if ($Launch) {
    if (Get-Process FlyLook -ErrorAction SilentlyContinue) {
        taskkill /F /IM FlyLook.exe 2>$null | Out-Null
        Start-Sleep -Milliseconds 150
    }
    Start-Process $OutExe
    Write-Host "  Launched    : $OutExe" -ForegroundColor Green
}
