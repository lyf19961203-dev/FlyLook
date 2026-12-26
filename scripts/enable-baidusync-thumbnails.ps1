# Requires Administrator (UAC) once to register FlyLook as ThumbnailProvider for BaiduSyncdisk SyncRootManager.
# Usage (Run as Administrator):
#   powershell -ExecutionPolicy Bypass -File "d:\flylook\FlyPicture\scripts\enable-baidusync-thumbnails.ps1"
# To undo:
#   powershell -ExecutionPolicy Bypass -File "d:\flylook\FlyPicture\scripts\enable-baidusync-thumbnails.ps1" -Undo

param([switch]$Undo)

$ErrorActionPreference = "Stop"
$clsid = "{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D312}"
$syncRootBase = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\SyncRootManager"

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host "请右键使用【管理员身份】运行此脚本！" -ForegroundColor Red
    exit 1
}

$targets = Get-ChildItem $syncRootBase -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like "BaiduSyncStorageProvider*" }
if (-not $targets) {
    Write-Host "未找到 BaiduSyncStorageProvider SyncRoot 注册项。" -ForegroundColor Yellow
    exit 1
}

foreach ($t in $targets) {
    if ($Undo) {
        Remove-ItemProperty -Path $t.PSPath -Name "ThumbnailProvider" -ErrorAction SilentlyContinue
        Write-Host "已还原（移除 ThumbnailProvider）：$($t.PSChildName)" -ForegroundColor Green
    } else {
        # Also mirror CLSID in HKLM so isolated surrogate/dllhost running under any context can resolve it
        $dll = "$env:LOCALAPPDATA\FlyLook\FlyLook.dll"
        $clsidKey = "HKLM:\SOFTWARE\Classes\CLSID\$clsid"
        New-Item -Path "$clsidKey\InprocServer32" -Force | Out-Null
        Set-ItemProperty -Path $clsidKey -Name "(default)" -Value "FlyLook Universal Thumbnail Provider"
        Set-ItemProperty -Path "$clsidKey\InprocServer32" -Name "(default)" -Value $dll
        Set-ItemProperty -Path "$clsidKey\InprocServer32" -Name "ThreadingModel" -Value "Both"

        Set-ItemProperty -Path $t.PSPath -Name "ThumbnailProvider" -Value $clsid
        Write-Host "已为百度网盘同步盘启用 FlyLook 高清缩略图（含右侧详细信息面板 >256px）：$($t.PSChildName)" -ForegroundColor Green
    }
}

Write-Host "正在重启 Explorer 使配置立即生效..."
Stop-Process -Name explorer -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 1
Start-Process explorer.exe
Write-Host "完成！" -ForegroundColor Cyan
