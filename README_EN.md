<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Ultra-fast, zero-dependency Windows Explorer thumbnail engine, Lossless Vector GPU Viewer, PDF Page Organizer & CAD Preview (~439 KB).</b></p>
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

- **Lossless Infinite Vector Zoom & 1600% Zero-Black-Screen Viewer**: Viewport source-rect cropping fixes high-zoom black screens up to `1600%`, while `.ai`, `.pdf`, `.svg`, and `.dxf` re-render mathematically sharp vector tiles for any zoomed viewport.
- **Multi-Page PDF Drag-to-Reorder & Delete Organizer**: Drag page cards to reorder, hover to delete, undo with `Ctrl+Z`, and save losslessly via ISO 32000-1 incremental updates (`Save As` or `Overwrite`).
- **Native CAD Preview (`.dwg` / `.dxf` / `.dwf`)**: Zero-dependency AutoCAD DWG embedded preview parser + pure C++ Direct2D ASCII DXF vector renderer + DWF support, totaling **26 formats**.
- **Resizable Fluid Multi-Theme UI & In-App Hot-Updater**: Free-resize responsive settings window with 3 curated themes (`Atelier`, `Apple Light`, `Studio Dark`) + `Auto`, one-click in-app WinHTTP hot-updates, and a direct `Settings` button right inside the viewer bar.
- **Decoupled Hook Micro-Thread + 4-Thread Parallel GPU Gallery**: `< 0.05 ms` Spacebar hook thread + `~2 MB` idle tray footprint + zero external dependencies (`FlyLook.exe` + `FlyLook.dll`, ~439 KB zipped).

<div align="center">
  <img src="assets/themes-preview.png" alt="FlyLook Themes: Atelier, Apple Light, Studio Dark" width="840" />
  <br /><br />
  <img src="assets/pdf-organizer-preview.png" alt="FlyLook PDF Page Organizer" width="760" />
  <br /><br />
  <img src="assets/folder-preview.png" alt="FlyLook Folder Grid Quick Preview" width="760" />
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

## Code Signing & Privacy Policy

Free code signing is provided by [SignPath.io](https://signpath.io), with certificates by the [SignPath Foundation](https://signpath.org). FlyLook collects zero telemetry or user data; all rendering and PDF editing runs 100% locally. See [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md) for full details.

---

## License

Released under the [MIT License](LICENSE).
