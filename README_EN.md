<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Ultra-fast, zero-dependency Windows Explorer thumbnail engine, GPU Direct2D Spacebar Viewer & In-App Hot-Updater for 23 formats (~394 KB).</b></p>
  <p>
    <a href="README.md">简体中文</a> ·
    <a href="#quick-start">Quick Start</a> ·
    <a href="#supported-formats">Supported Formats</a> ·
    <a href="#benchmarks">Benchmarks</a> ·
    <a href="#build-from-source">Build from Source</a> ·
    <a href="CHANGELOG.md">Changelog</a>
  </p>
  <p>
    <img alt="Platform" src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-007AFF?style=flat-square" />
    <img alt="Dependencies" src="https://img.shields.io/badge/Dependencies-Zero-34C759?style=flat-square" />
    <img alt="License" src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" />
    <img alt="Language" src="https://img.shields.io/badge/C%2B%2B17-Direct2D%20Native-orange?style=flat-square" />
  </p>
</div>

---

## Highlights

**FlyLook** is a lightweight, native C++17 / Direct2D Windows Shell thumbnail engine and macOS-inspired Spacebar HD Quick Preview suite crafted for graphic, UI, print, and 3D designers:

- **Decoupled Hook Micro-Thread + Full GPU Direct2D Viewer & 4-Thread Gallery**: Global Spacebar hook runs on a dedicated zero-UI thread (`< 0.05 ms`, immune to Windows hook timeouts); viewer and 4-worker parallel folder gallery run on Direct2D VRAM textures with instant memory release on close (`~1.9 MB` idle tray RAM).
- **In-App Check for Updates & Zero-Downtime Hot-Updater**: Native `WinHTTP` version checker with one-click NTFS atomic hot-swap (replaces running `FlyLook.exe` & Explorer-locked `FlyLook.dll` with zero UAC prompts and zero Adobe app interruption).
- **Taste × Apple Multi-Theme UI & High-Frequency Collapsible Format Drawer**: 3 curated designer themes (`Atelier Warm Paper`, `Apple Light`, `Studio Darkroom`) + `Auto` follow-system, showing the top 4 raster images (`JPG / PNG / WebP / GIF`) + top 4 designer formats (`AI / PSD / PDF / SVG`) on home and tucking 15 specialized formats into an expandable drawer.
- **Official Double-Click Viewer & Native Cached ICC Color Management**: Registered under Windows `RegisteredApplications` for 16 image formats with smart two-tier precision (instant screen-fit + lazy true 1:1 native upgrade on zoom `> 100%`) and globally cached Windows `mscms.dll` / WIC `IWICColorTransform` color management.
- **Truly Zero External Dependencies**: No Ghostscript, no ImageMagick, no .NET, no Electron, no VC++ Redistributable — just `FlyLook.exe` + `FlyLook.dll` (~394 KB zipped).

<div align="center">
  <img src="assets/themes-preview.png" alt="FlyLook Themes: Atelier, Apple Light, Studio Dark" width="840" />
  <br /><br />
  <img src="assets/folder-preview.png" alt="FlyLook Folder Grid Quick Preview" width="760" />
  <br /><br />
  <img src="assets/viewer-preview.png" alt="FlyLook Spacebar HD Quick Preview" width="760" />
</div>

---

## Quick Start

1. Download the latest `FlyLook-vX.Y.Z-win64.zip` from [Releases](../../releases) and extract it.
2. Double-click **`FlyLook.exe`** and click **Install / Apply**.

Headless CLI flags:
```powershell
.\FlyLook.exe --install
.\FlyLook.exe --refresh
.\FlyLook.exe --preview "poster.ai"
.\FlyLook.exe --uninstall
```

---

## Build from Source

Only [Zig](https://ziglang.org/) is required:

```powershell
winget install zig.zig
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1
```

---

## License

Released under the [MIT License](LICENSE).
