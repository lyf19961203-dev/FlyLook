# Changelog

All notable changes to **Fly Picture** will be documented in this file.

## [v1.0.1] - 2026-12-17

### Fixed & Improved
- **Zero-Flicker Official Windows Thumbnail Cache Purge**: Replaced brute-force `explorer.exe` termination with Microsoft's official `thumbcache.dll` COM cleanup interface (`IEmptyVolumeCache` / `{889900c3-59f3-4c2f-ae21-a409ea01e605}`), clearing locked `thumbcache_*.db` and stale negative-cache entries reliably without closing open Explorer windows.
- **Mid-Save Protection for `.ai` / `.pdf`**: Return `WTS_E_EXTRACTIONPENDING` (`0x8004B205`) when encountering a transient 0-byte file during Illustrator/Photoshop saves so Windows never permanently blacklists the file in `thumbcache_idx.db`.
- **Rich Automated Release Notes**: GitHub Actions release workflow now publishes curated Chinese overview, usage guide, changelog, and SHA-256 checksums automatically on every version tag.

## [v1.0.0] - 2026-12-17

### Added
- **15 Designer Source Formats** supported natively inside Windows 10/11 File Explorer (`IThumbnailProvider`):
  - Vector & Print: `.ai`, `.pdf`, `.eps`, `.svg`, `.cdr`
  - Raster & Photo: `.psd`, `.psb`
  - UI & Illustration: `.sketch`, `.fig`, `.afdesign`, `.afphoto`, `.afpub`
  - 3D & Texture: `.tga`, `.hdr`, `.dds`
- **Zero-Dependency Native 5-Tier EPS Engine**: Built-in C++ parser covering XMP preview, Photoshop 8BIM preview, DOS EPS embedded TIFF/WMF, ASCII EPSI `%%BeginPreview`, and a pure Direct2D PostScript/Illustrator vector fallback — completely eliminating Ghostscript or any third-party dependency.
- **100×–1,000× Turbo Preview Engine**:
  - Head + Tail + Mid-Head SIMD `memchr` XMP thumbnail scanner for `.ai` and `.pdf` files (including 700 MB+ source files in milliseconds).
  - Uncompressed BMP WinRT PDF fast path + persistent thread-safe WIC & Direct2D WARP singletons + fixed-point integer resampling.
- **Designer-First Visual Distinction**:
  - 2345-style color-coded top format banner exclusively on designer source files while keeping standard images (`.jpg`/`.png`/`.gif`/`.bmp`/`.webp`/`.tif`) 100% clean via native Windows `PhotoMetadataHandler`.
  - Smart extreme-aspect-ratio card padding so ultra-wide/ultra-tall artboards (wristbands, banners, roll-ups) never lose bottom-right application badges.
  - Dynamic native `TypeOverlay` preservation and `IExtractIconW` passthrough to keep crisp `16×16` icons in Details view and Save As dialogs.
- **Native Win32 DPI-Aware GUI Control Panel (`FlyPicture.exe`)**:
  - Pure per-user (`HKCU`) one-click install, toggle preferences, selective format control, thumbcache refresh, and clean full uninstall — zero UAC admin privileges required.
  - Headless CLI flags (`--install`, `--uninstall`, `--refresh`, `--no-refresh`) for automation and scripting.
- **CI/CD Ready**: Automated GitHub Actions workflow building `FlyPicture.dll`, `FlyPicture.exe`, and `FlyPicture-vX.Y.Z-win64.zip` from source using Zig.
