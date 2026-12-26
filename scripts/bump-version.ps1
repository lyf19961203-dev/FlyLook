# FlyLook Windows version bump helper.
# Usage:
#   powershell -ExecutionPolicy Bypass -File "scripts/bump-version.ps1" -Version 1.9.8
#   powershell -ExecutionPolicy Bypass -File "scripts/bump-version.ps1" -Version 1.9.8 -DryRun

param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$newVer = $Version.Trim().TrimStart("v", "V")
if ($newVer -notmatch '^\d+\.\d+\.\d+$') {
    throw "版本号格式无效：$Version（请使用 x.y.z 格式，例如 1.9.8）"
}

$parts = $newVer.Split(".")
$newComma = "$($parts[0]),$($parts[1]),$($parts[2]),0"
$newDot4 = "$newVer.0"

$appCpp = Join-Path $root "src\FlyLookApp.cpp"
$appText = [IO.File]::ReadAllText($appCpp, [Text.Encoding]::UTF8)
if ($appText -notmatch 'kAppVersion\s*=\s*L"v(\d+\.\d+\.\d+)"') {
    throw "无法从 $appCpp 读取当前版本号"
}
$oldVer = $Matches[1]
$oldParts = $oldVer.Split(".")
$oldComma = "$($oldParts[0]),$($oldParts[1]),$($oldParts[2]),0"
$oldDot4 = "$oldVer.0"

if ($oldVer -eq $newVer) {
    Write-Host "当前已是 v$newVer，无需修改。" -ForegroundColor Yellow
    exit 0
}

Write-Host ("Bumping FlyLook Windows version: v{0} -> v{1}{2}" -f $oldVer, $newVer, $(if ($DryRun) { " (DryRun)" } else { "" })) -ForegroundColor Cyan

$targets = @(
    @{ Path = "src\FlyLookApp.cpp";    Pairs = @(,@("L`"v$oldVer`"", "L`"v$newVer`"")) }
    @{ Path = "src\FlyLookApp.rc";     Pairs = @(@($oldComma, $newComma), @("`"$oldDot4\0`"", "`"$newDot4\0`""), @("`"$oldVer\0`"", "`"$newVer\0`"")) }
    @{ Path = "src\FlyLookDll.rc";     Pairs = @(@($oldComma, $newComma), @("`"$oldDot4\0`"", "`"$newDot4\0`""), @("`"$oldVer\0`"", "`"$newVer\0`"")) }
    @{ Path = "src\FlyQuickPreview.h"; Pairs = @(,@("FlyLook/$oldVer", "FlyLook/$newVer")) }
    @{ Path = "docs\version.json";     Pairs = @(,@("v$oldVer", "v$newVer")) }
    @{ Path = "docs\index.html";       Pairs = @(,@("v$oldVer", "v$newVer")) }
    @{ Path = "README.md";             Pairs = @(,@("FlyLook-v$oldVer-win64.zip", "FlyLook-v$newVer-win64.zip")) }
    @{ Path = "README_EN.md";          Pairs = @(,@("FlyLook-v$oldVer-win64.zip", "FlyLook-v$newVer-win64.zip")) }
)

foreach ($t in $targets) {
    $full = Join-Path $root $t.Path
    if (-not (Test-Path $full)) {
        Write-Host "  [SKIP] $($t.Path) (not found)" -ForegroundColor DarkGray
        continue
    }
    $text = [IO.File]::ReadAllText($full, [Text.Encoding]::UTF8)
    $updated = $text
    $hits = 0
    foreach ($pair in $t.Pairs) {
        $from = $pair[0]
        $to = $pair[1]
        $count = ([regex]::Matches($updated, [regex]::Escape($from))).Count
        if ($count -gt 0) {
            $updated = $updated.Replace($from, $to)
            $hits += $count
        }
    }
    if ($hits -gt 0) {
        if (-not $DryRun) {
            [IO.File]::WriteAllText($full, $updated, (New-Object System.Text.UTF8Encoding($false)))
        }
        Write-Host ("  [OK]   {0} ({1}处)" -f $t.Path, $hits) -ForegroundColor Green
    } else {
        Write-Host ("  [WARN] {0} (未匹配到 v{1})" -f $t.Path, $oldVer) -ForegroundColor Yellow
    }
}

# Add CHANGELOG.md heading if missing
$changelog = Join-Path $root "CHANGELOG.md"
if (Test-Path $changelog) {
    $clText = [IO.File]::ReadAllText($changelog, [Text.Encoding]::UTF8)
    $heading = "## [v$newVer] - $(Get-Date -Format 'yyyy-MM-dd')"
    if ($clText -notmatch [regex]::Escape("## [v$newVer]")) {
        $marker = "## [v$oldVer]"
        if ($clText.Contains($marker)) {
            $stub = "$heading`r`n`r`n### Added & Improved`r`n- TBD`r`n`r`n$marker"
            $clUpdated = $clText.Replace($marker, $stub)
            if (-not $DryRun) {
                [IO.File]::WriteAllText($changelog, $clUpdated, (New-Object System.Text.UTF8Encoding($false)))
            }
            Write-Host "  [OK]   CHANGELOG.md (新增 $heading 占位)" -ForegroundColor Green
        }
    }
}

if (-not $DryRun) {
    Write-Host "`n完成！下一步运行 scripts/build.ps1 重新编译打包。" -ForegroundColor Cyan
}
