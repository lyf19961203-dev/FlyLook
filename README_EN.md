<div align="center">
  <img src="assets/logo.png" alt="FlyLook Logo" width="104" height="104" />
  <h1>FlyLook</h1>
  <p><b>Ultra-fast, zero-dependency Windows Explorer thumbnail engine & Spacebar HD Quick Preview for 15 designer formats (~346 KB).</b></p>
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

- **Subfolder Spacebar Thumbnail Grid**: Press `Space` on any folder in File Explorer to instantly inspect all designer files and images inside as an adaptive thumbnail gallery; click any tile to dive into HD view and press `Backspace` / `← 返回` to go back.
- **Official Double-Click Full-Precision Viewer & Default App Registration**: Registered as a native Windows image viewer (`RegisteredApplications`) for `.webp`, `.gif`, `.jpg`, `.png`, `.bmp`, `.tif`, `.heic`, `.avif`, etc., with one-click Windows Default Apps handoff and true native-resolution rendering (up to 8192px).
- **Two-Stage Progressive Preview & Native ICC Color Management**: Instant (< 10 ms) Stage-1 preview + SF-Blue progress bar while large `.ai` / `.psd` files stream to HD; full Windows `mscms.dll` & WIC `IWICColorTransform` ICC profile conversion eliminating CMYK / Adobe RGB / Display P3 color cast.
- **Apple-Minimalist Direct2D Settings UI**: Anti-aliased Direct2D + DirectWrite native interface with seamless macOS-style titlebar, grouped white cards, pill toggle switches, and color-dot format chips.
- **Built-in Spacebar HD Quick Preview**: Press `Space` in Windows 10/11 File Explorer (full multi-tab support) or Desktop to view HD artwork across 29 visual formats + UTF-8 text + info cards — with cursor-anchored zoom, pan, `←/→` sorted browsing, **`Shift + Wheel` multi-page PDF/AI/CDR flipping**, exact physical `mm` / pixel / color-depth HUD, and ~2 MB tray memory footprint.
- **Unlimited-GB Streaming PSD / PSB HD Decoder**: 2 MB sliding stream reader decodes 888 MB – 4 GB+ Photoshop files to sharp 2200px HD previews in < 25 MB RAM.
- **True CorelDRAW `.cdr` Physical Metadata**: Parses `META-INF/metadata.xml` to display true physical dimensions (`mm`/`m`), CMYK/RGB mode, DPI, and page count.
- **Truly Zero External Dependencies**: No Ghostscript, no ImageMagick, no .NET, no Electron, no VC++ Redistributable — just `FlyLook.exe` + `FlyLook.dll` (~346 KB zipped).
- **Per-User `HKCU` Install & Zero-Flicker Cache Purge**: Zero UAC required; uses Microsoft's official `thumbcache.dll` COM cleaner (`IEmptyVolumeCache`) without killing Explorer.

<div align="center">
  <img src="assets/ui-preview.png" alt="FlyLook Settings" width="480" />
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
