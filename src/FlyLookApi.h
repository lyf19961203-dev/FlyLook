#pragma once
#include <windows.h>

#pragma pack(push, 8)
struct FlyPreviewResult {
    HBITMAP hBitmap;         // 32bpp top-down premultiplied BGRA DIBSection (caller owns & DeleteObject)
    int renderedWidth;       // Rendered bitmap width in pixels
    int renderedHeight;      // Rendered bitmap height in pixels
    int sourceWidth;         // True original artwork width in pixels (0 if vector/physical-only)
    int sourceHeight;        // True original artwork height in pixels (0 if vector/physical-only)
    int pageCount;           // Total pages/artboards/frames (>= 1)
    int currentPage;         // 0-based page index actually rendered
    float pageWidthMm;       // Physical width in mm (PDF/AI/EPS/CDR; 0 if raster)
    float pageHeightMm;      // Physical height in mm (PDF/AI/EPS/CDR; 0 if raster)
    BOOL hasTransparency;    // TRUE if artwork contains semi/fully transparent pixels
    BOOL isFastStage;        // TRUE if returned by fast Stage-1 pass (HD Stage-2 still pending)
    wchar_t formatLabel[32]; // e.g. L"AI", L"PDF", L"PSD", L"CDR", L"JPG", L"PNG", L"WEBP", L"GIF"
    wchar_t colorInfo[96];   // e.g. L"CMYK 8-bit (ICC)", L"RGB 8-bit (ICC)", L"Vector"
};
#pragma pack(pop)

// Full HD / Full-Precision preview (pass maxEdgePx == 0 for true native full-precision viewer mode)
using PFN_FlyLookRenderPreviewW = HRESULT (WINAPI *)(
    const wchar_t *filePath,
    int maxEdgePx,
    int pageIndex,
    FlyPreviewResult *outResult
);

// Stage-1 instant preview (< 10 ms) for large AI/PDF/PSD/PSB so viewer NEVER shows a black screen while loading HD
using PFN_FlyLookRenderFastPreviewW = HRESULT (WINAPI *)(
    const wchar_t *filePath,
    int maxEdgePx,
    FlyPreviewResult *outResult
);

// Ultra-fast thumbnail extractor for Folder Grid Quick Preview gallery (no top banner, 1-10 ms per tile)
using PFN_FlyLookRenderFolderThumbW = HRESULT (WINAPI *)(
    const wchar_t *filePath,
    int thumbPx,
    HBITMAP *outBitmap,
    BOOL *outHasAlpha
);

// Lossless viewport-tiled vector re-rasterization (.ai / .pdf / .svg / .dxf at ANY zoom level, zero mosaic!)
using PFN_FlyLookRenderVectorRegionW = HRESULT (WINAPI *)(
    const wchar_t *filePath,
    int pageIndex,
    float normX,
    float normY,
    float normW,
    float normH,
    int outPxW,
    int outPxH,
    HBITMAP *outBitmap
);
