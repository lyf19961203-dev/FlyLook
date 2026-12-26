# Changelog

All notable changes to **FlyLook** will be documented in this file.

## [v1.9.7] - 2026-12-26

### Added & Improved
- **Lossless CAD/Vector Zoom up to `50000%` (`500×`)**: Raised vector max zoom from `1600%` to `50000%` (rasters remain `1600%`) and widened normalized viewport clamps across D2D PDF, WinRT PDF, PDFium, DXF, and SVG renderers.
- **DXF In-Memory Geometry Cache & Fast Large-Image Thumbnails**: Cached parsed DXF segments, text labels, and IQR bounds by stream size + head/tail hash (`176.7 MB` DXF `500×` zoom tile drops to `~15 ms`, `0.5×0.5` crop to `~599 ms`). Added `WICBitmapInterpolationModeLinear` for `>12 MP` images and embedded EXIF/TIFF thumbnail reuse for `>4 MP` at `<=256 px`.
- **Universal Cloud Sync Root Thumbnails (`IInitializeWithItem`)**: Implemented `IInitializeWithItem` in `NativeUniversalThumbnailProvider` and added universal `SyncRootManager` detection (`FlyLook.exe --fix-cloud-thumbs` + `scripts/enable-baidusync-thumbnails.ps1`) to fix Windows 11 Details Pane `>256 px` `0x8004B207` errors on BaiduSyncdisk and other sync roots missing `ThumbnailProvider`.
- **Liquid Glass Theme & Multi-Platform Audit Fixes**: Added `THEME_GLASS` (`玻璃`) theme; fixed 1:1 crop-export aspect ratio (including rotated/flipped inverse mapping), `Esc` canceling crop mode, Web PWA `.dwg` open & non-PDF export `wPx`/`hPx`/rotation, website `CAD 插件` download card, and Android `<queries>` / `WRITE_EXTERNAL_STORAGE` / `ConvertDwgActivity` cache cleanup.

## [v1.9.6] - 2026-12-22

