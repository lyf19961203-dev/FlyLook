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
    wchar_t formatLabel[32]; // e.g. L"AI", L"PDF", L"PSD", L"CDR", L"JPG", L"PNG", L"SVG", L"EPS"
    wchar_t colorInfo[96];   // e.g. L"CMYK 8-bit", L"CMYK 300 DPI · 内嵌预览 512×256", L"Vector"
};
#pragma pack(pop)

using PFN_FlyLookRenderPreviewW = HRESULT (WINAPI *)(
    const wchar_t *filePath,
    int maxEdgePx,
    int pageIndex,
    FlyPreviewResult *outResult
);
