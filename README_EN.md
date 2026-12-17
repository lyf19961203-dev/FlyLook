<div align="center">
  <img src="assets/logo.png" alt="Fly Picture Logo" width="108" height="108" />
  <h1>Fly Picture</h1>
  <p><b>Ultra-fast, zero-dependency Windows Explorer thumbnail engine & Spacebar HD Quick Preview for 15 designer formats (~323 KB).</b></p>
  <p>
    <a href="README.md">简体中文</a> ·
    <a href="#quick-start">Quick Start</a> ·
    <a href="#supported-formats">Supported Formats</a> ·
    <a href="#benchmarks">Benchmarks</a> ·
    <a href="#build-from-source">Build from Source</a> ·
    <a href="CHANGELOG.md">Changelog</a>
  </p>
  <p>
    <img alt="Platform" src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-0067C0?style=flat-square" />
    <img alt="Dependencies" src="https://img.shields.io/badge/Dependencies-Zero-10A34A?style=flat-square" />
    <img alt="License" src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" />
    <img alt="Language" src="https://img.shields.io/badge/C%2B%2B17-Native%20Win32%20COM-orange?style=flat-square" />
  </p>
</div>

---

## Highlights

**Fly Picture** is a lightweight, native C++17 Windows Shell `IThumbnailProvider` + DPI-aware Win32 Control Panel built specifically for graphic, UI, print, and 3D designers:

- **Built-in Spacebar HD Quick Preview**: Press `Space` in Windows 10/11 File Explorer (including multi-tab Explorer) or Desktop to view full HD artwork across 29 visual formats (15 designer + 14 raster) + UTF-8 text preview + file info cards — with cursor-anchored zoom, pan, `←/→` sorted browsing, multi-page PDF/AI flipping, physical `mm` & pixel/color-depth HUD, and ~2 MB tray memory footprint.
- **Truly Zero External Dependencies**: No Ghostscript, no ImageMagick, no .NET, no Electron, no VC++ Redistributable — just two tiny native binaries (`FlyPicture.exe` + `FlyPicture.dll`).
- **100×–1,000× Faster Folder Loading**: Head/Tail/Mid-Head SIMD XMP scanning for `.ai`/`.pdf` (even 700 MB+ files in milliseconds), uncompressed BMP WinRT PDF rendering, and persistent WIC/Direct2D WARP singletons.
- **Native 5-Tier Zero-Dependency EPS Engine**: XMP preview → Photoshop 8BIM → DOS EPS TIFF/WMF → ASCII EPSI `%%BeginPreview` → Pure C++ Direct2D PostScript/Illustrator vector fallback.
- **Clear Designer Visual Hierarchy**:
  - Color-coded top format banner on designer source files while keeping standard images (`.jpg`/`.png`/`.webp`/`.gif`/`.bmp`/`.tif`) 100% clean on Windows' native `PhotoMetadataHandler`.
  - Smart extreme-aspect-ratio card padding so ultra-wide banners/wristbands keep their content visible and never lose bottom-right application badges.
  - Dynamic native `TypeOverlay` preservation + `IExtractIconW` passthrough so Details view and Save As dialogs always show crisp `16×16` icons.
- **Per-User `HKCU` Installation (Zero UAC)**: One-click install, toggle individual formats or visual preferences, refresh thumbcache, or uninstall completely without touching your default app associations.

<div align="center">
  <img src="assets/viewer-preview.png" alt="Fly Picture Spacebar HD Quick Preview" width="760" />
  <br /><br />
  <img src="assets/ui-preview.png" alt="Fly Picture Control Panel" width="520" />
</div>

---

## Quick Start

1. Download the latest `FlyPicture-vX.Y.Z-win64.zip` from [Releases](../../releases) and extract it.
2. Double-click **`FlyPicture.exe`** and click **Install / Apply**.

Headless CLI flags are also supported:
```powershell
.\FlyPicture.exe --install
.\FlyPicture.exe --refresh
.\FlyPicture.exe --uninstall
```

---

## Supported Formats

| Category | Extensions | Native Zero-Dependency Engine |
| :--- | :--- | :--- |
| **Vector & Print** | `.ai`, `.pdf`, `.eps`, `.svg`, `.cdr` | SIMD XMP fast path, WinRT PDF BMP path, 5-tier native EPS parser, Direct2D WARP SVG, RIFF/ZIP CorelDRAW preview extractor |
| **Raster & Photo** | `.psd`, `.psb` | Native Photoshop 8BIM (`1036`/`1033`) + composite image decoder (4 GB+ PSB ready) |
| **UI & Illustration** | `.sketch`, `.fig`, `.afdesign`, `.afphoto`, `.afpub` | Embedded ZIP / stream PNG preview extractors |
| **3D & Textures** | `.tga`, `.hdr`, `.dds` | Native RLE/Raw TGA, Radiance RGBE HDR tone-mapping, WIC + uncompressed RGBA/BGRA DDS |
| **Standard Photos** | `.jpg`, `.png`, `.webp`, `.gif`, `.bmp`, `.tif` | Protected — stays clean on Windows native `PhotoMetadataHandler` |

---

## Benchmarks

Real-world Windows Shell `IThumbnailProvider` cold-load measurements on commercial designer asset folders (including a 721 MB `.ai` and a 63 MB `.psd`):

| Workload | Before | Fly Picture v1.0 | Speedup |
| :--- | :---: | :---: | :---: |
| 29 mixed designer files (incl. 721 MB `.ai`) | `5,577 ms` | **`34.0 ms`** | **164×** |
| High-res `210×75cm` print `.pdf` | `1,895 ms` | **`1.81 ms`** | **1,047×** |
| 43 mixed `.ai` / `.pdf` / `.cdr` files | `4,170 ms` | **`96.7 ms`** (`44.7 ms` warm) | **43×–93×** |
| 46.8 MB complex vector `.eps` (zero Ghostscript) | External process | **`24 ms`** | Zero process spawn |

---

## Build from Source

Only [Zig](https://ziglang.org/) is required (no Visual Studio installation needed):

```powershell
winget install zig.zig
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\install.ps1
```

Outputs are created in `build/FlyPicture.dll`, `build/FlyPicture.exe`, and `dist/FlyPicture-v1.0.0-win64.zip`.

---

## License

Released under the [MIT License](LICENSE).