### Added
- **Configurable High-Res Image Export (`Ctrl+E`)**: Added a native export options dialog to Windows desktop preview (single-page & overview right-click menu + `Ctrl+E`). Supports **PNG** (lossless, preserves alpha), **JPEG** (white background, configurable quality `75% / 85% / 92% / 95% / 100%`), and **BMP**, with selectable max edge presets (`2048 / 3000 / 4096 / 6000 / 8000 / 10000 / 12000 px`) or custom pixel input (`256–12000 px`), preserving active rotation/mirror transforms and PDF page reorder/rotation. Lifted explicit `maxEdgePx > 0` render caps in `FlyLook.dll` up to `12000 px` without affecting fast-preview defaults.
- **Web PWA `v0.8` Image Export**: Added an `导出图` modal to `docs/web/index.html` with selectable format (`PNG / JPEG / WebP`), size presets (`2048–8000 px` + custom `256–12000 px`), lossy quality (`75%–100%`), mobile canvas memory guard, and download/share support.
- **On-Demand DWG Vector Engine (Windows) & Android `v0.4.15-beta`**: Added a one-click optional LibreDWG `0.15.9622` (`dwg2dxf.exe`, ~32 MB) downloader button in the Windows `.dwg` export dialog (isolated external process under `%LOCALAPPDATA%\FlyLook\engines\`). Upgraded Android `v0.4.15-beta` to 3-mode export (`1:1 Native` / `DPI default 72` / `Max Edge up to 12000 px`) and added on-demand detection for the companion `dev.flylook.cadplugin` APK.

### Performance & Architecture Overhaul
- **Persistent PDFium Session & Active-Page Cache + Zero-Disk CMYK Patching**: Replaced per-page/per-zoom full-file reloads and `%TEMP%\fl_icc_*.pdf` temp-file writes with a 2-slot LRU in-memory PDFium session cache (64 MB budget, zero file locks, instant `GetFileAttributesExW` mtime/size invalidation), active `FPDF_PAGE` caching, and a virtual two-segment incremental CMYK patch (`TryBuildUntaggedCmykPdfPatchTail`). Cuts 24-page CMYK PDF overview disk I/O by **50.6×** (zero disk writes) and speeds up 1600% lossless vector zoom panning by **12.8×** (`~2.0 ms/pan`).
- **3-Slot Sliding Preview Cache & Idle Prefetch (`< 1 ms` Flipping)**: Added a bounded 3-slot (Prev/Next/Recent) preview cache with automatic background prefetch of the next page/sibling image and automatic cleanup on window close or GPU reset.
- **Persistent Preemptive Render Workers**: Replaced per-flip/per-zoom `CreateThread` + `CoInitializeEx` churn with 2 idle-sleeping persistent workers (`PersistentRenderWorker` with per-window coalescing + `PersistentAuxWorker` where vector zoom tiles preempt idle prefetch).
- **Single-Process Multi-Window Spacebar Preview**: Replaced `CreateProcessW` multi-process spawning for 2nd+ preview windows with in-process multi-window pooling (`GWLP_USERDATA` + `ScopedViewerBind`), sharing `FlyLook.dll`, `pdfium.dll`, and PDFium session caches for `< 3 ms` secondary window opening and ~70% lower multi-window memory usage.
- **Zero-Copy Direct2D Upload, Full-Format Gallery Cache & COM Proxy Reuse**: Added `DIBSECTION::dsBm.bmBits` zero-copy upload in `CreateD2DBitmapFromHBitmap` (eliminating 35–50 MB heap copies on the UI thread), enabled `SIIGBF_INCACHEONLY` Shell thumbnail cache fast-path for all designer formats in Folder Gallery, cached the STA `IShellWindows` proxy, and honored native 340px overview thumbnail sizing instead of clamping up to 512px.

### Fixed
- **Spread Mode Page Rotation**: Fixed dual-page and multi-page spread views ignoring `card.rotateDeg` (now applies rotation transform, aspect ratio swap, and accurate hit-test rectangles).
- **Overview Marquee Scroll & Focus Loss**: Corrected marquee hit-testing during edge auto-scrolling and added `WM_CAPTURECHANGED` cleanup so focus loss never leaves dragging/marquee stuck.

## [v1.9.5] - 2026-12-22

### Added & Improved
- **Dual-Page & Multi-Page Spread Mode**: Added single-page / paired dual-page (`1-2`, `3-4`…) / adaptive multi-page continuous spread toggle on the bottom-right HUD, with on-demand HD page rendering (`EnsureSpreadPagesHighRes`), click-to-focus selection, and blank-stage click to clear focus.
- **One-Click Lossless `.ai` → `.pdf` Conversion (`转 PDF`)**: Added a top-bar `转 PDF` button for `.ai` files (both single-page and overview) that exports clean, vector-lossless PDFs via PDFium (stripping private Illustrator bloat) with automatic offline ISO 32000-1 lossless fallback.
- **PDF Overview Marquee Box-Select**: Dragging on empty space in PDF Overview draws a translucent accent selection box with edge auto-scrolling to multi-select pages (supports `Ctrl`/`Shift` additive selection) without conflicting with card drag-reorder.
- **Refined Blank-Area Click & Prepress HUD**: Pure click on empty overview space clears active multi-selection first before returning to single-page view; expanded bottom-left unit cycling to `mm` / `cm` / `m` / `px` linked with print DPI (`72 / 150 / 300 DPI`) and bottom-right background mode cycling (`默认` / `棋盘` / `白底` / `黑底`).
- **Version Sync**: Aligned `kAppVersion`, Win32 resource versions (`FlyLookApp.rc` / `FlyLookDll.rc`), website `docs/version.json`, and release workflow defaults to `v1.9.5`.

### Fixed
- **PDF Explorer Thumbnails Parity with Viewer**: Skipped embedded XMP pasteboard thumbnails on `.pdf` files and prioritized Google PDFium (`pdfium.dll`) first so Explorer thumbnails match the viewer 1:1 on real Page 1 and no longer drop embedded QR codes or transparent masks in Illustrator-saved PDFs.

## [v1.9.4] - 2026-12-20

### Added & Improved
- **Unified Versioning & Build Auto-Detection**: Aligned `kAppVersion` and `.rc` files to `v1.9.4`, updated `scripts/build.ps1` to auto-read `kAppVersion`, and added `-Launch` flag for instant post-build restart.
- **Prepress Viewer Controls (Android Parity)**: Added click-to-cycle dimensions (`mm` / `cm` / `m`) and print DPI (`72 / 150 / 300 DPI`) on bottom-left HUD, plus transparent/white/black background mode toggle (`棋盘` / `白底` / `黑底`) on bottom-right.
- **Settings UI & Multi-Select Polish**: Fixed section title overlap after the 6th preference toggle, added live selected format count (`已选 X / 26 种`), and hid PDF overview top-right circular checkbox unless hovered, selected, or in multi-select mode.
- **Fixed Compile Error & Details Pane Compatibility**: Fixed `navStack` compile error in `FlyQuickPreview.h`, added `PerceivedType = image` and `DisableProcessIsolation = 1` for `FlyLook.Image`.

## [v1.9.3] - 2026-12-19

### Added & Improved
- **32-Step Redo Stack (`Ctrl+Y` / `Ctrl+Shift+Z`)**: Added Redo support alongside Undo for PDF/AI page organization, exposed in the toolbar, sidebar, and right-click menu.
- **Multi-Select & Batch Operations**: Added page multi-selection (`○/✓`, `Ctrl+Click`, `Shift+Click`, `Ctrl+A`) with toolbar batch Select All / Clear / Rotate / Delete actions.
- **Group Drag-Reorder & Edge Auto-Scroll**: Drag multiple selected pages together with a live count badge and automatic viewport scrolling near top/bottom edges.
- **Overview Polish**: Highlighted the Overview toggle for `.ai` single-page views and synced click-blank-area-to-return-to-current-page navigation.
- **Multi-Platform Official Website (`docs/index.html` & `docs/version.json`)**: Added unified Windows / Android / iOS / Web PWA download cards powered dynamically by `docs/version.json` while keeping top-level Windows hot-updater fields backward compatible.

## [v1.9.2] - 2026-12-18

### Fixed
- **PDF Explorer Thumbnails & Win11 Details Pane Preview When FlyLook Is Default Viewer**: Added `NativeUniversalThumbnailProvider` (`CLSID_FP_Universal`) and registered it under `HKCU\Software\Classes\FlyLook.Image\ShellEx\{e357fccd-a995-4576-b01f-234630154e96}`. When `.pdf`, `.png`, `.jpg`, or other formats are associated with `FlyLook.Image` as the default app, both Explorer thumbnails and the Windows 11 Details Pane now render crisp content previews (PDF/PSD/EPS/SVG via FlyLook engines, raster images via pure bannerless WIC) instead of falling back to the app icon.

## [v1.9.1] - 2026-12-18

### Added & Improved
- **Auto-Scroll Right Page Sidebar to Active Page**: Navigating to any page (via arrow keys, bottom bar, or jumping from Overview) now automatically centers the active thumbnail in the right page sidebar.
- **Default-Open Sidebar for All Multi-Page Formats + Left-Edge Collapse Handle**: Multi-artboard `.ai` and other multi-page files now open with the right page sidebar expanded by default, with a dedicated centered vertical collapse tab (`›`) on the sidebar's left border.
- **Click Blank Canvas Area to Return to Overview (`总览`)**: Clicking empty stage space outside the artwork (without dragging) in single-page view of a multi-page file returns immediately to the Overview grid.
- **Larger, Inward-Positioned, Wider-Trigger Prev/Next Chevrons**: Enlarged `<` / `>` buttons to `48 px`, shifted them cleanly inward to eliminate accidental clicks against the sidebar collapse handle, and expanded the hover reveal zone to ~22%–24% of stage width.

### Fixed
- **Multi-Window Spacebar Preview Keyboard Focus**: Granted foreground activation via `AllowSetForegroundWindow` + `AttachThreadInput` handoff when spawning secondary `--preview` windows so arrow keys immediately control the newly opened preview window instead of staying in Explorer.

## [v1.9.0] - 2026-12-18

### Added
- **Lossless Multi-PDF Merge & Interleaved Page Editing**:
  - Added **"合并其他 PDF 到当前文档…"** to the PDF right-click menu (works on single-page and multi-page PDFs alike) and **`+ 合并PDF`** button in PDF Overview.
  - Added full **`WM_DROPFILES` drag-and-drop merging**: drag one or more `.pdf` files from Explorer directly onto an open PDF preview window to append their pages live, reorder pages across merged files, rotate, delete, or undo (`Ctrl+Z`).
  - Added `FlyPdfEditor::SaveMergedPdfLossless` powered by PDFium `FPDF_ImportPagesByIndex` + `FPDF_SaveAsCopy` with atomic temp-file replacement so merged PDFs stay 100% vector-lossless.
- **Unsaved PDF Edit Guard (`TaskDialogIndirect`)**: Closing the preview window or stepping to another file with unsaved merge/reorder/rotate/delete edits now prompts with 4 unambiguous native choices (Lossless Save As / Lossless Overwrite / Discard & Leave / Cancel).
- **Overview (`总览`) Keyboard & Numpad Arrow Selection**: Navigate overview artboard/page grids smoothly with standard arrow keys (`↑ ↓ ← →`) or Numpad arrows (`2/4/6/8`), auto-scrolling the active selection into view and opening the selected page via `Enter`.

### Fixed
- **Sequential Multi-Page Stepping & Overview Navigation Trap**: Left/Right navigation (`←`/`→` and floating `<`/`>` edge chevrons) now steps through internal pages of multi-page files first and transitions to the previous/next sibling file at page boundaries. Enabled edge chevrons and boundary arrow stepping inside Overview (`总览`) so navigating backward onto a multi-artboard `.ai` file never traps the user.

## [v1.8.0] - 2026-12-18

### Added
- **True Transparent Canvas Checkerboard for `.ai` Files**: Renders `.ai` artboards onto a transparent alpha surface (while keeping `.pdf` pages on crisp white paper), displaying an authentic transparency checkerboard across single-page HD view, 1600% lossless vector zoom tiles, multi-artboard overview cards, and right sidebar thumbnails.
- **Multi-Artboard `.ai` Auto-Opens in Overview (`总览`)**: Opening a multi-artboard `.ai` file now enters the crisp vector multi-artboard grid directly by default; double-click any artboard to inspect in single-page HD mode.
- **Full Native Right-Click Context Menu & `Ctrl+C` Image Copy**: Added a context-aware Win32 right-click menu on canvas and sidebar/overview cards (Copy Image to Clipboard, Fit / 1:1, Rotate / Flip, Overview / Sidebar toggles, per-page PDF Rotate / Delete / Undo / Lossless Save As & Overwrite, Open Externally, Locate in Explorer, Copy File Path, Open Settings) plus `Ctrl+C` instant clipboard copy.
- **100% China-Direct Networking (Zero VPN Required)**: Added `docs/version.json` manifest and prioritized same-origin GitHub Pages CDN for update checks, in-app hot-updates, on-demand PDFium downloads, and the official download landing page.

### Changed & Fixed
- **Fixed Missing Illustrator Freeform Gradient Colors (`/ShadingType 4/5/6/7`)**: Promoted Apache-2.0 Google PDFium (`pdfium.dll`) to primary rendering engine when installed and enabled one-time silent background download on any Windows 10/11 PC opening `.ai`/`.pdf` files, eliminating white gradient center blowouts in `Windows.Data.Pdf`.
- **Auto-Hiding Translucent Prev/Next Chevrons**: Left/right file navigation chevrons (`‹` / `›`) now remain completely hidden until the pointer approaches the left/right canvas edges and render at subtle low opacity (`42%` / `78%` hover) so artwork edges are never obstructed.
- **Ultra-Clean Top Bar on Standard Images**: Removed redundant top-bar `定位文件` button on raster images (moved to the right-click context menu).

## [v1.7.0] - 2026-12-18

### Added
- **Zero-OS-Modification Stripped Win10 / LTSC Support (Dual-Layer PDF Engine)**:
  - **Layer 1 (`DllGetActivationFactory` Direct Bypass)**: Directly invokes `Windows.Data.Pdf.dll!DllGetActivationFactory` when WinRT `RoGetActivationFactory` fails with `0x80040154` (`REGDB_E_CLASSNOTREG`).
  - **Layer 2 (On-Demand Standalone Google PDFium Fallback)**: Dynamically loads Apache-2.0 `pdfium.dll` from `%LocalAppData%\FlyLook\` (keeping the main portable ZIP ~485 KB for standard Windows 10/11 PCs). When a stripped Windows 10 / LTSC lacks `Windows.Data.Pdf`, FlyLook automatically downloads `pdfium-win64.zip` (~3.8 MB) once in the background from the same-origin Pages CDN, installs it locally without UAC or OS changes, and immediately reloads the active `.ai`/`.pdf` in crisp vector quality — supporting Explorer thumbnails, multi-page sidebar/overview, CMYK ICC color correction, and 1600% lossless vector zoom.

## [v1.6.1] - 2026-12-18

### Added
- **True Multi-Window Spacebar Preview**: Added minimize button (`—`) to all preview windows; pressing Space on another file in Explorer while an existing preview window is open or minimized now spawns an independent staggered preview window (`--preview`) instead of replacing the previous file, with live theme broadcast across all open preview windows.

### Fixed
- **Exact Physical Dimension Display (No Rounding)**: Replaced `%.2g` meter formatting with exact trimmed decimals (e.g. `1280 × 100 mm (1.28 × 0.1 m)` instead of `1.3 × 0.1 m`).
- **Eliminated Window Resize Jumping on Page Switch**: Locked initial smart window sizing to first open (`windowSizedOnce`), preventing window dimensions from jumping when switching pages in the sidebar or toggling views.
- **Refined Top Bar Labels & Unified AI/PDF Overview**: Renamed `"全部页面"` → `"总览"` and `"编辑"` → `"外部打开"` (`"定位文件"` for standard images), and removed the redundant low-resolution `"画板外"` button on `.ai` files in favor of crisp vector `"总览"`.

## [v1.6.0] - 2026-12-18

### Added
- **Collapsible Acrobat-Style Right Page Sidebar**: Multi-page PDFs open with a sleek collapsible right thumbnail sidebar featuring an interactive thumbnail size slider, drag-and-drop page reordering, hover floating action pills (rotate CW 90° / rotate CCW 90° / delete), `Ctrl+Z` undo, and sticky bottom lossless save controls (updating `/Kids`, `/Count`, and `/Rotate` via ISO 32000-1 incremental updates in `FlyPdfEditor.h`).
- **All-Pages / All-Artboards Overview Mode (`全部页面` / `G`)**: One-click toggle between Single-Page HD View and a responsive multi-column contact sheet showing all pages/artboards simultaneously for `.pdf`, `.ai`, `.cdr`, `.tif`, and `.gif` (with `Ctrl+Wheel` card scaling and double-click drill-in).
- **AI Off-Artboard Pasteboard Toggle (`画板外` / `P`)**: Adds a one-click top-bar toggle when previewing `.ai` files to view off-artboard pasteboard content alongside the lossless vector artboard view.
- **Image Viewer Rotate & Mirror Controls**: Adds 0 ms GPU-accelerated Rotate Left (`↺` / `L`), Rotate Right (`↻` / `R`), Flip Horizontal (`⇄` / `H`), and Flip Vertical (`⇅` / `V`) buttons to the viewer bottom HUD bar.

### Fixed
- **Untagged `DeviceCMYK` PDF Color Shift**: Automatically detects PDF pages using unprofiled `DeviceCMYK` (`k`/`K` operators) and applies an ephemeral in-memory print ICC patch (`JapanColor2001Coated` / `USWebCoatedSWOP` / `CoatedFOGRA39`, with a zero-dependency 16-primary Neugebauer CMYK→sRGB fallback on clean Windows 10/11 PCs), matching Adobe Illustrator & Acrobat colors without ever modifying the source file on disk.

## [v1.5.1] - 2026-12-18

### Fixed
- **Windows 10 `.ai` / `.pdf` Blurry Fallback (`Embedded Preview`)**: Replaced the Win10-incompatible `CreateRandomAccessStreamOverStream(CreateStreamOnHGlobal)` output path and premature WinRT COM releases with a 4-tier Win10/Win11-universal vector rendering pipeline:
  1. Primary **Direct2D WARP Native Renderer (`PdfCreateRenderer` / `IPdfRendererNative::RenderPageToDeviceContext`)** with `ID2D1Factory1` fallback for all Windows 10 builds (1507–22H2) and Windows 11 — 2× faster, zero WinRT encoder/driver quirks, and full lossless `SourceRect` vector zoom.
  2. Native writable WinRT `Windows.Storage.Streams.InMemoryRandomAccessStream` fallback cascade (BMP options → default PNG options → bare `RenderToStreamAsync`) with full object lifetime guards.
  3. Zero-copy `CreateRandomAccessStreamOnFile` input stream (with `STGM_SHARE_DENY_NONE` fallback for files locked by design apps).
- **Official Download Page Same-Origin Assets**: Migrated `docs/index.html` images and release ZIPs to same-origin GitHub Pages CDN paths for reliable zero-proxy access.

## [v1.5.0] - 2026-12-17

### Added
- **Lossless Infinite Vector Zoom (`FlyLookRenderVectorRegionW`)**: Zooming `.ai`, `.pdf`, `.svg`, and `.dxf` past `108%` triggers a debounced viewport-cropped native vector re-render (WinRT `IPdfPageRenderOptions::put_SourceRect`, Direct2D SVG cropped `viewBox`, and native Direct2D DXF engine), keeping typography and vector curves razor-sharp up to `1600%` with zero pixelation.
- **Multi-Page PDF Drag-to-Reorder & Delete Organizer (`FlyPdfEditor.h`)**: Interactive GPU page-card grid with drag-and-drop reordering, hover-to-delete, `Ctrl+Z` undo history, and 100% lossless ISO 32000-1 incremental update saving (supporting classic `xref`, PDF 1.5+ `/XRef` streams with PNG predictors, `/ObjStm` object streams, and nested `/Pages` trees) via **Save As** or **Overwrite**.
- **Native CAD Preview Support (`.dwg` / `.dxf` / `.dwf`)**: Zero-dependency Explorer thumbnails and GPU HD viewer for AutoCAD `.dwg` (R13–2026 embedded PNG/DIB previews), pure C++ Direct2D ASCII `.dxf` vector drafting renderer (with ACI color palette and lossless zoom), and `.dwf`/`.dwfx`.
- **Resizable Fluid Responsive Control Panel**: Main Settings window (`WS_OVERLAPPEDWINDOW`) now supports free drag-resizing, maximization, adaptive 5/7-column format drawer layout, and smooth vertical scrolling.
- **Refined Viewer Top Bar & One-Click Settings**: Replaced ambiguous `"外部"` with context-aware **`编辑`** / **`定位`** / **`打开目录`** + **`整理页面`** (multi-page PDF) + a permanent **`设置`** button opening/focusing the Settings window directly.
- **Official Download Landing Page (`docs/index.html`)**: Clean Atelier-styled download page with automatic latest-release detection and dual download channels (CN mirror acceleration + GitHub direct).

### Fixed
- **850%–1000%+ High-Zoom Black Screen**: Replaced full-quad drawing with exact GPU viewport source-rect cropping (`rcVisDst` / `rcVisSrc`) and pan clamping, enabling smooth zoom up to `1600%` with nearest-neighbor pixel inspection above `400%`.

## [v1.4.0] - 2026-12-17

### Performance & Architecture Rewrite
- **Decoupled Zero-UI Keyboard Hook Micro-Thread**: Moved `WH_KEYBOARD_LL` onto a dedicated zero-UI message thread (`< 0.05 ms` latency, 60s watchdog), permanently preventing Windows `LowLevelHooksTimeout` from silently dropping Spacebar preview under heavy rendering.
- **Full GPU Hardware-Accelerated Direct2D Viewer & Folder Gallery**: Replaced CPU GDI `AlphaBlend` + per-frame backbuffer allocations with `ID2D1HwndRenderTarget` + VRAM `ID2D1Bitmap` textures, delivering locked high-refresh zoom/pan (`< 1%` CPU) and immediate VRAM release on close (`~1.9 MB` idle tray RAM).
- **4-Thread Parallel Folder Grid + Shell Cache Fast-Path**: Upgraded subfolder Spacebar gallery to a 4-worker thread pool with instant `SIIGBF_INCACHEONLY` hits, EXIF/WIC fast thumbnail decoding, and 45ms coalesced repaints (5–10× faster).
- **Smart Two-Tier Precision + Async Sibling Enumeration + Global ICC Caching**: Double-click opens crisp 2560px immediately (cutting 888 MB PSD memory by >50%) and lazily upgrades to true 1:1 native resolution on zoom `> 100%`; Spacebar opens immediately while directory siblings enumerate asynchronously; Windows `sRGB` & `RSWOP` CMYK ICC profiles are cached globally.

### Added
- **In-App Check for Updates & Zero-Downtime Hot-Updater (`FlyUpdater.h`)**: Native `WinHTTP` GitHub Releases version check with redirect fallback, live download progress, automatic mirror fallback, native `tar.exe` extraction, and atomic NTFS hot-swap (safely renames locked `FlyLook.dll`/`FlyLook.exe` without UAC or killing Adobe apps).
- **Taste × Apple Multi-Theme Redesign (`FlyTheme.h`)**: 3 curated designer themes (`Atelier 纸艺暖白`, `Apple 极简浅色`, `Studio 暗房深灰`) + `Auto` follow-system, synced live to Windows 11 DWM titlebar and GPU viewer chrome.
- **High-Frequency 8 Formats + Collapsible Drawer**: Home screen cleanly surfaces the top 4 images (`JPG / PNG / WebP / GIF`) and top 4 designer source files (`AI / PSD / PDF / SVG`), with the remaining 15 specialized & extended formats neatly organized in an expandable drawer.

## [v1.3.0] - 2026-12-17

### Added
- **Subfolder Spacebar Thumbnail Grid Gallery**: Press `Space` on any folder in File Explorer to instantly browse its contents as an adaptive dark-graphite thumbnail grid (asynchronously rendering all 15 designer formats + standard images including `.webp` & `.gif`), click any tile to drill into full HD preview or nested subfolders, and navigate back with `← 返回` / `Backspace`.
- **Official Double-Click Full-Precision Image Viewer & Default App Registration**:
  - Registered `FlyLook` under Windows `RegisteredApplications`, `Capabilities\FileAssociations`, and `OpenWithProgids` for 16 image formats (`.webp`, `.gif`, `.jpg`, `.jpeg`, `.png`, `.bmp`, `.tif`, `.tiff`, `.ico`, `.heic`, `.avif`, `.svg`, `.tga`, `.hdr`, `.dds`, `.jfif`).
  - Added one-click **「设为默认看图」** button in the Settings header opening `ms-settings:defaultapps?registeredAppUser=FlyLook`, plus HKCU high-precedence `ProgID` thumbnail hijack protection against third-party viewers.
  - Launching `FlyLook.exe "<filepath>"` (via double-click) opens Full-Precision Official Viewer Mode (up to 8192px native raster / 3600px vector / 4096px PSD).
- **Two-Stage Progressive Rendering**: Large `.ai` / `.pdf` / `.psd` / `.psb` files display an instant (< 10 ms) Stage-1 preview with a sleek animated SF-Blue shimmer progress bar before seamlessly swapping to full HD — eliminating black waiting screens.
- **Native Windows ICC Color Management**:
  - PSD/PSB thumbnail & HD decoders extract embedded 8BIM `1039` ICC profiles (with automatic `RSWOP.icm` fallback for untagged CMYK) and transform to sRGB via `mscms.dll`.
  - WIC standard image decoder applies embedded ICC profiles (Adobe RGB / Display P3 / CMYK JPEG/TIFF/WebP) via `IWICColorTransform`.

## [v1.2.0] - 2026-12-17

### Rebranded & Redesigned
- **Renamed to `FlyLook`**: New minimalist Apple-inspired squircle icon (`FlyLook.ico`), binaries (`FlyLook.exe` / `FlyLook.dll`), registry key (`HKCU\Software\FlyLook`), and automatic migration from legacy `FlyPicture`.
- **Apple-Minimalist Direct2D + DirectWrite Control Panel**: Replaced legacy Win32 checkboxes/buttons with a seamless `#F5F5F7` macOS-inspired settings UI featuring pure-white inset grouped cards, smooth anti-aliased pill toggle switches, interactive color-dot format chips, and SF-Blue action buttons.
- **Refined Apple Graphite Quick Preview & `Shift + Wheel` Page Flipping**: Added **`Shift + Wheel`** (and **`Alt + Wheel`**) multi-page flipping for `.pdf`, `.ai`, `.cdr`, and `.tif`, plus `AlphaBlend` rendering eliminating GDI `HALFTONE` dark-pixel noise.
- **Removed all third-party style references** across UI, docs, and release notes in favor of clean independent terminology (Top Color Format Ribbon).

### Fixed & Upgraded
- **Unlimited-Size Streaming PSD / PSB HD Decoder**: Replaced 256 MB RAM buffer cap with a 2 MB sliding `IStream` reader so 888 MB – 4 GB+ PSD/PSB files render razor-sharp 2200px HD previews in < 25 MB RAM.
- **CorelDRAW `.cdr` True Physical Metadata**: Parse `META-INF/metadata.xml` inside ZIP `.cdr` files to display accurate physical page dimensions (`mm`/`m`), CMYK/RGB mode, DPI, and multi-page counts instead of embedded thumbnail dimensions.

## [v1.1.0] - 2026-12-17

### Added
- **Native Spacebar HD Quick Preview Viewer** (`FlyQuickPreview.h` + exported `FlyPictureRenderPreviewW` C-ABI):
  - Press `Space` in Windows 10/11 File Explorer (full multi-tab support!) or Desktop to open a sleek dark-slate frameless HD viewer with zero external dependencies.
  - Covers all **15 designer source formats** + **14 standard raster formats** (with EXIF auto-orientation and dark transparency checkerboard) + **UTF-8/16 text preview** + **quick file/folder info card**.
  - **Designer HUD Metadata Bar**: exact physical dimensions in `mm` for `.ai` / `.pdf` / `.eps`, true pixel dimensions + color mode/bit depth (`RGB`/`CMYK 8/16-bit`) for `.psd` / `.psb`, file size, zoom %, and folder index.
  - **Rich Navigation**: cursor-anchored wheel zoom (`10%–800%`), left-drag pan, double-click `1:1 / Fit`, `← / →` sibling switching in Explorer's exact sort order, `PgUp / PgDn` multi-page PDF/AI/TIFF flipping, `Enter` to open in default app, `F`/`F11` maximize.
  - **Ultra-Light System Tray Daemon (`--tray`)**: ~1.7 MB private memory, single-instance mutex, right-click menu (Settings / Zero-Flicker Cache Refresh / Pause / Exit), optional HKCU auto-start toggle, and standalone CLI preview (`--preview "<path>"`).
- **Control Panel Upgrade**: Added Spacebar Quick Preview and Auto-Start Tray toggles + live tray status indicator.

### Fixed
- **PSD / TGA / HDR 1:1 Native Resolution**: Prevented forward-splatting upscaling when source artwork is smaller than HD preview cap (`2200 px`), eliminating grid artifacts and preserving exact lossless native pixels.
- **Detached Tray Launch**: Launch background tray daemon with `CreateProcessW(..., FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP)` so headless CLI/script installations exit immediately without waiting on inherited handles.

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
  - Color-coded top format ribbon exclusively on designer source files while keeping standard images (`.jpg`/`.png`/`.gif`/`.bmp`/`.webp`/`.tif`) 100% clean via native Windows `PhotoMetadataHandler`.
  - Smart extreme-aspect-ratio card padding so ultra-wide/ultra-tall artboards (wristbands, banners, roll-ups) never lose bottom-right application badges.
  - Dynamic native `TypeOverlay` preservation and `IExtractIconW` passthrough to keep crisp `16×16` icons in Details view and Save As dialogs.
- **Native Win32 DPI-Aware GUI Control Panel (`FlyPicture.exe`)**:
  - Pure per-user (`HKCU`) one-click install, toggle preferences, selective format control, thumbcache refresh, and clean full uninstall — zero UAC admin privileges required.
  - Headless CLI flags (`--install`, `--uninstall`, `--refresh`, `--no-refresh`) for automation and scripting.
- **CI/CD Ready**: Automated GitHub Actions workflow building `FlyPicture.dll`, `FlyPicture.exe`, and `FlyPicture-vX.Y.Z-win64.zip` from source using Zig.
