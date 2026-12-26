<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Ultra-fast, zero-dependency Windows Explorer thumbnail engine, Lossless Vector GPU Viewer, Multi-PDF Merger & CAD Preview (~510 KB).</b></p>
  <p>
    <a href="https://lyf19961203-dev.github.io/FlyLook/">Official Site &amp; Demo</a> ·
    <a href="README.md">简体中文</a> ·
    <a href="#quick-start">Quick Start</a> ·
    <a href="#highlights">Highlights</a> ·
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

## 15-Second Demo & Visual Showcase

> 🎬 **15s Demo Video (BGM + UI SFX)**: [**Watch Online on Official Page**](https://lyf19961203-dev.github.io/FlyLook/#demo) · or view [`FlyLook_Demo_BGM_1080p.mp4`](docs/assets/FlyLook_Demo_BGM_1080p.mp4)

<div align="center">
  <img src="assets/01_hero_spacebar_preview.png" alt="Spacebar 0.1s HD Vector Preview across 26 formats" width="840" />
  <br /><br />
  <img src="assets/02_folder_gallery_psd.png" alt="4-Thread Parallel Folder Gallery & ICC Color Management" width="840" />
  <br /><br />
  <img src="assets/03_pdf_organizer.png" alt="Lossless Multi-PDF Merge, Drag-to-Reorder & Page Deletion" width="840" />
  <br /><br />
  <img src="assets/04_themes_lightweight.png" alt="Three Designer Themes & ~510 KB Lightweight Control Panel" width="840" />
</div>

---

## Highlights

**FlyLook** is a lightweight, native C++17 / Direct2D Windows Shell thumbnail engine and macOS-inspired Spacebar HD Quick Preview suite crafted for graphic, UI, print, and CAD designers:

- **Illustrator Freeform Gradients (`/ShadingType 4–7`) & True Transparent Canvas**: Promotes Apache-2.0 **Google PDFium** (`pdfium.dll`, fetched once on-demand) to primary rendering engine, faithfully preserving Illustrator freeform gradients and transparent canvas checkerboards while supporting stripped Windows 10 / LTSC builds.
- **Lossless Infinite Vector Zoom (up to `50000%` / `500×`)**: Viewport source-rect cropping eliminates high-zoom black screens, while `.dwg`, `.dxf`, `.ai`, `.pdf`, and `.svg` re-render mathematically sharp vector tiles up to `50000%` (rasters up to `1600%`).
- **Lossless Multi-PDF Merge, Drag-Reorder & Unsaved Edit Guard**: Right-click or drag-and-drop additional `.pdf` files directly into the viewer to merge, reorder across documents, rotate, delete, undo (`Ctrl+Z`), and save losslessly with an unsaved-changes guard before closing or leaving.
- **Multi-Artboard Overview, Auto-Synced Sidebar & Smart Navigation**: Multi-artboard `.ai` files open directly in Overview (`Ctrl`/Arrow/Numpad selectable); single-page view opens the auto-scrolling right page sidebar with a left-edge collapse handle; clicking blank stage space returns to Overview.
- **Native CAD Preview (`.dwg` / `.dxf` / `.dwf`) & 26 Formats**: Zero-dependency AutoCAD DWG embedded preview parser + pure C++ Direct2D ASCII DXF vector renderer + PSD/PSB ICC color management + `Ctrl+C` high-res image copy + **`Ctrl+E` configurable image export (PNG / JPEG / BMP, selectable `256–12000 px` max edge & JPEG quality `75%–100%`, Web PWA `v0.8` parity)** + full native right-click menu.
- **Multi-Theme UI & Desktop/Android In-App Hot-Updater**: Free-resize responsive settings window with 3 curated themes (`Atelier`, `Apple Light`, `Studio Dark`) + `Auto`, multi-window spacebar preview, and one-click in-app hot-updates on both Windows and Android `v0.4.12-beta` (with `.dwg` embedded preview and configurable image export via `version.json`).

---

## Quick Start

1. Download the latest `FlyLook-v1.9.6-win64.zip` from the [Official Download Page](https://lyf19961203-dev.github.io/FlyLook/) (Windows / Android / iOS / Web PWA) or [Releases](../../releases/latest) and extract it.
2. Double-click **`FlyLook.exe`** and click **Save & Apply** (no administrator privileges required).

Headless CLI flags:
```powershell
.\FlyLook.exe --install
.\FlyLook.exe --refresh
.\FlyLook.exe --preview "poster.ai"
.\FlyLook.exe --organize "deck.pdf"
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
