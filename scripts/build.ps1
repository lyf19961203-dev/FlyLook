<#
.SYNOPSIS
    Builds Fly Picture (FlyPicture.dll + FlyPicture.exe) and creates dist\FlyPicture-<Version>-win64.zip.
.DESCRIPTION
    Zero-Visual-Studio build powered by Zig (zig c++ & zig rc).
#>
[CmdletBinding()]
param(
    [string]$Version = "v1.0.0",
    [string]$ZigPath = ""
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$SrcDir   = Join-Path $RepoRoot "src"
$BuildDir = Join-Path $RepoRoot "build"
$DistDir  = Join-Path $RepoRoot "dist"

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
Write-Host "[Fly Picture] Using Zig: $Zig" -ForegroundColor Cyan
& $Zig version

New-Item -ItemType Directory -Force $BuildDir | Out-Null
New-Item -ItemType Directory -Force $DistDir  | Out-Null

# 1. Compile Win32 resources (.rc -> .res)
$DllRes = Join-Path $BuildDir "FlyPictureDll.res"
$AppRes = Join-Path $BuildDir "FlyPictureApp.res"

Write-Host "[1/4] Compiling Win32 resources..." -ForegroundColor Cyan
& $Zig rc /nologo /c 65001 /i $SrcDir /fo $DllRes (Join-Path $SrcDir "FlyPictureDll.rc")
if ($LASTEXITCODE -ne 0) { throw "Failed to compile FlyPictureDll.rc" }

& $Zig rc /nologo /c 65001 /i $SrcDir /fo $AppRes (Join-Path $SrcDir "FlyPictureApp.rc")
if ($LASTEXITCODE -ne 0) { throw "Failed to compile FlyPictureApp.rc" }

# 2. Build 64-bit native Shell Extension DLL (FlyPicture.dll)
$OutDll = Join-Path $BuildDir "FlyPicture.dll"
Write-Host "[2/4] Building FlyPicture.dll (x64, zero-dependency C++17)..." -ForegroundColor Cyan
& $Zig c++ `
    -target x86_64-windows-gnu `
    -std=c++17 -shared -O2 -s `
    (Join-Path $SrcDir "FlyPicture.cpp") `
    (Join-Path $SrcDir "FlyPicture.def") `
    $DllRes `
    -o $OutDll `
    -lole32 -lshlwapi -lwindowscodecs -ld3d11 -ld2d1 -lgdi32 -luser32 -ladvapi32 -luuid
if ($LASTEXITCODE -ne 0) { throw "Failed to build FlyPicture.dll" }

# 3. Build 64-bit native Win32 DPI-aware Control Panel & Installer (FlyPicture.exe)
$OutExe = Join-Path $BuildDir "FlyPicture.exe"
Write-Host "[3/4] Building FlyPicture.exe (x64, native Win32 GUI + CLI)..." -ForegroundColor Cyan
& $Zig c++ `
    -target x86_64-windows-gnu `
    -std=c++17 -municode -O2 -s `
    "-Wl,--subsystem,windows" `
    (Join-Path $SrcDir "FlyPictureApp.cpp") `
    $AppRes `
    -o $OutExe `
    -lole32 -loleaut32 -lcomctl32 -lshell32 -lshlwapi -lgdi32 -lmsimg32 -ldwmapi -luser32 -ladvapi32 -luuid
if ($LASTEXITCODE -ne 0) { throw "Failed to build FlyPicture.exe" }

# Verify FlyPicture.exe is true GUI subsystem (2 = IMAGE_SUBSYSTEM_WINDOWS_GUI, zero console popup)
$exeBytes = [System.IO.File]::ReadAllBytes($OutExe)
$peOffset = [BitConverter]::ToInt32($exeBytes, 0x3C)
$subsys   = [BitConverter]::ToUInt16($exeBytes, $peOffset + 24 + 68)
if ($subsys -ne 2) { throw "FlyPicture.exe PE subsystem is $subsys (expected 2 = WINDOWS_GUI)" }

# 4. Package release ZIP
$ZipName = "FlyPicture-$Version-win64.zip"
$ZipPath = Join-Path $DistDir $ZipName
$StageDir = Join-Path $BuildDir "stage_zip"
if (Test-Path $StageDir) { Remove-Item $StageDir -Recurse -Force }
New-Item -ItemType Directory -Force $StageDir | Out-Null

Copy-Item $OutExe                                  (Join-Path $StageDir "FlyPicture.exe") -Force
Copy-Item $OutDll                                  (Join-Path $StageDir "FlyPicture.dll") -Force
Copy-Item (Join-Path $RepoRoot "README.md")        (Join-Path $StageDir "README.md")      -Force
Copy-Item (Join-Path $RepoRoot "LICENSE")          (Join-Path $StageDir "LICENSE")        -Force

if (Test-Path $ZipPath) { Remove-Item $ZipPath -Force }
Write-Host "[4/4] Packaging $ZipName ..." -ForegroundColor Cyan
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipPath -CompressionLevel Optimal
Remove-Item $StageDir -Recurse -Force

$dllInfo = Get-Item $OutDll
$exeInfo = Get-Item $OutExe
$zipInfo = Get-Item $ZipPath
Write-Host ""
Write-Host "Build succeeded!" -ForegroundColor Green
Write-Host ("  FlyPicture.dll : {0:N1} KB" -f ($dllInfo.Length / 1KB))
Write-Host ("  FlyPicture.exe : {0:N1} KB" -f ($exeInfo.Length / 1KB))
Write-Host ("  Release ZIP    : {0} ({1:N1} KB)" -f $zipInfo.FullName, ($zipInfo.Length / 1KB))
