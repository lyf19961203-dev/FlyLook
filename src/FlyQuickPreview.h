#pragma once
// FlyQuickPreview.h — FlyLook v1.5.0 GPU-Accelerated Direct2D Spacebar Preview,
// Lossless Infinite Vector Zoom (.ai/.pdf/.svg/.dxf), Multi-Page PDF Drag-Reorder & Delete Organizer,
// 4-Thread Parallel Folder Gallery, Smart 1:1 Double-Click Viewer & Zero-Lag Decoupled Hook Micro-Thread
// Zero external dependencies (pure Win32 + Direct2D + DirectWrite + COM IShellWindows + DWM)

#include "FlyLookApi.h"
#include "FlyTheme.h"
#include "FlyPdfEditor.h"

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <exdisp.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commctrl.h>
#include <oleauto.h>
#include <servprov.h>

#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

static std::wstring GetInstallDir();
static std::wstring GetExePath();
static std::wstring GetExeDir();
static bool FileExists(const std::wstring &path);
static void RefreshSystemThumbCache();

namespace FlyUpdater {
static bool StartDownloadPdfiumAsync(HWND notifyWnd, UINT doneMsg,
                                     const std::wstring &installDir, const std::wstring &exeDir);
}

namespace FlyPreview {

static const wchar_t *kTrayMutexName  = L"Local\\FlyLookQuickPreviewTrayMutex";
static const wchar_t *kTrayWndClass   = L"FlyLookTrayHostWindow";
static const wchar_t *kViewerWndClass = L"FlyLookQuickPreviewWindow";
static const wchar_t *kRunRegKey      = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t *kRunValueName   = L"FlyLookTray";

enum TrayMsg : UINT {
    WM_APP_TRAY_ICON         = WM_APP + 10,
    WM_APP_TRIGGER_SPACE     = WM_APP + 11,
    WM_APP_RENDER_DONE       = WM_APP + 12,
    WM_APP_RENDER_FAST       = WM_APP + 13,
    WM_APP_FOLDER_TILE_DONE  = WM_APP + 14,
    WM_APP_QUIT_TRAY         = WM_APP + 15,
    WM_APP_SIBLINGS_READY    = WM_APP + 16,
    WM_APP_THEME_CHANGED     = WM_APP + 17,
    WM_APP_VECTOR_TILE_DONE  = WM_APP + 18,
    WM_APP_PDF_PAGE_TILE     = WM_APP + 19,
    WM_APP_PDFIUM_READY      = WM_APP + 20,
    WM_APP_PREFETCH_DONE     = WM_APP + 21
};

enum TrayMenuCmd : UINT {
    IDM_TRAY_OPEN_SETTINGS = 4001,
    IDM_TRAY_REFRESH_CACHE = 4002,
    IDM_TRAY_TOGGLE_PAUSE  = 4003,
    IDM_TRAY_EXIT          = 4004
};

static constexpr UINT_PTR kTimerShimmerId      = 901;
static constexpr UINT_PTR kTimerFolderFlushId  = 902;
static constexpr UINT_PTR kTimerVectorRefineId = 903;
static constexpr UINT_PTR kTimerViewerToastId  = 904;

template <typename T>
static void SafeRel(T *&p) {
    if (p) { p->Release(); p = nullptr; }
}

// ============================================================================
// Extension Classification & Format Badge Colors (incl. CAD: DWG / DXF / DWF)
// ============================================================================

static std::wstring LowerExt(const std::wstring &path) {
    size_t dot = path.find_last_of(L'.');
    size_t slash = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash)) return L"";
    std::wstring e = path.substr(dot);
    for (auto &c : e) c = static_cast<wchar_t>(towlower(c));
    return e;
}

static std::wstring FileNameOf(const std::wstring &path) {
    size_t pos = path.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? path.substr(pos + 1) : path;
}

static bool IsVisualPreviewExt(const std::wstring &ext) {
    static const wchar_t *kExts[] = {
        L".ai", L".pdf", L".psd", L".psb", L".svg", L".eps", L".cdr",
        L".sketch", L".fig", L".afdesign", L".afphoto", L".afpub",
        L".tga", L".hdr", L".dds",
        L".dwg", L".dxf", L".dwf", L".dwfx",
        L".jpg", L".jpeg", L".jfif", L".png", L".webp", L".gif", L".bmp",
        L".tif", L".tiff", L".ico", L".heic", L".avif", L".wdp", L".jxr"
    };
    for (const wchar_t *k : kExts) if (ext == k) return true;
    return false;
}

static bool IsStandardRasterExt(const std::wstring &ext) {
    static const wchar_t *kExts[] = {
        L".jpg", L".jpeg", L".jfif", L".png", L".webp", L".gif", L".bmp",
        L".tif", L".tiff", L".ico", L".heic", L".avif", L".wdp", L".jxr"
    };
    for (const wchar_t *k : kExts) if (ext == k) return true;
    return false;
}

static bool IsLosslessVectorExt(const std::wstring &ext) {
    return (ext == L".ai" || ext == L".pdf" || ext == L".svg" || ext == L".dxf" || ext == L".dwg");
}

static bool IsTextPreviewExt(const std::wstring &ext) {
    static const wchar_t *kExts[] = {
        L".txt", L".md", L".json", L".xml", L".csv", L".log", L".ini",
        L".cfg", L".yaml", L".yml", L".css", L".js", L".ts", L".html",
        L".htm", L".py", L".c", L".cpp", L".h", L".hpp", L".ps1", L".bat",
        L".cmd", L".sh", L".sql", L".gitignore", L".license"
    };
    for (const wchar_t *k : kExts) if (ext == k) return true;
    return false;
}

static D2D1_COLOR_F BadgeColorD2D(const std::wstring &lbl) {
    if (lbl == L"AI")                                      return FlyTheme::Hex(0xF58210);
    if (lbl == L"PDF")                                     return FlyTheme::Hex(0xDC2E2E);
    if (lbl == L"PSD" || lbl == L"PSB")                    return FlyTheme::Hex(0x0084E8);
    if (lbl == L"CDR" || lbl == L"SVG")                    return FlyTheme::Hex(0x16A34A);
    if (lbl == L"EPS")                                     return FlyTheme::Hex(0x8B44D6);
    if (lbl == L"SKETCH")                                  return FlyTheme::Hex(0xE6A50C);
    if (lbl == L"FIG")                                     return FlyTheme::Hex(0xA259FF);
    if (lbl == L"AFDESIGN" || lbl == L"AFPHOTO" || lbl == L"AFPUB") return FlyTheme::Hex(0x2A86D2);
    if (lbl == L"TGA" || lbl == L"HDR" || lbl == L"DDS")   return FlyTheme::Hex(0x5E6C84);
    if (lbl == L"DWG")                                     return FlyTheme::Hex(0x0D9488);
    if (lbl == L"DXF")                                     return FlyTheme::Hex(0x0891B2);
    if (lbl == L"DWF" || lbl == L"DWFX")                   return FlyTheme::Hex(0x0284C7);
    if (lbl == L"TEXT")                                    return FlyTheme::Hex(0x475569);
    if (lbl == L"FOLDER")                                  return FlyTheme::Hex(0xD99B26);
    if (lbl == L"WEBP" || lbl == L"GIF")                   return FlyTheme::Hex(0x10A394);
    return FlyTheme::Hex(0x0E96B2);
}

static std::wstring FormatFileSizeW(uint64_t bytes) {
    wchar_t buf[64] = {};
    if (bytes >= 1024ull * 1024ull * 1024ull) {
        _snwprintf(buf, 63, L"%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ull * 1024ull) {
        _snwprintf(buf, 63, L"%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ull) {
        _snwprintf(buf, 63, L"%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        _snwprintf(buf, 63, L"%llu B", static_cast<unsigned long long>(bytes));
    }
    return buf;
}

// Exact trimmed decimal formatter (never loses precision via %.2g rounding: 1280 mm -> "1.28", 3058 mm -> "3.058")
static std::wstring FormatExactDecimalW(double val, int maxDecimals) {
    wchar_t fmt[16] = {};
    _snwprintf(fmt, 15, L"%%.%df", maxDecimals);
    wchar_t buf[64] = {};
    _snwprintf(buf, 63, fmt, val);
    std::wstring s(buf);
    if (s.find(L'.') != std::wstring::npos) {
        while (!s.empty() && s.back() == L'0') s.pop_back();
        if (!s.empty() && s.back() == L'.') s.pop_back();
    }
    return s;
}

static void LaunchOrFocusSettingsWindow() {
    HWND existing = FindWindowW(L"FlyLookSettingsWindow", nullptr);
    if (existing && IsWindow(existing)) {
        if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
        ShowWindow(existing, SW_SHOW);
        SetForegroundWindow(existing);
        return;
    }
    std::wstring exe = GetInstallDir() + L"\\FlyLook.exe";
    if (!FileExists(exe)) exe = GetExePath();
    ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// ============================================================================
// Dynamic Loader for FlyLook.dll Exports
// ============================================================================

static HMODULE g_hRenderDll = nullptr;
static PFN_FlyLookRenderPreviewW      g_pfnRenderPreview      = nullptr;
static PFN_FlyLookRenderFastPreviewW  g_pfnRenderFastPreview  = nullptr;
static PFN_FlyLookRenderFolderThumbW  g_pfnRenderFolderThumb  = nullptr;
using PFN_FlyLookGetDxfInfoW = HRESULT (WINAPI *)(const wchar_t *, int *, double *, double *, double *, double *, wchar_t *, int);
using PFN_FlyLookSetDxfLayerHiddenW = HRESULT (WINAPI *)(const wchar_t *, const int *, int);

static PFN_FlyLookRenderVectorRegionW g_pfnRenderVectorRegion = nullptr;
static PFN_FlyLookGetDxfInfoW       g_pfnGetDxfInfo         = nullptr;
static PFN_FlyLookSetDxfLayerHiddenW g_pfnSetDxfLayerHidden  = nullptr;
static SRWLOCK g_dllLoadLock = SRWLOCK_INIT;

static bool EnsureRenderDllLoaded() {
    AcquireSRWLockShared(&g_dllLoadLock);
    bool ready = (g_pfnRenderPreview != nullptr);
    ReleaseSRWLockShared(&g_dllLoadLock);
    if (ready) return true;

    AcquireSRWLockExclusive(&g_dllLoadLock);
    if (g_pfnRenderPreview) { ReleaseSRWLockExclusive(&g_dllLoadLock); return true; }

    std::wstring candidates[2] = {
        GetExeDir() + L"\\FlyLook.dll",
        GetInstallDir() + L"\\FlyLook.dll"
    };
    for (const auto &p : candidates) {
        if (FileExists(p)) {
            HMODULE hm = LoadLibraryW(p.c_str());
            if (hm) {
                auto p1 = reinterpret_cast<PFN_FlyLookRenderPreviewW>(GetProcAddress(hm, "FlyLookRenderPreviewW"));
                if (p1) {
                    g_hRenderDll = hm;
                    g_pfnRenderPreview      = p1;
                    g_pfnRenderFastPreview  = reinterpret_cast<PFN_FlyLookRenderFastPreviewW>(GetProcAddress(hm, "FlyLookRenderFastPreviewW"));
                    g_pfnRenderFolderThumb  = reinterpret_cast<PFN_FlyLookRenderFolderThumbW>(GetProcAddress(hm, "FlyLookRenderFolderThumbW"));
                    g_pfnRenderVectorRegion = reinterpret_cast<PFN_FlyLookRenderVectorRegionW>(GetProcAddress(hm, "FlyLookRenderVectorRegionW"));
                    g_pfnGetDxfInfo         = reinterpret_cast<PFN_FlyLookGetDxfInfoW>(GetProcAddress(hm, "FlyLookGetDxfInfoW"));
                    g_pfnSetDxfLayerHidden  = reinterpret_cast<PFN_FlyLookSetDxfLayerHiddenW>(GetProcAddress(hm, "FlyLookSetDxfLayerHiddenW"));
                    ReleaseSRWLockExclusive(&g_dllLoadLock);
                    return true;
                }
                FreeLibrary(hm);
            }
        }
    }
    ReleaseSRWLockExclusive(&g_dllLoadLock);
    return false;
}

// ============================================================================
// GPU Direct2D Bitmap Upload Helpers (HBITMAP / HICON -> ID2D1Bitmap in VRAM)
// ============================================================================

static ID2D1Bitmap *CreateD2DBitmapFromHBitmap(ID2D1RenderTarget *rt, HBITMAP hbmp, bool hasAlpha) {
    if (!rt || !hbmp) return nullptr;
    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                          hasAlpha ? D2D1_ALPHA_MODE_PREMULTIPLIED : D2D1_ALPHA_MODE_IGNORE),
        96.0f, 96.0f);

    // Zero-copy fast path: top-down 32bpp DIBSECTION (used by FlyLook.dll PDFium/WIC/D2D renderers!)
    // Eliminates 35-50 MB std::vector heap allocation + kernel GetDIBits copy on the UI thread!
    DIBSECTION ds = {};
    if (GetObjectW(hbmp, sizeof(ds), &ds) == sizeof(ds) &&
        ds.dsBm.bmBits != nullptr &&
        ds.dsBmih.biBitCount == 32 &&
        ds.dsBmih.biCompression == BI_RGB &&
        ds.dsBmih.biWidth > 0 && ds.dsBmih.biHeight < 0) {
        UINT32 w = static_cast<UINT32>(ds.dsBmih.biWidth);
        UINT32 h = static_cast<UINT32>(-ds.dsBmih.biHeight);
        UINT32 pitch = (ds.dsBm.bmWidthBytes > 0) ? static_cast<UINT32>(ds.dsBm.bmWidthBytes) : (w * 4u);
        ID2D1Bitmap *outBmp = nullptr;
        if (SUCCEEDED(rt->CreateBitmap(D2D1::SizeU(w, h), ds.dsBm.bmBits, pitch, props, &outBmp)) && outBmp) {
            return outBmp;
        }
    }

    BITMAP bm = {};
    if (GetObjectW(hbmp, sizeof(bm), &bm) <= 0 || bm.bmWidth <= 0 || bm.bmHeight == 0) return nullptr;
    int w = bm.bmWidth;
    int h = (bm.bmHeight < 0) ? -bm.bmHeight : bm.bmHeight;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    std::vector<uint8_t> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    HDC hdc = GetDC(nullptr);
    int got = GetDIBits(hdc, hbmp, 0, static_cast<UINT>(h), pixels.data(), &bmi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, hdc);
    if (got == 0) return nullptr;

    ID2D1Bitmap *outBmp = nullptr;
    if (FAILED(rt->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(w), static_cast<UINT32>(h)),
                                pixels.data(), static_cast<UINT32>(w * 4), props, &outBmp))) {
        return nullptr;
    }
    return outBmp;
}

static ID2D1Bitmap *CreateD2DBitmapFromHIcon(ID2D1RenderTarget *rt, HICON hIcon, int sz = 48) {
    if (!rt || !hIcon) return nullptr;
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sz;
    bmi.bmiHeader.biHeight = -sz;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void *pBits = nullptr;
    HDC memDc = CreateCompatibleDC(nullptr);
    HBITMAP hDib = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (!hDib || !pBits) {
        if (hDib) DeleteObject(hDib);
        DeleteDC(memDc);
        return nullptr;
    }
    memset(pBits, 0, static_cast<size_t>(sz) * static_cast<size_t>(sz) * 4u);
    HGDIOBJ old = SelectObject(memDc, hDib);
    DrawIconEx(memDc, 0, 0, hIcon, sz, sz, 0, nullptr, DI_NORMAL);
    SelectObject(memDc, old);
    DeleteDC(memDc);

    auto *px = static_cast<uint8_t *>(pBits);
    const size_t n = static_cast<size_t>(sz) * static_cast<size_t>(sz);
    bool anyAlpha = false;
    for (size_t i = 0; i < n; ++i) if (px[i * 4 + 3] != 0) { anyAlpha = true; break; }
    if (anyAlpha) {
        for (size_t i = 0; i < n; ++i) {
            uint32_t a = px[i * 4 + 3];
            px[i * 4 + 0] = static_cast<uint8_t>((px[i * 4 + 0] * a + 127u) / 255u);
            px[i * 4 + 1] = static_cast<uint8_t>((px[i * 4 + 1] * a + 127u) / 255u);
            px[i * 4 + 2] = static_cast<uint8_t>((px[i * 4 + 2] * a + 127u) / 255u);
        }
    }

    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    ID2D1Bitmap *outBmp = nullptr;
    rt->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(sz), static_cast<UINT32>(sz)),
                     pBits, static_cast<UINT32>(sz * 4), props, &outBmp);
    DeleteObject(hDib);
    return outBmp;
}

// ============================================================================
// Explorer / Desktop Fast Selection Query (< 2ms — Async Sibling Enumeration!)
// ============================================================================

struct ExplorerContext {
    std::wstring selectedPath;
    std::vector<std::wstring> siblings;
    int selectedIndex = -1;
    HWND sourceHwnd = nullptr;
};

static bool ExtractSelectedPathFast(IShellView *pView, ExplorerContext &out) {
    if (!pView) return false;
    IFolderView *pFv = nullptr;
    if (FAILED(pView->QueryInterface(IID_IFolderView, reinterpret_cast<void **>(&pFv))) || !pFv) return false;

    IShellFolder *pFolder = nullptr;
    if (FAILED(pFv->GetFolder(IID_IShellFolder, reinterpret_cast<void **>(&pFolder))) || !pFolder) {
        pFv->Release();
        return false;
    }

    IEnumIDList *pSelEnum = nullptr;
    if (SUCCEEDED(pFv->Items(SVGIO_SELECTION, IID_IEnumIDList, reinterpret_cast<void **>(&pSelEnum))) && pSelEnum) {
        PITEMID_CHILD pidl = nullptr;
        ULONG fetched = 0;
        if (pSelEnum->Next(1, &pidl, &fetched) == S_OK && fetched == 1 && pidl) {
            STRRET sr = {};
            sr.uType = STRRET_WSTR;
            if (SUCCEEDED(pFolder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &sr))) {
                wchar_t pathBuf[MAX_PATH * 4] = {};
                if (SUCCEEDED(StrRetToBufW(&sr, pidl, pathBuf, ARRAYSIZE(pathBuf)))) {
                    out.selectedPath = pathBuf;
                }
            }
            CoTaskMemFree(pidl);
        }
        pSelEnum->Release();
    }

    pFolder->Release();
    pFv->Release();

    if (out.selectedPath.empty()) return false;
    out.siblings.clear();
    out.siblings.push_back(out.selectedPath);
    out.selectedIndex = 0;
    return true;
}

static void PopulateDirectorySiblingsSync(const std::wstring &selectedPath, std::vector<std::wstring> &siblings, int &selectedIndex) {
    siblings.clear();
    selectedIndex = -1;
    size_t slash = selectedPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        siblings.push_back(selectedPath);
        selectedIndex = 0;
        return;
    }
    std::wstring dir = selectedPath.substr(0, slash);
    WIN32_FIND_DATAW fd = {};
    HANDLE hf = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) continue;
            bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            std::wstring full = dir + L"\\" + fd.cFileName;
            bool isSel = (_wcsicmp(full.c_str(), selectedPath.c_str()) == 0);
            if (isSel || (!isDir && (IsVisualPreviewExt(LowerExt(full)) || IsTextPreviewExt(LowerExt(full))))) {
                siblings.push_back(std::move(full));
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    std::sort(siblings.begin(), siblings.end(), [](const std::wstring &a, const std::wstring &b) {
        return StrCmpLogicalW(a.c_str(), b.c_str()) < 0;
    });
    for (size_t i = 0; i < siblings.size(); ++i) {
        if (_wcsicmp(siblings[i].c_str(), selectedPath.c_str()) == 0) {
            selectedIndex = static_cast<int>(i);
            break;
        }
    }
    if (selectedIndex < 0) {
        siblings.push_back(selectedPath);
        selectedIndex = static_cast<int>(siblings.size()) - 1;
    }
}

static bool QueryExplorerSelectionFast(HWND fgHwnd, ExplorerContext &out) {
    out = ExplorerContext{};
    out.sourceHwnd = fgHwnd;
    if (!fgHwnd) return false;

    wchar_t cls[64] = {};
    GetClassNameW(fgHwnd, cls, ARRAYSIZE(cls));
    bool isDesktop = (_wcsicmp(cls, L"Progman") == 0 || _wcsicmp(cls, L"WorkerW") == 0);

    // Cache IShellWindows COM proxy per STA thread (avoids cross-process CoCreateInstance on every spacebar!)
    static thread_local IShellWindows *s_pSw = nullptr;
    if (s_pSw) {
        long testCnt = 0;
        if (FAILED(s_pSw->get_Count(&testCnt))) {
            s_pSw->Release();
            s_pSw = nullptr;
        }
    }
    if (!s_pSw) {
        if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows,
                                    reinterpret_cast<void **>(&s_pSw))) || !s_pSw) {
            return false;
        }
    }
    IShellWindows *pSw = s_pSw;
    pSw->AddRef();

    bool ok = false;
    if (isDesktop) {
        VARIANT vtEmpty = {}; VariantInit(&vtEmpty);
        long lHwnd = 0;
        IDispatch *pDisp = nullptr;
        if (SUCCEEDED(pSw->FindWindowSW(&vtEmpty, &vtEmpty, SWC_DESKTOP, &lHwnd, SWFO_NEEDDISPATCH, &pDisp)) && pDisp) {
            IServiceProvider *pSp = nullptr;
            if (SUCCEEDED(pDisp->QueryInterface(IID_IServiceProvider, reinterpret_cast<void **>(&pSp))) && pSp) {
                IShellBrowser *pSb = nullptr;
                if (SUCCEEDED(pSp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, reinterpret_cast<void **>(&pSb))) && pSb) {
                    IShellView *pView = nullptr;
                    if (SUCCEEDED(pSb->QueryActiveShellView(&pView)) && pView) {
                        ok = ExtractSelectedPathFast(pView, out);
                        pView->Release();
                    }
                    pSb->Release();
                }
                pSp->Release();
            }
            pDisp->Release();
        }
    } else {
        HWND activeTab = FindWindowExW(fgHwnd, nullptr, L"ShellTabWindowClass", nullptr);
        long count = 0;
        pSw->get_Count(&count);
        for (long i = 0; i < count && !ok; ++i) {
            VARIANT vi; VariantInit(&vi); vi.vt = VT_I4; vi.lVal = i;
            IDispatch *pDisp = nullptr;
            if (SUCCEEDED(pSw->Item(vi, &pDisp)) && pDisp) {
                IWebBrowserApp *pWb = nullptr;
                if (SUCCEEDED(pDisp->QueryInterface(IID_IWebBrowserApp, reinterpret_cast<void **>(&pWb))) && pWb) {
                    SHANDLE_PTR wbHwnd = 0;
                    if (SUCCEEDED(pWb->get_HWND(&wbHwnd)) && reinterpret_cast<HWND>(wbHwnd) == fgHwnd) {
                        IServiceProvider *pSp = nullptr;
                        if (SUCCEEDED(pWb->QueryInterface(IID_IServiceProvider, reinterpret_cast<void **>(&pSp))) && pSp) {
                            IShellBrowser *pSb = nullptr;
                            if (SUCCEEDED(pSp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser,
                                                            reinterpret_cast<void **>(&pSb))) && pSb) {
                                HWND tabHwnd = nullptr;
                                pSb->GetWindow(&tabHwnd);
                                bool tabMatches = (!activeTab || tabHwnd == activeTab);
                                if (tabMatches) {
                                    IShellView *pView = nullptr;
                                    if (SUCCEEDED(pSb->QueryActiveShellView(&pView)) && pView) {
                                        ok = ExtractSelectedPathFast(pView, out);
                                        pView->Release();
                                    }
                                }
                                pSb->Release();
                            }
                            pSp->Release();
                        }
                    }
                    pWb->Release();
                }
                pDisp->Release();
            }
        }
    }
    pSw->Release();
    return ok;
}

// ============================================================================
// Data Structures & Async Workers (Preview, Vector Tile, Folder Pool, PDF Organizer)
// ============================================================================

enum class PreviewContentKind {
    Loading,
    Visual,
    Text,
    FolderGrid,
    PdfOrganizer,
    InfoCard,
    Error
};

struct FolderTileItem {
    std::wstring path;
    std::wstring name;
    std::wstring extLabel;
    bool isDirectory = false;
    uint64_t sizeBytes = 0;
    HBITMAP hThumb = nullptr;
    ID2D1Bitmap *d2dBmp = nullptr;
    int thumbW = 0;
    int thumbH = 0;
    BOOL hasAlpha = FALSE;
    HICON hIcon = nullptr;
    bool loaded = false;
    D2D1_RECT_F rcHit = {};
};

struct FolderTileUpdate {
    LONG generation = 0;
    int index = -1;
    HBITMAP hThumb = nullptr;
    int thumbW = 0;
    int thumbH = 0;
    BOOL hasAlpha = FALSE;
    HICON hIcon = nullptr;
};

struct PdfPageCard {
    int cardUid = 0;              // Unique card ID (supports merging even duplicate PDFs cleanly!)
    std::wstring sourcePdfPath;   // Source file path for this page (enables multi-PDF merge!)
    int origPageIdx = 0;          // 0-based index in sourcePdfPath
    int rotateDeg = 0;            // 0, 90, 180, 270 CW delta (live GPU preview + lossless PDF save)
    HBITMAP hThumb = nullptr;
    ID2D1Bitmap *d2dBmp = nullptr;
    int thumbW = 0;
    int thumbH = 0;
    BOOL hasAlpha = FALSE;
    D2D1_RECT_F rcCard = {};
    D2D1_RECT_F rcRotCw = {};
    D2D1_RECT_F rcRotCcw = {};
    D2D1_RECT_F rcDel = {};
    D2D1_RECT_F rcCheck = {};
};

struct PdfUndoItem {
    int cardUid = 0;
    std::wstring sourcePdfPath;
    int origPageIdx = 0;
    int rotateDeg = 0;
};

struct PdfPageTileUpdate {
    LONG generation = 0;
    int cardUid = 0;
    std::wstring sourcePdfPath;
    int origPageIdx = 0;
    HBITMAP hThumb = nullptr;
    int thumbW = 0;
    int thumbH = 0;
    BOOL hasAlpha = FALSE;
};

struct VectorTileResult {
    LONG generation = 0;
    int pageIndex = 0;
    float normX = 0.0f, normY = 0.0f, normW = 1.0f, normH = 1.0f;
    HBITMAP hBitmap = nullptr;
};

static bool TryConvertDwgToTempDxf(const std::wstring &dwgPath, std::wstring &outTempDxf);

static SRWLOCK g_dwgCacheLock = SRWLOCK_INIT;
static std::wstring g_dwgCacheSrc;
static std::wstring g_dwgCacheDxf;
static uint64_t g_dwgCacheSize = 0;
static FILETIME g_dwgCacheMtime = {};

static bool GetOrConvertDwgDxfCached(const std::wstring &dwgPath, std::wstring &outDxf) {
    outDxf.clear();
    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (!GetFileAttributesExW(dwgPath.c_str(), GetFileExInfoStandard, &fad)) return false;
    ULARGE_INTEGER u = {}; u.LowPart = fad.nFileSizeLow; u.HighPart = fad.nFileSizeHigh;

    AcquireSRWLockShared(&g_dwgCacheLock);
    bool hit = (!g_dwgCacheDxf.empty() &&
                _wcsicmp(g_dwgCacheSrc.c_str(), dwgPath.c_str()) == 0 &&
                g_dwgCacheSize == u.QuadPart &&
                CompareFileTime(&g_dwgCacheMtime, &fad.ftLastWriteTime) == 0 &&
                GetFileAttributesW(g_dwgCacheDxf.c_str()) != INVALID_FILE_ATTRIBUTES);
    if (hit) outDxf = g_dwgCacheDxf;
    ReleaseSRWLockShared(&g_dwgCacheLock);
    if (hit) return true;

    std::wstring tmpDxf;
    if (!TryConvertDwgToTempDxf(dwgPath, tmpDxf)) return false;

    AcquireSRWLockExclusive(&g_dwgCacheLock);
    if (!g_dwgCacheDxf.empty() && _wcsicmp(g_dwgCacheDxf.c_str(), tmpDxf.c_str()) != 0) {
        DeleteFileW(g_dwgCacheDxf.c_str());
    }
    g_dwgCacheSrc = dwgPath;
    g_dwgCacheDxf = tmpDxf;
    g_dwgCacheSize = u.QuadPart;
    g_dwgCacheMtime = fad.ftLastWriteTime;
    outDxf = tmpDxf;
    ReleaseSRWLockExclusive(&g_dwgCacheLock);
    return true;
}

struct RenderWorkerResult {
    LONG generation = 0;
    std::wstring filePath;
    PreviewContentKind kind = PreviewContentKind::InfoCard;
    FlyPreviewResult visual = {};
    ID2D1Bitmap *d2dBmp = nullptr;
    ID2D1Bitmap *d2dIcon = nullptr;
    std::wstring textContent;
    std::wstring typeDesc;
    std::wstring modifiedTime;
    uint64_t fileSizeBytes = 0;
    bool isDirectory = false;
    bool isStage1Fast = false;
    bool isFullNative1to1 = false;
    HICON hShellIcon = nullptr;
    std::wstring errText;
};

struct SiblingScanResult {
    LONG generation = 0;
    std::wstring selectedPath;
    std::vector<std::wstring> siblings;
    int selectedIndex = 0;
};

struct SiblingScanArgs {
    HWND targetWnd = nullptr;
    LONG generation = 0;
    std::wstring selectedPath;
};

static DWORD WINAPI SiblingScanThreadProc(LPVOID param) {
    auto *args = static_cast<SiblingScanArgs *>(param);
    if (!args) return 0;
    auto *res = new SiblingScanResult();
    res->generation = args->generation;
    res->selectedPath = args->selectedPath;
    PopulateDirectorySiblingsSync(args->selectedPath, res->siblings, res->selectedIndex);
    HWND target = args->targetWnd;
    delete args;
    if (!target || !IsWindow(target) || !PostMessageW(target, WM_APP_SIBLINGS_READY, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
    }
    return 0;
}

static std::wstring LoadUtfTextPreview(const std::wstring &path) {
    HANDLE hf = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return L"";
    constexpr DWORD kMaxRead = 48u * 1024u;
    std::vector<uint8_t> buf(kMaxRead + 4, 0);
    DWORD got = 0;
    ReadFile(hf, buf.data(), kMaxRead, &got, nullptr);
    CloseHandle(hf);
    if (got == 0) return L"（空文件）";

    if (got >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        return std::wstring(reinterpret_cast<const wchar_t *>(buf.data() + 2), (got - 2) / 2);
    }
    const char *src = reinterpret_cast<const char *>(buf.data());
    int len = static_cast<int>(got);
    if (got >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) { src += 3; len -= 3; }
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, len, nullptr, 0);
    UINT cp = CP_UTF8;
    if (wlen <= 0) { cp = CP_ACP; wlen = MultiByteToWideChar(CP_ACP, 0, src, len, nullptr, 0); }
    if (wlen <= 0) return L"（无法以文本解码该文件）";
    std::wstring out(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(cp, 0, src, len, &out[0], wlen);
    if (got >= kMaxRead) out += L"\r\n\r\n…（仅展示前 48 KB 内容，按 Enter 用默认程序打开完整文件）";
    return out;
}

static void FillCommonFileMeta(const std::wstring &path, RenderWorkerResult &res) {
    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        res.isDirectory = (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        ULARGE_INTEGER sz = {};
        sz.LowPart = fad.nFileSizeLow;
        sz.HighPart = fad.nFileSizeHigh;
        res.fileSizeBytes = sz.QuadPart;
        FILETIME lft = {};
        SYSTEMTIME st = {};
        if (FileTimeToLocalFileTime(&fad.ftLastWriteTime, &lft) && FileTimeToSystemTime(&lft, &st)) {
            wchar_t tbuf[64] = {};
            _snwprintf(tbuf, 63, L"%04u-%02u-%02u %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
            res.modifiedTime = tbuf;
        }
    }
}

struct RenderTaskArgs {
    HWND targetWnd = nullptr;
    volatile LONG *pLiveGen = nullptr;
    LONG generation = 0;
    std::wstring filePath;
    int maxEdgePx = 2200;
    int pageIndex = 0;
    bool skipStage1 = false;
};

// ============================================================================
// Persistent Preemptive Render & Prefetch Workers (Zero CreateThread Storms!)
// Replaces per-flip CreateThread + CoInitializeEx overhead with 2 idle-sleeping
// workers that automatically coalesce/preempt stale rapid-flip tasks!
// ============================================================================

struct PrefetchTaskArgs {
    HWND targetWnd = nullptr;
    std::wstring filePath;
    int pageIndex = 0;
    int maxEdgePx = 2200;
    uint64_t fileSize = 0;
    uint64_t lastWriteTime = 0;
};

struct PrefetchDonePayload {
    std::wstring filePath;
    int pageIndex = 0;
    int maxEdgePx = 2200;
    uint64_t fileSize = 0;
    uint64_t lastWriteTime = 0;
    RenderWorkerResult *res = nullptr;
};

struct PersistentRenderWorker {
    SRWLOCK lock = SRWLOCK_INIT;
    CONDITION_VARIABLE cv = CONDITION_VARIABLE_INIT;
    HANDLE hThread = nullptr;
    std::vector<RenderTaskArgs *> queue;

    static void ExecuteTask(RenderTaskArgs *args, bool dllOk) {
        if (!args) return;
        auto isStale = [&]() -> bool {
            return !args->targetWnd || !IsWindow(args->targetWnd) ||
                   (args->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(args->pLiveGen), 0, 0) != args->generation);
        };
        if (isStale()) { delete args; return; }

        std::wstring ext = LowerExt(args->filePath);
        bool isVisual = IsVisualPreviewExt(ext);

        if (!args->skipStage1 && isVisual && args->pageIndex == 0 && dllOk && g_pfnRenderFastPreview && !isStale()) {
            auto *fast = new RenderWorkerResult();
            fast->generation = args->generation;
            fast->filePath = args->filePath;
            fast->isStage1Fast = true;
            FillCommonFileMeta(args->filePath, *fast);
            if (SUCCEEDED(g_pfnRenderFastPreview(args->filePath.c_str(), 1200, &fast->visual)) && fast->visual.hBitmap) {
                fast->kind = PreviewContentKind::Visual;
                if (!PostMessageW(args->targetWnd, WM_APP_RENDER_FAST, 0, reinterpret_cast<LPARAM>(fast))) {
                    DeleteObject(fast->visual.hBitmap);
                    delete fast;
                }
            } else {
                delete fast;
            }
        }

        if (isStale()) { delete args; return; }

        auto *res = new RenderWorkerResult();
        res->generation = args->generation;
        res->filePath = args->filePath;
        res->isFullNative1to1 = (args->maxEdgePx == 0);
        FillCommonFileMeta(args->filePath, *res);

        if (isVisual) {
            if (dllOk && g_pfnRenderPreview) {
                std::wstring renderTarget = args->filePath;
                std::wstring cachedDxf;
                bool usedDwgVec = false;
                if (ext == L".dwg" && GetOrConvertDwgDxfCached(args->filePath, cachedDxf)) {
                    renderTarget = cachedDxf;
                    usedDwgVec = true;
                }
                HRESULT hr = g_pfnRenderPreview(renderTarget.c_str(), args->maxEdgePx, args->pageIndex, &res->visual);
                if (usedDwgVec && (FAILED(hr) || !res->visual.hBitmap)) {
                    hr = g_pfnRenderPreview(args->filePath.c_str(), args->maxEdgePx, args->pageIndex, &res->visual);
                }
                if (SUCCEEDED(hr) && res->visual.hBitmap) {
                    res->kind = PreviewContentKind::Visual;
                    if (usedDwgVec) wcscpy(res->visual.formatLabel, L"DWG");
                } else {
                    res->kind = PreviewContentKind::Error;
                    res->errText = L"未能解码该文件的高清预览（可能是纯云端占位文件、无预览图的 CAD 或损坏文件）。";
                }
            } else {
                res->kind = PreviewContentKind::Error;
                res->errText = L"未找到核心渲染引擎 FlyLook.dll。";
            }
        } else if (IsTextPreviewExt(ext)) {
            res->kind = PreviewContentKind::Text;
            wcscpy(res->visual.formatLabel, L"TEXT");
            res->textContent = LoadUtfTextPreview(args->filePath);
        } else {
            res->kind = PreviewContentKind::InfoCard;
            wcscpy(res->visual.formatLabel, L"FILE");
            SHFILEINFOW sfi = {};
            if (SHGetFileInfoW(args->filePath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_TYPENAME | SHGFI_ICON | SHGFI_LARGEICON)) {
                res->typeDesc = sfi.szTypeName;
                res->hShellIcon = sfi.hIcon;
            }
        }

        HWND target = args->targetWnd;
        delete args;
        if (!target || !IsWindow(target) || !PostMessageW(target, WM_APP_RENDER_DONE, 0, reinterpret_cast<LPARAM>(res))) {
            if (res->visual.hBitmap) DeleteObject(res->visual.hBitmap);
            if (res->hShellIcon) DestroyIcon(res->hShellIcon);
            delete res;
        }
    }

    static DWORD WINAPI ThreadProc(LPVOID param) {
        auto *self = static_cast<PersistentRenderWorker *>(param);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        bool dllOk = EnsureRenderDllLoaded();
        for (;;) {
            RenderTaskArgs *task = nullptr;
            AcquireSRWLockExclusive(&self->lock);
            while (self->queue.empty()) {
                SleepConditionVariableSRW(&self->cv, &self->lock, INFINITE, 0);
            }
            task = self->queue.back();
            self->queue.pop_back();
            ReleaseSRWLockExclusive(&self->lock);
            if (!dllOk) dllOk = EnsureRenderDllLoaded();
            ExecuteTask(task, dllOk);
        }
        CoUninitialize();
        return 0;
    }

    void Submit(RenderTaskArgs *task) {
        AcquireSRWLockExclusive(&lock);
        if (!hThread) {
            hThread = CreateThread(nullptr, 0, ThreadProc, this, 0, nullptr);
        }
        // Per-window coalescing: only preempt unstarted stale tasks for the SAME targetWnd!
        for (auto it = queue.begin(); it != queue.end(); ) {
            if ((*it)->targetWnd == task->targetWnd) {
                delete *it;
                it = queue.erase(it);
            } else {
                ++it;
            }
        }
        queue.push_back(task);
        ReleaseSRWLockExclusive(&lock);
        WakeConditionVariable(&cv);
    }
};

static PersistentRenderWorker g_renderWorker;

// Lossless Vector Region Worker (.ai / .pdf / .svg / .dxf at any zoom level!)
struct VectorRegionTaskArgs {
    HWND targetWnd = nullptr;
    volatile LONG *pLiveGen = nullptr;
    LONG generation = 0;
    std::wstring filePath;
    int pageIndex = 0;
    float normX = 0.0f, normY = 0.0f, normW = 1.0f, normH = 1.0f;
    int outPxW = 0, outPxH = 0;
};

struct PersistentAuxWorker {
    SRWLOCK lock = SRWLOCK_INIT;
    CONDITION_VARIABLE cv = CONDITION_VARIABLE_INIT;
    HANDLE hThread = nullptr;
    VectorRegionTaskArgs *pendingVec = nullptr;
    PrefetchTaskArgs *pendingPrefetch = nullptr;

    static DWORD WINAPI ThreadProc(LPVOID param) {
        auto *self = static_cast<PersistentAuxWorker *>(param);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        bool dllOk = EnsureRenderDllLoaded();
        for (;;) {
            VectorRegionTaskArgs *vec = nullptr;
            PrefetchTaskArgs *pf = nullptr;
            AcquireSRWLockExclusive(&self->lock);
            while (!self->pendingVec && !self->pendingPrefetch) {
                SleepConditionVariableSRW(&self->cv, &self->lock, INFINITE, 0);
            }
            // High-priority vector zoom tile always preempts idle prefetch!
            if (self->pendingVec) {
                vec = self->pendingVec;
                self->pendingVec = nullptr;
            } else {
                pf = self->pendingPrefetch;
                self->pendingPrefetch = nullptr;
            }
            ReleaseSRWLockExclusive(&self->lock);

            if (!dllOk) dllOk = EnsureRenderDllLoaded();

            if (vec) {
                bool stale = (!vec->targetWnd || !IsWindow(vec->targetWnd) ||
                              (vec->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(vec->pLiveGen), 0, 0) != vec->generation));
                if (!stale && dllOk && g_pfnRenderVectorRegion) {
                    std::wstring vecTarget = vec->filePath;
                    if (LowerExt(vecTarget) == L".dwg") {
                        std::wstring cachedDxf;
                        if (GetOrConvertDwgDxfCached(vecTarget, cachedDxf)) vecTarget = cachedDxf;
                    }
                    HBITMAP hb = nullptr;
                    if (SUCCEEDED(g_pfnRenderVectorRegion(vecTarget.c_str(), vec->pageIndex,
                                                          vec->normX, vec->normY, vec->normW, vec->normH,
                                                          vec->outPxW, vec->outPxH, &hb)) && hb) {
                        auto *res = new VectorTileResult();
                        res->generation = vec->generation;
                        res->pageIndex = vec->pageIndex;
                        res->normX = vec->normX; res->normY = vec->normY;
                        res->normW = vec->normW; res->normH = vec->normH;
                        res->hBitmap = hb;
                        if (!PostMessageW(vec->targetWnd, WM_APP_VECTOR_TILE_DONE, 0, reinterpret_cast<LPARAM>(res))) {
                            DeleteObject(hb);
                            delete res;
                        }
                    }
                }
                delete vec;
            } else if (pf) {
                if (pf->targetWnd && IsWindow(pf->targetWnd) && dllOk && g_pfnRenderPreview) {
                    auto *res = new RenderWorkerResult();
                    res->filePath = pf->filePath;
                    res->isFullNative1to1 = false;
                    FillCommonFileMeta(pf->filePath, *res);
                    HRESULT hr = g_pfnRenderPreview(pf->filePath.c_str(), pf->maxEdgePx, pf->pageIndex, &res->visual);
                    if (SUCCEEDED(hr) && res->visual.hBitmap) {
                        res->kind = PreviewContentKind::Visual;
                        auto *pay = new PrefetchDonePayload();
                        pay->filePath = pf->filePath;
                        pay->pageIndex = pf->pageIndex;
                        pay->maxEdgePx = pf->maxEdgePx;
                        pay->fileSize = pf->fileSize;
                        pay->lastWriteTime = pf->lastWriteTime;
                        pay->res = res;
                        if (!PostMessageW(pf->targetWnd, WM_APP_PREFETCH_DONE, 0, reinterpret_cast<LPARAM>(pay))) {
                            DeleteObject(res->visual.hBitmap);
                            delete res;
                            delete pay;
                        }
                    } else {
                        if (res->visual.hBitmap) DeleteObject(res->visual.hBitmap);
                        delete res;
                    }
                }
                delete pf;
            }
        }
        CoUninitialize();
        return 0;
    }

    void SubmitVector(VectorRegionTaskArgs *task) {
        AcquireSRWLockExclusive(&lock);
        if (!hThread) hThread = CreateThread(nullptr, 0, ThreadProc, this, 0, nullptr);
        delete pendingVec;
        pendingVec = task;
        ReleaseSRWLockExclusive(&lock);
        WakeConditionVariable(&cv);
    }

    void SubmitPrefetch(PrefetchTaskArgs *task) {
        AcquireSRWLockExclusive(&lock);
        if (!hThread) hThread = CreateThread(nullptr, 0, ThreadProc, this, 0, nullptr);
        delete pendingPrefetch;
        pendingPrefetch = task;
        ReleaseSRWLockExclusive(&lock);
        WakeConditionVariable(&cv);
    }
};

static PersistentAuxWorker g_auxWorker;

// 4-Thread Parallel Folder Grid Pool
struct FolderThumbPool {
    HWND targetWnd = nullptr;
    volatile LONG *pLiveGen = nullptr;
    LONG generation = 0;
    volatile LONG nextIdx = 0;
    volatile LONG refCount = 0;
    std::vector<std::pair<std::wstring, bool>> items;
};

static HBITMAP TryShellCacheThumbFast(const std::wstring &path, int sz) {
    IShellItemImageFactory *pFactory = nullptr;
    if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&pFactory))) || !pFactory) return nullptr;
    HBITMAP hb = nullptr;
    SIZE s = {sz, sz};
    HRESULT hr = pFactory->GetImage(s, SIIGBF_THUMBNAILONLY | SIIGBF_INCACHEONLY, &hb);
    pFactory->Release();
    return (SUCCEEDED(hr) && hb) ? hb : nullptr;
}

static DWORD WINAPI FolderThumbWorkerProc(LPVOID param) {
    auto *pool = static_cast<FolderThumbPool *>(param);
    if (!pool) return 0;

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool dllOk = EnsureRenderDllLoaded();
    const LONG total = static_cast<LONG>(pool->items.size());

    for (;;) {
        if (!pool->targetWnd || !IsWindow(pool->targetWnd)) break;
        if (pool->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(pool->pLiveGen), 0, 0) != pool->generation) break;

        LONG idx = InterlockedIncrement(&pool->nextIdx) - 1;
        if (idx >= total) break;

        const std::wstring &p = pool->items[static_cast<size_t>(idx)].first;
        bool isDir = pool->items[static_cast<size_t>(idx)].second;

        auto *upd = new FolderTileUpdate();
        upd->generation = pool->generation;
        upd->index = static_cast<int>(idx);

        if (!isDir) {
            std::wstring ext = LowerExt(p);
            if (IsVisualPreviewExt(ext)) {
                HBITMAP hb = TryShellCacheThumbFast(p, 220);
                BOOL hasAlpha = FALSE;
                if (!hb && dllOk && g_pfnRenderFolderThumb) g_pfnRenderFolderThumb(p.c_str(), 220, &hb, &hasAlpha);
                if (hb) {
                    BITMAP bm = {};
                    if (GetObjectW(hb, sizeof(bm), &bm) > 0) {
                        upd->hThumb = hb;
                        upd->thumbW = bm.bmWidth;
                        upd->thumbH = (bm.bmHeight < 0) ? -bm.bmHeight : bm.bmHeight;
                        upd->hasAlpha = hasAlpha;
                    } else {
                        DeleteObject(hb);
                    }
                }
            }
        }

        if (!upd->hThumb) {
            SHFILEINFOW sfi = {};
            if (SHGetFileInfoW(p.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON)) {
                upd->hIcon = sfi.hIcon;
            }
        }

        if (!PostMessageW(pool->targetWnd, WM_APP_FOLDER_TILE_DONE, 0, reinterpret_cast<LPARAM>(upd))) {
            if (upd->hThumb) DeleteObject(upd->hThumb);
            if (upd->hIcon) DestroyIcon(upd->hIcon);
            delete upd;
            break;
        }
    }

    CoUninitialize();
    if (InterlockedDecrement(&pool->refCount) == 0) delete pool;
    return 0;
}

// 4-Thread Parallel PDF Page Thumbnail Pool (supports single & multi-PDF merged decks!)
struct PdfOrgThumbTask {
    int cardUid = 0;
    std::wstring pdfPath;
    int origPageIdx = 0;
};

struct PdfOrgThumbPool {
    HWND targetWnd = nullptr;
    volatile LONG *pLiveGen = nullptr;
    LONG generation = 0;
    int maxSide = 340;
    std::vector<PdfOrgThumbTask> tasks;
    volatile LONG nextTask = 0;
    volatile LONG refCount = 0;
};

static DWORD WINAPI PdfOrgWorkerProc(LPVOID param) {
    auto *pool = static_cast<PdfOrgThumbPool *>(param);
    if (!pool) return 0;

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool dllOk = EnsureRenderDllLoaded();
    const LONG totalTasks = static_cast<LONG>(pool->tasks.size());
    const int renderSide = (pool->maxSide >= 128) ? pool->maxSide : 340;

    for (;;) {
        if (!pool->targetWnd || !IsWindow(pool->targetWnd)) break;
        if (pool->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(pool->pLiveGen), 0, 0) != pool->generation) break;

        LONG ti = InterlockedIncrement(&pool->nextTask) - 1;
        if (ti >= totalTasks) break;
        const auto &task = pool->tasks[static_cast<size_t>(ti)];

        if (dllOk && g_pfnRenderPreview) {
            FlyPreviewResult r = {};
            if (SUCCEEDED(g_pfnRenderPreview(task.pdfPath.c_str(), renderSide, task.origPageIdx, &r)) && r.hBitmap) {
                auto *upd = new PdfPageTileUpdate();
                upd->generation = pool->generation;
                upd->cardUid = task.cardUid;
                upd->sourcePdfPath = task.pdfPath;
                upd->origPageIdx = task.origPageIdx;
                upd->hThumb = r.hBitmap;
                upd->thumbW = r.renderedWidth;
                upd->thumbH = r.renderedHeight;
                upd->hasAlpha = r.hasTransparency;
                if (!PostMessageW(pool->targetWnd, WM_APP_PDF_PAGE_TILE, 0, reinterpret_cast<LPARAM>(upd))) {
                    DeleteObject(upd->hThumb);
                    delete upd;
                    break;
                }
            }
        }
    }

    CoUninitialize();
    if (InterlockedDecrement(&pool->refCount) == 0) delete pool;
    return 0;
}

// ============================================================================
// GPU-Accelerated Direct2D Viewer, Lossless Vector Stage & PDF Page Organizer
// ============================================================================

struct NavHistoryEntry {
    ExplorerContext ctx;
    std::wstring folderPath;
};

struct ViewerState {
    HWND hwnd = nullptr;
    UINT dpi = 96;
    bool standaloneMode = false;
    bool fullPrecisionMode = false;
    int themeMode = FlyTheme::THEME_ATELIER;
    FlyTheme::Palette pal = FlyTheme::GetPalette(FlyTheme::THEME_ATELIER);

    // Direct2D / DirectWrite GPU Resources
    ID2D1Factory *d2dFac = nullptr;
    IDWriteFactory *dwFac = nullptr;
    ID2D1HwndRenderTarget *rt = nullptr;
    ID2D1SolidColorBrush *br = nullptr;
    IDWriteTextFormat *tfBold = nullptr;
    IDWriteTextFormat *tfBody = nullptr;
    IDWriteTextFormat *tfSmall = nullptr;
    IDWriteTextFormat *tfMono = nullptr;
    IDWriteTextFormat *tfLarge = nullptr;
    IDWriteTextFormat *tfChevron = nullptr;

    ExplorerContext ctx;
    std::vector<NavHistoryEntry> backStack;

    volatile LONG generation = 0;
    int currentPage = 0;
    RenderWorkerResult *current = nullptr;
    bool upgradingToHd = false;
    bool requestedFull1to1 = false;
    int shimmerPhase = 0;
    bool folderDirty = false;

    // Lossless Vector Zoom Viewport Tile Cache (for .ai / .pdf / .svg / .dxf!)
    ID2D1Bitmap *vectorTileBmp = nullptr;
    float vtNormX = 0.0f, vtNormY = 0.0f, vtNormW = 0.0f, vtNormH = 0.0f;
    int vtPageIndex = -1;
    bool vectorRefining = false;

    // Folder Grid state
    std::wstring folderPath;
    std::vector<FolderTileItem> folderItems;
    float folderScrollY = 0.0f;
    float folderMaxScrollY = 0.0f;
    int hoverTileIdx = -1;

    // Unified Multi-Page Deck (drives BOTH Acrobat-style Right Sidebar AND All-Pages Overview + Multi-PDF Merge!)
    volatile LONG pageDeckGen = 0;
    int nextCardUid = 1;
    std::wstring pdfOrgPath;
    int pdfOrgOrigCount = 0;
    bool pdfCardsEditable = false; // true for .pdf (merge / drag reorder / rotate / delete / lossless save)
    std::vector<PdfPageCard> pdfCards;
    std::vector<std::vector<PdfUndoItem>> pdfUndoStack;
    std::vector<std::vector<PdfUndoItem>> pdfRedoStack;
    std::unordered_set<int> pdfSelectedUids;
    int pdfLastSelectAnchor = -1;
    bool pdfDirty = false;
    int pdfSelectedCard = 0;       // Active selected card index in pdfCards (keyboard + mouse synced!)
    int pdfOrgCols = 4;            // Last painted overview grid column count (for Up/Down arrow navigation!)
    float pdfOrgCardH = 210.0f;    // Last painted overview card height (for auto-scrolling selected card!)
    float pdfScrollY = 0.0f;
    float pdfMaxScrollY = 0.0f;
    int pdfHoverCard = -1;
    int pdfHoverAction = 0; // 0=none, 1=rotCW, 2=rotCCW, 3=delete
    int pdfDragIdx = -1;
    int pdfDropInsertIdx = -1;
    float pdfDragCurX = 0.0f, pdfDragCurY = 0.0f;
    float pdfDragStartX = 0.0f, pdfDragStartY = 0.0f;
    bool pdfDraggingActive = false;
    bool pdfDragInSidebar = false;
    // PDF Overview marquee box-selection (non-conflicting with drag-reorder & blank click)
    bool pdfMarqueePending = false;
    bool pdfMarqueeActive = false;
    bool pdfMarqueeAdditive = false;
    float pdfMarqueeStartX = 0.0f, pdfMarqueeStartY = 0.0f;
    float pdfMarqueeStartScrollY = 0.0f;
    float pdfMarqueeCurX = 0.0f, pdfMarqueeCurY = 0.0f;
    std::unordered_set<int> pdfMarqueeBaseUids;

    // Collapsible Right Page Sidebar (Acrobat-style: thumbnail size slider, hover rotate/delete, drag reorder)
    bool sidebarOpen = false;
    bool sidebarUserClosed = false;
    float sidebarThumbScale = 0.42f; // 0.0 (compact) .. 1.0 (large)
    float sidebarScrollY = 0.0f;
    float sidebarMaxScrollY = 0.0f;
    bool sidebarPendingScrollToSel = false;
    bool sidebarSliderDragging = false;
    D2D1_RECT_F rcSidebar = {};
    D2D1_RECT_F rcSbSliderTrack = {};
    D2D1_RECT_F rcSbSave = {};
    D2D1_RECT_F rcSbSaveAs = {};
    D2D1_RECT_F rcSbUndo = {};
    D2D1_RECT_F rcSbRedo = {};

    // Multi-Artboard Auto-Overview & Live Image Rotate/Flip (0 ms GPU transform!)
    std::wstring aiAutoOverviewDonePath;
    int aiKnownPageCount = 1;
    int viewRotateDeg = 0; // 0, 90, 180, 270
    bool viewFlipH = false;
    bool viewFlipV = false;
    bool windowSizedOnce = false; // Prevents jarring window resize jumps when switching pages / toggling sidebar!

    // Auto-hiding Prev/Next edge chevrons
    float mouseDipX = -1.0f;
    float mouseDipY = -1.0f;
    bool mouseInsideWnd = false;
    bool chevLeftVis = false;
    bool chevRightVis = false;

    // Viewer Toast feedback
    std::wstring viewerToast;
    ULONGLONG viewerToastUntil = 0;

    // Zoom & Pan (in DIPs)
    bool fitMode = true;
    double zoom = 1.0;
    double panX = 0.0;
    double panY = 0.0;
    bool isPanning = false;
    bool clickedBlankStage = false;
    D2D1_RECT_F lastArtRectDip = {};
    POINT panStartPt = {};
    double panStartX = 0.0;
    double panStartY = 0.0;

    float textScrollY = 0.0f;

    // Interactive button hit rects (DIPs)
    D2D1_RECT_F rcBtnBack = {};
    D2D1_RECT_F rcBtnFit = {};
    D2D1_RECT_F rcBtnViewAll = {};       // "总览" / "单页"
    D2D1_RECT_F rcBtnSidebarToggle = {};     // Right-edge "‹ 页面" pill or sidebar header "✕"
    D2D1_RECT_F rcBtnSidebarEdgeToggle = {}; // Left-edge collapse handle "›" on open sidebar
    D2D1_RECT_F rcBtnPdfOrg = {};        // "覆盖保存"
    D2D1_RECT_F rcBtnPdfSaveAs = {};     // "另存为"
    D2D1_RECT_F rcBtnPdfUndo = {};       // "撤销"
    D2D1_RECT_F rcBtnPdfRedo = {};       // "重做"
    D2D1_RECT_F rcBtnPdfSelectAll = {};  // "全选"
    D2D1_RECT_F rcBtnPdfBatchRot = {};   // "批量旋转"
    D2D1_RECT_F rcBtnPdfBatchDel = {};   // "删(N)"
    D2D1_RECT_F rcBtnPdfMerge = {};      // "+ 合并PDF" in Overview top bar
    D2D1_RECT_F rcBtnAiToPdf = {};       // "转 PDF" in AI top bar (single-page & overview)
    D2D1_RECT_F rcBtnExportImg = {};     // "导出" in top bar for all visual & overview files
    D2D1_RECT_F rcBtnCropExport = {};    // "框选" crop-export toggle in top bar
    D2D1_RECT_F rcBtnLayers = {};        // "图层" CAD layer panel toggle (.dwg/.dxf)
    D2D1_RECT_F rcBtnMeasure = {};       // "测量" CAD distance measure toggle (.dwg/.dxf)
    bool cropSelectMode = false;
    bool cropDragging = false;
    float cropStartX = 0.0f, cropStartY = 0.0f;
    float cropCurX = 0.0f, cropCurY = 0.0f;
    bool measureMode = false;
    bool measureHasA = false;
    bool measureHasB = false;
    double measureAxNorm = 0.0, measureAyNorm = 0.0;
    double measureBxNorm = 0.0, measureByNorm = 0.0;
    bool dxfInfoValid = false;
    int dxfInsUnits = 0;
    double dxfWorldL = 0.0, dxfWorldB = 0.0, dxfWorldR = 0.0, dxfWorldT = 0.0;
    std::wstring dxfCachedPath;
    std::wstring dxfInfoForFile;
    double lastArtL = 0.0, lastArtT = 0.0, lastArtR = 0.0, lastArtB = 0.0;
    D2D1_RECT_F rcBtnOpen = {};          // Context-smart: "编辑" / "定位" / "打开目录"
    D2D1_RECT_F rcBtnSettings = {};      // Direct "设置" button!
    D2D1_RECT_F rcBtnMin = {};
    D2D1_RECT_F rcBtnMax = {};
    D2D1_RECT_F rcBtnClose = {};
    D2D1_RECT_F rcBtnPrevPage = {};
    D2D1_RECT_F rcBtnNextPage = {};
    D2D1_RECT_F rcBtnPrevFile = {};
    D2D1_RECT_F rcBtnNextFile = {};
    D2D1_RECT_F rcBtnRotL = {};          // Bottom HUD: Rotate Left 90°
    D2D1_RECT_F rcBtnRotR = {};          // Bottom HUD: Rotate Right 90°
    D2D1_RECT_F rcBtnFlipH = {};         // Bottom HUD: Flip Horizontal
    D2D1_RECT_F rcBtnFlipV = {};         // Bottom HUD: Flip Vertical
    D2D1_RECT_F rcHudUnit = {};          // Bottom-left: click to cycle mm / cm / m
    D2D1_RECT_F rcHudDpi = {};           // Bottom-left: click to cycle 72 / 150 / 300 DPI
    D2D1_RECT_F rcBtnBgMode = {};        // Bottom-right: cycle checkerboard / white / black
    D2D1_RECT_F rcBtnSpreadMode = {};    // Bottom-right: cycle single / double / multi-page spread
    int unitMode = -1;                   // -1=auto (mm for docs, px for images), 0=mm, 1=cm, 2=m, 3=px
    int printDpiTarget = 300;            // 72 / 150 / 300 DPI reference
    int canvasBgMode = 0;                // 0=default(auto), 1=checkerboard, 2=white, 3=black
    int spreadMode = 1;                  // 1=single, 2=double paired, 3=multi continuous viewport-fit
    struct SpreadHitItem { int pageIdx = -1; D2D1_RECT_F rcHit = {}; };
    std::vector<SpreadHitItem> spreadHits;
    bool spreadFocusVisible = false;     // Hidden until user clicks a page; cleared by clicking blank stage
    float spreadScrollY = 0.0f;
    float spreadMaxScrollY = 0.0f;
    int spreadFirstVisible = 0;
    int spreadLastVisible = 0;
    bool spreadPendingScrollToSel = false;
    int spreadClickedPage = -1;
    int hoverBtn = 0;

    // 3-Slot Bounded Sliding Preview Cache (Prev / Next / Recent) for < 1 ms flipping!
    // Cleared immediately on CloseViewer / WM_DESTROY -> zero idle memory footprint.
    struct CachedPreviewSlot {
        std::wstring filePath;
        int pageIndex = 0;
        int maxEdgePx = 0;
        uint64_t fileSize = 0;
        uint64_t lastWriteTime = 0;
        uint64_t lastUsedTick = 0;
        RenderWorkerResult *res = nullptr;
    };
    static constexpr int kPreviewCacheSlots = 3;
    CachedPreviewSlot previewCache[kPreviewCacheSlots];
    std::wstring lastPrefetchPath;
    int lastPrefetchPage = -1;

    int Px(float dip) const { return MulDiv(static_cast<int>(dip), static_cast<int>(dpi), 96); }
    float Dip(int px) const { return static_cast<float>(px) * 96.0f / static_cast<float>(dpi); }
};

// Single-process multi-window viewer state binding (eliminates CreateProcessW cold starts for 2nd+ windows!)
static ViewerState g_fallbackViewer;
static ViewerState *g_curV = &g_fallbackViewer;
static std::vector<ViewerState *> g_allViewers;
#define g_v (*g_curV)

struct ScopedViewerBind {
    ViewerState *prev = nullptr;
    explicit ScopedViewerBind(ViewerState *st) : prev(g_curV) {
        if (st) g_curV = st;
    }
    ~ScopedViewerBind() { g_curV = prev ? prev : &g_fallbackViewer; }
};

static ViewerState *GetViewerState(HWND hwnd) {
    if (!hwnd) return nullptr;
    return reinterpret_cast<ViewerState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

static void ForceFocusViewerWindow(HWND hwnd);

// Atomic visibility state read by zero-UI Keyboard Hook micro-thread
static volatile LONG g_hookViewerVisible = 0;
static HWND          g_hookViewerHwnd    = nullptr;
static volatile LONG g_trayPausedAtomic  = 0;

static void ClearVectorTile() {
    SafeRel(g_v.vectorTileBmp);
    g_v.vtNormW = g_v.vtNormH = 0.0f;
    g_v.vtPageIndex = -1;
    g_v.vectorRefining = false;
}

static void FreeRenderResult(RenderWorkerResult *&r) {
    if (!r) return;
    SafeRel(r->d2dBmp);
    SafeRel(r->d2dIcon);
    if (r->visual.hBitmap) DeleteObject(r->visual.hBitmap);
    if (r->hShellIcon) DestroyIcon(r->hShellIcon);
    delete r;
    r = nullptr;
}

static bool QueryFileStampFast(const std::wstring &path, uint64_t &outSize, uint64_t &outWriteTime) {
    outSize = outWriteTime = 0;
    if (path.empty()) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return false;
    ULARGE_INTEGER uSz = {}; uSz.LowPart = fad.nFileSizeLow; uSz.HighPart = fad.nFileSizeHigh;
    ULARGE_INTEGER uWt = {}; uWt.LowPart = fad.ftLastWriteTime.dwLowDateTime; uWt.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    outSize = uSz.QuadPart;
    outWriteTime = uWt.QuadPart;
    return true;
}

static void ClearPreviewCache() {
    for (int i = 0; i < ViewerState::kPreviewCacheSlots; ++i) {
        FreeRenderResult(g_v.previewCache[i].res);
        g_v.previewCache[i].filePath.clear();
        g_v.previewCache[i].pageIndex = 0;
        g_v.previewCache[i].maxEdgePx = 0;
        g_v.previewCache[i].fileSize = 0;
        g_v.previewCache[i].lastWriteTime = 0;
        g_v.previewCache[i].lastUsedTick = 0;
    }
    g_v.lastPrefetchPath.clear();
    g_v.lastPrefetchPage = -1;
}

static void StoreInPreviewCache(RenderWorkerResult *&res, int pageIndex, int maxEdgePx,
                                uint64_t fsz = 0, uint64_t fwt = 0) {
    if (!res) return;
    if (res->kind != PreviewContentKind::Visual || res->isStage1Fast || res->isFullNative1to1 || res->filePath.empty()) {
        FreeRenderResult(res);
        return;
    }
    if (fsz == 0 && fwt == 0) {
        if (!QueryFileStampFast(res->filePath, fsz, fwt)) {
            FreeRenderResult(res);
            return;
        }
    }
    int slotIdx = -1;
    uint64_t oldest = UINT64_MAX;
    for (int i = 0; i < ViewerState::kPreviewCacheSlots; ++i) {
        auto &s = g_v.previewCache[i];
        if (s.res && s.pageIndex == pageIndex && s.maxEdgePx == maxEdgePx &&
            _wcsicmp(s.filePath.c_str(), res->filePath.c_str()) == 0) {
            slotIdx = i;
            break;
        }
        if (!s.res && slotIdx < 0) slotIdx = i;
        else if (s.res && s.lastUsedTick < oldest && slotIdx < 0) {
            oldest = s.lastUsedTick;
        }
    }
    if (slotIdx < 0) {
        oldest = UINT64_MAX;
        slotIdx = 0;
        for (int i = 0; i < ViewerState::kPreviewCacheSlots; ++i) {
            if (g_v.previewCache[i].lastUsedTick < oldest) {
                oldest = g_v.previewCache[i].lastUsedTick;
                slotIdx = i;
            }
        }
    }
    auto &dst = g_v.previewCache[slotIdx];
    FreeRenderResult(dst.res);
    dst.filePath = res->filePath;
    dst.pageIndex = pageIndex;
    dst.maxEdgePx = maxEdgePx;
    dst.fileSize = fsz;
    dst.lastWriteTime = fwt;
    dst.lastUsedTick = GetTickCount64();
    dst.res = res;
    res = nullptr;
}

static bool HasInPreviewCache(const std::wstring &path, int pageIndex, int maxEdgePx, uint64_t fsz, uint64_t fwt) {
    for (int i = 0; i < ViewerState::kPreviewCacheSlots; ++i) {
        const auto &s = g_v.previewCache[i];
        if (s.res && s.pageIndex == pageIndex && s.maxEdgePx == maxEdgePx &&
            s.fileSize == fsz && s.lastWriteTime == fwt &&
            _wcsicmp(s.filePath.c_str(), path.c_str()) == 0) {
            return true;
        }
    }
    return false;
}

static RenderWorkerResult *TakeFromPreviewCache(const std::wstring &path, int pageIndex, int maxEdgePx) {
    uint64_t fsz = 0, fwt = 0;
    if (!QueryFileStampFast(path, fsz, fwt)) return nullptr;
    for (int i = 0; i < ViewerState::kPreviewCacheSlots; ++i) {
        auto &s = g_v.previewCache[i];
        if (s.res && s.pageIndex == pageIndex && s.maxEdgePx == maxEdgePx &&
            _wcsicmp(s.filePath.c_str(), path.c_str()) == 0) {
            if (s.fileSize == fsz && s.lastWriteTime == fwt) {
                RenderWorkerResult *hit = s.res;
                s.res = nullptr;
                s.filePath.clear();
                return hit;
            }
            // Stale file modified externally -> evict
            FreeRenderResult(s.res);
            s.filePath.clear();
        }
    }
    return nullptr;
}

static void SchedulePrefetchNext(HWND hwnd) {
    if (!hwnd || !IsWindowVisible(hwnd) || !g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    int targetMaxEdge = g_v.fullPrecisionMode ? 2560 : 2200;
    std::wstring nextPath;
    int nextPage = 0;

    if (!g_v.pdfCards.empty() && g_v.pdfSelectedCard >= 0 &&
        g_v.pdfSelectedCard + 1 < static_cast<int>(g_v.pdfCards.size())) {
        const auto &nc = g_v.pdfCards[static_cast<size_t>(g_v.pdfSelectedCard + 1)];
        nextPath = nc.sourcePdfPath.empty() ? g_v.pdfOrgPath : nc.sourcePdfPath;
        nextPage = nc.origPageIdx;
    } else if (g_v.current->visual.pageCount > 1 && g_v.currentPage + 1 < g_v.current->visual.pageCount) {
        nextPath = g_v.current->filePath;
        nextPage = g_v.currentPage + 1;
    } else if (g_v.ctx.siblings.size() > 1 && g_v.ctx.selectedIndex >= 0) {
        int n = static_cast<int>(g_v.ctx.siblings.size());
        int ni = (g_v.ctx.selectedIndex + 1) % n;
        const std::wstring &cand = g_v.ctx.siblings[static_cast<size_t>(ni)];
        if (IsVisualPreviewExt(LowerExt(cand)) && _wcsicmp(cand.c_str(), g_v.current->filePath.c_str()) != 0) {
            nextPath = cand;
            nextPage = 0;
        }
    }
    if (nextPath.empty()) return;
    uint64_t fsz = 0, fwt = 0;
    if (!QueryFileStampFast(nextPath, fsz, fwt)) return;
    if (HasInPreviewCache(nextPath, nextPage, targetMaxEdge, fsz, fwt)) return;
    if (g_v.lastPrefetchPage == nextPage && _wcsicmp(g_v.lastPrefetchPath.c_str(), nextPath.c_str()) == 0) return;

    g_v.lastPrefetchPath = nextPath;
    g_v.lastPrefetchPage = nextPage;
    auto *pf = new PrefetchTaskArgs();
    pf->targetWnd = hwnd;
    pf->filePath = nextPath;
    pf->pageIndex = nextPage;
    pf->maxEdgePx = targetMaxEdge;
    pf->fileSize = fsz;
    pf->lastWriteTime = fwt;
    g_auxWorker.SubmitPrefetch(pf);
}

static void FreeFolderItems() {
    for (auto &it : g_v.folderItems) {
        SafeRel(it.d2dBmp);
        if (it.hThumb) DeleteObject(it.hThumb);
        if (it.hIcon) DestroyIcon(it.hIcon);
    }
    g_v.folderItems.clear();
    g_v.folderScrollY = 0.0f;
    g_v.folderMaxScrollY = 0.0f;
    g_v.hoverTileIdx = -1;
    g_v.folderDirty = false;
}

static void FreePdfOrganizer() {
    InterlockedIncrement(&g_v.pageDeckGen);
    for (auto &c : g_v.pdfCards) {
        SafeRel(c.d2dBmp);
        if (c.hThumb) DeleteObject(c.hThumb);
    }
    g_v.pdfCards.clear();
    g_v.pdfUndoStack.clear();
    g_v.pdfRedoStack.clear();
    g_v.pdfSelectedUids.clear();
    g_v.pdfLastSelectAnchor = -1;
    g_v.pdfOrgPath.clear();
    g_v.pdfOrgOrigCount = 0;
    g_v.pdfCardsEditable = false;
    g_v.pdfDirty = false;
    g_v.pdfSelectedCard = 0;
    g_v.pdfScrollY = g_v.pdfMaxScrollY = 0.0f;
    g_v.sidebarScrollY = g_v.sidebarMaxScrollY = 0.0f;
    g_v.sidebarOpen = false;
    g_v.sidebarUserClosed = false;
    g_v.sidebarSliderDragging = false;
    g_v.pdfHoverCard = -1;
    g_v.pdfHoverAction = 0;
    g_v.pdfDragIdx = g_v.pdfDropInsertIdx = -1;
    g_v.pdfDraggingActive = false;
    g_v.pdfDragInSidebar = false;
    g_v.pdfMarqueePending = false;
    g_v.pdfMarqueeActive = false;
    g_v.pdfMarqueeAdditive = false;
    g_v.pdfMarqueeBaseUids.clear();
    g_v.spreadHits.clear();
    g_v.spreadFocusVisible = false;
    g_v.spreadScrollY = g_v.spreadMaxScrollY = 0.0f;
    g_v.spreadFirstVisible = g_v.spreadLastVisible = 0;
    g_v.spreadPendingScrollToSel = false;
    g_v.spreadClickedPage = -1;
}

static void DiscardViewerGpuResources() {
    ClearVectorTile();
    ClearPreviewCache();
    if (g_v.current) {
        SafeRel(g_v.current->d2dBmp);
        SafeRel(g_v.current->d2dIcon);
    }
    for (auto &it : g_v.folderItems) SafeRel(it.d2dBmp);
    for (auto &c : g_v.pdfCards) SafeRel(c.d2dBmp);
    SafeRel(g_v.br);
    SafeRel(g_v.rt);
}

static void ShowViewerToast(HWND hwnd, const wchar_t *msg) {
    g_v.viewerToast = msg;
    g_v.viewerToastUntil = GetTickCount64() + 3600;
    SetTimer(hwnd, kTimerViewerToastId, 3700, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void EnsureViewerFactories() {
    if (!g_v.d2dFac) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_v.d2dFac);
    if (!g_v.dwFac) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(&g_v.dwFac));
    if (g_v.dwFac && !g_v.tfBold) {
        auto mk = [&](float sz, DWRITE_FONT_WEIGHT w, const wchar_t *face, IDWriteTextFormat **out) {
            g_v.dwFac->CreateTextFormat(face, nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                        DWRITE_FONT_STRETCH_NORMAL, sz, L"zh-CN", out);
            if (*out) {
                (*out)->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                DWRITE_TRIMMING tr = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
                IDWriteInlineObject *ell = nullptr;
                g_v.dwFac->CreateEllipsisTrimmingSign(*out, &ell);
                (*out)->SetTrimming(&tr, ell);
                SafeRel(ell);
            }
        };
        mk(13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Microsoft YaHei UI", &g_v.tfBold);
        mk(12.5f, DWRITE_FONT_WEIGHT_NORMAL,    L"Microsoft YaHei UI", &g_v.tfBody);
        mk(11.0f, DWRITE_FONT_WEIGHT_NORMAL,    L"Microsoft YaHei UI", &g_v.tfSmall);
        mk(16.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Microsoft YaHei UI", &g_v.tfLarge);
        mk(26.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI",           &g_v.tfChevron);
        g_v.dwFac->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                    DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-US", &g_v.tfMono);
        if (g_v.tfMono) {
            g_v.tfMono->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
            g_v.tfMono->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        }
    }
}

static bool EnsureViewerRenderTarget(HWND hwnd) {
    EnsureViewerFactories();
    if (!g_v.d2dFac) return false;
    if (g_v.rt) return true;

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    UINT w = static_cast<UINT>(std::max<LONG>(1, rc.right - rc.left));
    UINT h = static_cast<UINT>(std::max<LONG>(1, rc.bottom - rc.top));

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
        hwnd, D2D1::SizeU(w, h), D2D1_PRESENT_OPTIONS_NONE);

    if (FAILED(g_v.d2dFac->CreateHwndRenderTarget(rtProps, hwndProps, &g_v.rt)) || !g_v.rt) return false;
    g_v.rt->SetDpi(static_cast<float>(g_v.dpi), static_cast<float>(g_v.dpi));
    g_v.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    g_v.rt->CreateSolidColorBrush(g_v.pal.viewerText, &g_v.br);
    return g_v.br != nullptr;
}

static void SyncViewerTheme(HWND hwnd) {
    g_v.themeMode = FlyTheme::LoadSavedThemeMode();
    g_v.pal = FlyTheme::GetPalette(g_v.themeMode);
    if (hwnd) {
        BOOL dark = (g_v.pal.viewerChrome.r < 0.5f) ? TRUE : FALSE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
    }
}

static bool HasMultiPageSidebar() {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return false;
    if (!g_v.sidebarOpen || g_v.pdfCards.empty()) return false;
    return (g_v.pdfCards.size() > 1 || g_v.pdfDirty);
}

static float GetSidebarWidthDip() {
    if (!HasMultiPageSidebar()) return 0.0f;
    return 192.0f + std::max(0.0f, std::min(1.0f, g_v.sidebarThumbScale)) * 84.0f;
}

static int GetEffectiveViewRotateDeg() {
    int r = g_v.viewRotateDeg;
    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual &&
        !g_v.pdfCards.empty() && g_v.pdfSelectedCard >= 0 &&
        g_v.pdfSelectedCard < static_cast<int>(g_v.pdfCards.size())) {
        const auto &c = g_v.pdfCards[static_cast<size_t>(g_v.pdfSelectedCard)];
        if (_wcsicmp(c.sourcePdfPath.c_str(), g_v.current->filePath.c_str()) == 0 && c.origPageIdx == g_v.currentPage) {
            r += c.rotateDeg;
        }
    }
    return ((r % 360) + 360) % 360;
}

static D2D1_RECT_F GetCanvasRectDip(HWND hwnd) {
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    float W = g_v.Dip(rc.right);
    float H = g_v.Dip(rc.bottom);
    float sbW = GetSidebarWidthDip();
    float rightEdge = std::max(120.0f, W - sbW);
    return D2D1::RectF(0.0f, 44.0f, rightEdge, std::max(44.0f, H - 36.0f));
}

static double ComputeFitZoom(HWND hwnd) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual ||
        g_v.current->visual.renderedWidth <= 0 || g_v.current->visual.renderedHeight <= 0) {
        return 1.0;
    }
    D2D1_RECT_F rc = GetCanvasRectDip(hwnd);
    double aw = std::max(64.0, static_cast<double>(rc.right - rc.left) - 48.0);
    double ah = std::max(64.0, static_cast<double>(rc.bottom - rc.top) - 48.0);
    int rot = GetEffectiveViewRotateDeg();
    double effW = (rot == 90 || rot == 270) ? g_v.current->visual.renderedHeight : g_v.current->visual.renderedWidth;
    double effH = (rot == 90 || rot == 270) ? g_v.current->visual.renderedWidth  : g_v.current->visual.renderedHeight;
    double sx = aw / effW;
    double sy = ah / effH;
    if (g_v.current->isStage1Fast) return std::min(sx, sy);
    return std::min(1.0, std::min(sx, sy));
}

static void ClampPanToStage(HWND hwnd) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
    double z = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
    int rot = GetEffectiveViewRotateDeg();
    double effW = (rot == 90 || rot == 270) ? g_v.current->visual.renderedHeight : g_v.current->visual.renderedWidth;
    double effH = (rot == 90 || rot == 270) ? g_v.current->visual.renderedWidth  : g_v.current->visual.renderedHeight;
    double drawW = effW * z;
    double drawH = effH * z;
    double stW = st.right - st.left;
    double stH = st.bottom - st.top;
    // Keep at least 60 DIPs of artwork visible so user can never pan into empty black void
    double maxPanX = std::max(0.0, (drawW + stW) * 0.5 - 60.0);
    double maxPanY = std::max(0.0, (drawH + stH) * 0.5 - 60.0);
    g_v.panX = std::max(-maxPanX, std::min(maxPanX, g_v.panX));
    g_v.panY = std::max(-maxPanY, std::min(maxPanY, g_v.panY));
}

static void ScheduleVectorRefineIfNeeded(HWND hwnd) {
    KillTimer(hwnd, kTimerVectorRefineId);
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual || g_v.current->isStage1Fast) return;
    if (GetEffectiveViewRotateDeg() != 0 || g_v.viewFlipH || g_v.viewFlipV) { ClearVectorTile(); return; }
    if (!IsLosslessVectorExt(LowerExt(g_v.current->filePath))) return;
    double z = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
    // Trigger lossless vector re-render whenever displayed magnification exceeds base bitmap pixel density!
    if (z > 1.08) {
        SetTimer(hwnd, kTimerVectorRefineId, 130, nullptr);
    } else {
        ClearVectorTile();
    }
}

static void TriggerVectorRegionRender(HWND hwnd) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual || g_v.current->isStage1Fast) return;
    if (GetEffectiveViewRotateDeg() != 0 || g_v.viewFlipH || g_v.viewFlipV) return;
    if (!IsLosslessVectorExt(LowerExt(g_v.current->filePath))) return;
    int bw = g_v.current->visual.renderedWidth;
    int bh = g_v.current->visual.renderedHeight;
    if (bw <= 0 || bh <= 0) return;

    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
    double z = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
    if (z <= 1.08) { ClearVectorTile(); return; }

    double drawW = bw * z;
    double drawH = bh * z;
    double cx = (st.left + st.right) * 0.5 + g_v.panX;
    double cy = (st.top + st.bottom) * 0.5 + g_v.panY;
    double artL = cx - drawW * 0.5;
    double artT = cy - drawH * 0.5;
    double artR = artL + drawW;
    double artB = artT + drawH;

    double visL = std::max<double>(artL, st.left);
    double visT = std::max<double>(artT, st.top);
    double visR = std::min<double>(artR, st.right);
    double visB = std::min<double>(artB, st.bottom);
    if (visR - visL < 8.0 || visB - visT < 8.0) return;

    float nx = static_cast<float>((visL - artL) / drawW);
    float ny = static_cast<float>((visT - artT) / drawH);
    float nw = static_cast<float>((visR - visL) / drawW);
    float nh = static_cast<float>((visB - visT) / drawH);

    // Request exact physical pixel density (DPI-scaled!) for razor-sharp HiDPI vector edges
    double dpiScale = static_cast<double>(g_v.dpi) / 96.0;
    int outPxW = std::max(32, std::min(3200, static_cast<int>(round((visR - visL) * dpiScale))));
    int outPxH = std::max(32, std::min(3200, static_cast<int>(round((visB - visT) * dpiScale))));

    g_v.vectorRefining = true;
    auto *args = new VectorRegionTaskArgs();
    args->targetWnd = hwnd;
    args->pLiveGen = &g_v.generation;
    args->generation = g_v.generation;
    args->filePath = g_v.current->filePath;
    args->pageIndex = g_v.currentPage;
    args->normX = nx; args->normY = ny; args->normW = nw; args->normH = nh;
    args->outPxW = outPxW; args->outPxH = outPxH;

    g_auxWorker.SubmitVector(args);
}

static int CountOtherOpenViewerWindows(HWND selfHwnd) {
    struct Ctx { HWND self; int count; } ctx{selfHwnd, 0};
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        auto *c = reinterpret_cast<Ctx *>(lp);
        if (h == c->self || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
        wchar_t cls[64] = {};
        if (GetClassNameW(h, cls, ARRAYSIZE(cls)) > 0 && _wcsicmp(cls, kViewerWndClass) == 0) {
            c->count++;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.count;
}

static void PositionWindowSmart(HWND hwnd, HWND refHwnd, int artW = 0, int artH = 0, bool isGrid = false) {
    HMONITOR hMon = MonitorFromWindow(refHwnd ? refHwnd : hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(hMon, &mi);
    int monW = mi.rcWork.right - mi.rcWork.left;
    int monH = mi.rcWork.bottom - mi.rcWork.top;

    double fracW = g_v.fullPrecisionMode ? 0.84 : 0.78;
    double fracH = g_v.fullPrecisionMode ? 0.86 : 0.82;
    int maxW = static_cast<int>(monW * fracW);
    int maxH = static_cast<int>(monH * fracH);
    int minW = std::min(maxW, g_v.Px(780));
    int minH = std::min(maxH, g_v.Px(540));

    int w = std::min(maxW, std::max(minW, static_cast<int>(monW * (isGrid ? 0.70 : 0.64))));
    int h = std::min(maxH, std::max(minH, static_cast<int>(monH * (isGrid ? 0.76 : 0.74))));

    if (!isGrid && artW > 0 && artH > 0) {
        int sbExtra = g_v.Px(GetSidebarWidthDip());
        int chromeW = g_v.Px(48) + sbExtra;
        int chromeH = g_v.Px(44 + 36 + 48);
        double scale = std::min(1.0, std::min(static_cast<double>(maxW - chromeW) / artW,
                                              static_cast<double>(maxH - chromeH) / artH));
        w = std::max(minW, std::min(maxW, static_cast<int>(artW * scale) + chromeW));
        h = std::max(minH, std::min(maxH, static_cast<int>(artH * scale) + chromeH));
    }

    int cascade = g_v.standaloneMode ? (CountOtherOpenViewerWindows(hwnd) % 6) : 0;
    int x = mi.rcWork.left + (monW - w) / 2 + g_v.Px(static_cast<float>(cascade * 32));
    int y = mi.rcWork.top  + (monH - h) / 2 + g_v.Px(static_cast<float>(cascade * 26));
    if (x + w > mi.rcWork.right - 12)  x = std::max<int>(mi.rcWork.left + 12, mi.rcWork.right - w - 12);
    if (y + h > mi.rcWork.bottom - 12) y = std::max<int>(mi.rcWork.top + 12,  mi.rcWork.bottom - h - 12);

    SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void StartAsyncSiblingScan(const std::wstring &selectedPath, LONG gen) {
    auto *args = new SiblingScanArgs();
    args->targetWnd = g_v.hwnd;
    args->generation = gen;
    args->selectedPath = selectedPath;
    HANDLE ht = CreateThread(nullptr, 0, SiblingScanThreadProc, args, 0, nullptr);
    if (ht) CloseHandle(ht);
    else delete args;
}

static void StartLoadFolderGrid(const std::wstring &dirPath) {
    LONG gen = InterlockedIncrement(&g_v.generation);
    KillTimer(g_v.hwnd, kTimerShimmerId);
    KillTimer(g_v.hwnd, kTimerFolderFlushId);
    KillTimer(g_v.hwnd, kTimerVectorRefineId);
    ClearVectorTile();
    g_v.upgradingToHd = false;
    g_v.requestedFull1to1 = false;
    FreeRenderResult(g_v.current);
    FreeFolderItems();
    FreePdfOrganizer();

    g_v.folderPath = dirPath;
    g_v.current = new RenderWorkerResult();
    g_v.current->generation = gen;
    g_v.current->filePath = dirPath;
    g_v.current->isDirectory = true;
    g_v.current->kind = PreviewContentKind::FolderGrid;
    wcscpy(g_v.current->visual.formatLabel, L"FOLDER");
    FillCommonFileMeta(dirPath, *g_v.current);

    WIN32_FIND_DATAW fd = {};
    HANDLE hf = FindFirstFileExW((dirPath + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) continue;
            FolderTileItem item;
            item.name = fd.cFileName;
            item.path = dirPath + L"\\" + fd.cFileName;
            item.isDirectory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            ULARGE_INTEGER sz = {}; sz.LowPart = fd.nFileSizeLow; sz.HighPart = fd.nFileSizeHigh;
            item.sizeBytes = sz.QuadPart;
            if (item.isDirectory) {
                item.extLabel = L"FOLDER";
            } else {
                std::wstring ext = LowerExt(item.name);
                if (ext.size() > 1) {
                    item.extLabel = ext.substr(1);
                    for (auto &c : item.extLabel) c = static_cast<wchar_t>(towupper(c));
                }
            }
            g_v.folderItems.push_back(std::move(item));
            if (g_v.folderItems.size() >= 360) break;
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    std::sort(g_v.folderItems.begin(), g_v.folderItems.end(), [](const FolderTileItem &a, const FolderTileItem &b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory > b.isDirectory;
        return StrCmpLogicalW(a.name.c_str(), b.name.c_str()) < 0;
    });

    if (!IsZoomed(g_v.hwnd)) {
        HMONITOR hMon = MonitorFromWindow(g_v.ctx.sourceHwnd ? g_v.ctx.sourceHwnd : g_v.hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(hMon, &mi);
        int monW = mi.rcWork.right - mi.rcWork.left;
        int monH = mi.rcWork.bottom - mi.rcWork.top;
        int maxW = static_cast<int>(monW * 0.72);
        int maxH = static_cast<int>(monH * 0.78);
        int n = static_cast<int>(g_v.folderItems.size());
        int cols = std::max(3, std::min(5, n));
        int w = std::min(maxW, std::max(g_v.Px(740), g_v.Px(static_cast<float>(32 + cols * 164 + (cols - 1) * 12))));
        int actualCols = std::max(2, (w - g_v.Px(32) + g_v.Px(12)) / g_v.Px(154));
        int rows = std::max(1, (n + actualCols - 1) / actualCols);
        int idealH = g_v.Px(44 + 36 + 32) + rows * g_v.Px(162) + std::max(0, rows - 1) * g_v.Px(12);
        int h = std::min(maxH, std::max(g_v.Px(340), idealH));
        int x = mi.rcWork.left + (monW - w) / 2;
        int y = mi.rcWork.top + (monH - h) / 2;
        SetWindowPos(g_v.hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
        SetWindowPos(g_v.hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    if (!g_v.folderItems.empty()) {
        int workers = std::max(1, std::min(4, static_cast<int>(g_v.folderItems.size())));
        auto *pool = new FolderThumbPool();
        pool->targetWnd = g_v.hwnd;
        pool->pLiveGen = &g_v.generation;
        pool->generation = gen;
        pool->nextIdx = 0;
        pool->refCount = workers;
        pool->items.reserve(g_v.folderItems.size());
        for (const auto &it : g_v.folderItems) pool->items.emplace_back(it.path, it.isDirectory);
        for (int w = 0; w < workers; ++w) {
            HANDLE ht = CreateThread(nullptr, 0, FolderThumbWorkerProc, pool, 0, nullptr);
            if (ht) CloseHandle(ht);
            else if (InterlockedDecrement(&pool->refCount) == 0) { delete pool; break; }
        }
    }
    if (g_v.standaloneMode && g_v.hwnd) {
        ForceFocusViewerWindow(g_v.hwnd);
    }
    InvalidateRect(g_v.hwnd, nullptr, FALSE);
}

static bool IsPdfiumInstalled();

static void LaunchThumbPoolForTasks(HWND hwnd, LONG deckGen, const std::vector<PdfOrgThumbTask> &tasks, int maxSide = 340) {
    if (tasks.empty()) return;
    int workers = std::max(1, std::min(4, static_cast<int>(tasks.size())));
    auto *pool = new PdfOrgThumbPool();
    pool->targetWnd = hwnd;
    pool->pLiveGen = &g_v.pageDeckGen;
    pool->generation = deckGen;
    pool->maxSide = maxSide;
    pool->tasks = tasks;
    pool->nextTask = 0;
    pool->refCount = workers;
    for (int w = 0; w < workers; ++w) {
        HANDLE ht = CreateThread(nullptr, 0, PdfOrgWorkerProc, pool, 0, nullptr);
        if (ht) CloseHandle(ht);
        else if (InterlockedDecrement(&pool->refCount) == 0) { delete pool; break; }
    }
}

static void EnsureSpreadPagesHighRes(HWND hwnd) {
    if (!hwnd || g_v.spreadMode <= 1 || g_v.pdfCards.size() <= 1) return;
    static LONG s_lastDeckGen = -1;
    static std::unordered_set<int> s_reqUids;
    if (s_lastDeckGen != g_v.pageDeckGen) {
        s_lastDeckGen = g_v.pageDeckGen;
        s_reqUids.clear();
    }
    int total = static_cast<int>(g_v.pdfCards.size());
    int activeIdx = std::max(0, std::min(total - 1, g_v.pdfSelectedCard));
    int startIdx = 0, endIdx = total - 1;
    if (g_v.spreadMode == 2) {
        startIdx = (activeIdx / 2) * 2;
        endIdx = std::min(total - 1, startIdx + 1);
    } else {
        startIdx = std::max(0, g_v.spreadFirstVisible);
        endIdx = std::min(total - 1, std::max(g_v.spreadLastVisible + 2, startIdx + 5));
    }
    std::vector<PdfOrgThumbTask> hdTasks;
    for (int pi = startIdx; pi <= endIdx; ++pi) {
        if (pi == activeIdx && g_v.current && g_v.current->d2dBmp) continue; // active page already has HD bitmap
        const auto &c = g_v.pdfCards[static_cast<size_t>(pi)];
        if (c.thumbW >= 1100 || c.thumbH >= 1100) continue; // already crisp HD
        if (s_reqUids.count(c.cardUid) > 0) continue;
        s_reqUids.insert(c.cardUid);
        PdfOrgThumbTask t = {};
        t.cardUid = c.cardUid;
        t.pdfPath = c.sourcePdfPath;
        t.origPageIdx = c.origPageIdx;
        hdTasks.push_back(std::move(t));
    }
    if (!hdTasks.empty()) {
        LaunchThumbPoolForTasks(hwnd, g_v.pageDeckGen, hdTasks, 1800);
    }
}

static void EnsurePageDeckLoaded(const std::wstring &filePath, int pageCount);

static void StartLoadFile(const std::wstring &path, int pageIndex, bool forceTrue1to1 = false, bool keepPdfDeck = false) {
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        StartLoadFolderGrid(path);
        return;
    }

    bool sameFile = keepPdfDeck || (!g_v.pdfOrgPath.empty() && _wcsicmp(g_v.pdfOrgPath.c_str(), path.c_str()) == 0);
    bool sameCurrent = (g_v.current && _wcsicmp(g_v.current->filePath.c_str(), path.c_str()) == 0);

    LONG gen = InterlockedIncrement(&g_v.generation);
    KillTimer(g_v.hwnd, kTimerVectorRefineId);
    ClearVectorTile();
    FreeFolderItems();
    if (!sameFile) {
        FreePdfOrganizer();
    }
    if (!sameCurrent && !sameFile) {
        g_v.viewRotateDeg = 0;
        g_v.viewFlipH = false;
        g_v.viewFlipV = false;
        g_v.unitMode = -1;
        g_v.aiKnownPageCount = 1;
        g_v.aiAutoOverviewDonePath.clear();
    }
    g_v.folderPath.clear();
    if (pageIndex >= 0) g_v.currentPage = pageIndex;

    int targetMaxEdge = forceTrue1to1 ? 0 : (g_v.fullPrecisionMode ? 2560 : 2200);

    if (!forceTrue1to1) {
        g_v.fitMode = true;
        g_v.panX = 0.0;
        g_v.panY = 0.0;
        g_v.textScrollY = 0.0f;
        g_v.requestedFull1to1 = false;

        // Preserve current finished visual frame in 3-slot sliding cache for instant (<1ms) back-navigation!
        if (g_v.current && g_v.current->kind == PreviewContentKind::Visual && !g_v.current->isStage1Fast) {
            int prevEdge = g_v.fullPrecisionMode ? 2560 : 2200;
            StoreInPreviewCache(g_v.current, g_v.current->visual.currentPage, prevEdge);
        } else {
            FreeRenderResult(g_v.current);
        }

        // Instant <1ms cache hit path (Prefetched Next or Cached Prev)!
        if (RenderWorkerResult *hit = TakeFromPreviewCache(path, std::max(0, pageIndex), targetMaxEdge)) {
            hit->generation = gen;
            g_v.current = hit;
            g_v.upgradingToHd = false;
            KillTimer(g_v.hwnd, kTimerShimmerId);
            if (hit->visual.pageCount > 1 && g_v.pdfCards.empty()) {
                EnsurePageDeckLoaded(hit->filePath, hit->visual.pageCount);
            }
            if (g_v.standaloneMode && g_v.hwnd) {
                ForceFocusViewerWindow(g_v.hwnd);
            }
            InvalidateRect(g_v.hwnd, nullptr, FALSE);
            SchedulePrefetchNext(g_v.hwnd);
            return;
        }

        g_v.current = new RenderWorkerResult();
        g_v.current->generation = gen;
        g_v.current->filePath = path;
        g_v.current->kind = PreviewContentKind::Loading;

        std::wstring ext = LowerExt(path);
        if (ext.size() > 1) {
            std::wstring lbl = ext.substr(1);
            for (auto &c : lbl) c = static_cast<wchar_t>(towupper(c));
            wcsncpy(g_v.current->visual.formatLabel, lbl.c_str(), 31);
        }
    } else {
        g_v.requestedFull1to1 = true;
    }

    g_v.upgradingToHd = true;
    g_v.shimmerPhase = 0;
    SetTimer(g_v.hwnd, kTimerShimmerId, 32, nullptr);

    auto *args = new RenderTaskArgs();
    args->targetWnd = g_v.hwnd;
    args->pLiveGen = &g_v.generation;
    args->generation = gen;
    args->filePath = path;
    args->maxEdgePx = targetMaxEdge;
    args->pageIndex = pageIndex;
    args->skipStage1 = forceTrue1to1;

    g_renderWorker.Submit(args);

    if (g_v.standaloneMode && g_v.hwnd) {
        ForceFocusViewerWindow(g_v.hwnd);
    }
    InvalidateRect(g_v.hwnd, nullptr, FALSE);
}

static void EnsurePageDeckLoaded(const std::wstring &filePath, int pageCount) {
    if (pageCount < 1 || filePath.empty()) return;
    if (_wcsicmp(g_v.pdfOrgPath.c_str(), filePath.c_str()) == 0 && !g_v.pdfCards.empty()) {
        return; // Already loaded & cached in VRAM!
    }
    FreePdfOrganizer();
    LONG deckGen = InterlockedIncrement(&g_v.pageDeckGen);
    g_v.pdfOrgPath = filePath;
    g_v.pdfOrgOrigCount = pageCount;
    g_v.pdfCardsEditable = (LowerExt(filePath) == L".pdf");
    g_v.pdfSelectedCard = std::max(0, std::min(pageCount - 1, g_v.currentPage));
    g_v.sidebarPendingScrollToSel = true;
    g_v.pdfCards.resize(static_cast<size_t>(pageCount));
    std::vector<PdfOrgThumbTask> tasks;
    tasks.reserve(static_cast<size_t>(pageCount));
    for (int i = 0; i < pageCount; ++i) {
        auto &c = g_v.pdfCards[static_cast<size_t>(i)];
        c.cardUid = g_v.nextCardUid++;
        c.sourcePdfPath = filePath;
        c.origPageIdx = i;
        c.rotateDeg = 0;
        tasks.push_back({c.cardUid, filePath, i});
    }
    LaunchThumbPoolForTasks(g_v.hwnd, deckGen, tasks);
}

static void SelectDeckCardAndLoad(int cardIdx) {
    if (cardIdx < 0 || cardIdx >= static_cast<int>(g_v.pdfCards.size())) return;
    g_v.pdfSelectedCard = cardIdx;
    g_v.sidebarPendingScrollToSel = true;
    if (g_v.spreadMode > 1) {
        g_v.spreadFocusVisible = true;
        g_v.spreadPendingScrollToSel = true;
    }
    if (g_v.pdfCards.size() > 1 && !g_v.sidebarUserClosed && g_v.hwnd) {
        RECT rcW = {}; GetClientRect(g_v.hwnd, &rcW);
        if (g_v.Dip(rcW.right) >= 720.0f) g_v.sidebarOpen = true;
    }
    const auto &c = g_v.pdfCards[static_cast<size_t>(cardIdx)];
    std::wstring src = c.sourcePdfPath.empty() ? g_v.pdfOrgPath : c.sourcePdfPath;
    StartLoadFile(src, c.origPageIdx, false, true);
}

static void EnterPdfOrganizer(const std::wstring &filePath, int pageCount) {
    if (pageCount < 1) return;
    LONG gen = InterlockedIncrement(&g_v.generation);
    KillTimer(g_v.hwnd, kTimerShimmerId);
    KillTimer(g_v.hwnd, kTimerVectorRefineId);
    ClearVectorTile();
    g_v.upgradingToHd = false;
    FreeRenderResult(g_v.current);
    FreeFolderItems();

    std::wstring orgPath = !g_v.pdfOrgPath.empty() ? g_v.pdfOrgPath : filePath;
    EnsurePageDeckLoaded(orgPath, pageCount);
    if (!g_v.pdfCards.empty()) {
        g_v.pdfSelectedCard = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
    }

    std::wstring ext = LowerExt(orgPath);
    g_v.current = new RenderWorkerResult();
    g_v.current->generation = gen;
    g_v.current->filePath = orgPath;
    g_v.current->kind = PreviewContentKind::PdfOrganizer;
    g_v.current->visual.pageCount = static_cast<int>(g_v.pdfCards.size());
    if (ext == L".pdf") wcscpy(g_v.current->visual.formatLabel, L"PDF 全览");
    else if (ext == L".ai") wcscpy(g_v.current->visual.formatLabel, L"AI 画板");
    else wcscpy(g_v.current->visual.formatLabel, L"全部页面");
    FillCommonFileMeta(orgPath, *g_v.current);
    if (g_v.standaloneMode && g_v.hwnd) {
        ForceFocusViewerWindow(g_v.hwnd);
    }
    InvalidateRect(g_v.hwnd, nullptr, FALSE);
}

static void PushPdfUndoSnapshot() {
    std::vector<PdfUndoItem> snap;
    snap.reserve(g_v.pdfCards.size());
    for (const auto &c : g_v.pdfCards) {
        snap.push_back({c.cardUid, c.sourcePdfPath, c.origPageIdx, c.rotateDeg});
    }
    g_v.pdfUndoStack.push_back(std::move(snap));
    if (g_v.pdfUndoStack.size() > 32) g_v.pdfUndoStack.erase(g_v.pdfUndoStack.begin());
    g_v.pdfRedoStack.clear();
}

static void AppendPdfsToCurrentDeck(HWND hwnd, const std::vector<std::wstring> &pdfPaths) {
    if (pdfPaths.empty() || !g_v.current) return;
    std::wstring basePath = !g_v.pdfOrgPath.empty() ? g_v.pdfOrgPath : g_v.current->filePath;
    if (LowerExt(basePath) != L".pdf") {
        ShowViewerToast(hwnd, L"请先打开一个 PDF 文件再执行合并");
        return;
    }
    if (!EnsureRenderDllLoaded() || !g_pfnRenderPreview) return;

    // Ensure current PDF (even a 1-page PDF!) has its page deck initialized first
    if (g_v.pdfCards.empty()) {
        int basePages = std::max(1, g_v.current->visual.pageCount);
        EnsurePageDeckLoaded(basePath, basePages);
    }

    // Ensure PDFium is ready in background if missing (needed for multi-PDF lossless merge!)
    if (!IsPdfiumInstalled()) {
        FlyUpdater::StartDownloadPdfiumAsync(hwnd, WM_APP_PDFIUM_READY, GetInstallDir(), GetExeDir());
    }

    PushPdfUndoSnapshot();
    std::vector<PdfOrgThumbTask> newTasks;
    int addedFiles = 0;
    int addedPages = 0;

    for (const auto &p : pdfPaths) {
        if (LowerExt(p) != L".pdf" || !FileExists(p)) continue;
        FlyPreviewResult probe = {};
        if (FAILED(g_pfnRenderPreview(p.c_str(), 64, 0, &probe))) continue;
        if (probe.hBitmap) DeleteObject(probe.hBitmap);
        int pc = std::max(1, probe.pageCount);
        ++addedFiles;
        addedPages += pc;
        for (int i = 0; i < pc; ++i) {
            PdfPageCard nc;
            nc.cardUid = g_v.nextCardUid++;
            nc.sourcePdfPath = p;
            nc.origPageIdx = i;
            nc.rotateDeg = 0;
            newTasks.push_back({nc.cardUid, p, i});
            g_v.pdfCards.push_back(std::move(nc));
        }
    }

    if (addedPages <= 0) {
        if (!g_v.pdfUndoStack.empty()) g_v.pdfUndoStack.pop_back();
        ShowViewerToast(hwnd, L"未能读取要合并的 PDF 文件（请检查文件是否损坏）");
        return;
    }

    g_v.pdfDirty = true;
    g_v.pdfCardsEditable = true;
    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
        g_v.sidebarOpen = true;
        g_v.sidebarUserClosed = false;
    } else if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer) {
        g_v.current->visual.pageCount = static_cast<int>(g_v.pdfCards.size());
    }

    LaunchThumbPoolForTasks(hwnd, g_v.pageDeckGen, newTasks);

    wchar_t msg[160] = {};
    _snwprintf(msg, 159, L"已合并 %d 个 PDF（新增 %d 页，共 %zu 页）· 拖拽可调换顺序，按 Ctrl+Z 可撤销",
               addedFiles, addedPages, g_v.pdfCards.size());
    ShowViewerToast(hwnd, msg);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void PickAndMergePdfsDialog(HWND hwnd) {
    std::vector<wchar_t> buf(32768, L'\0');
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"PDF 文档 (*.pdf)\0*.pdf\0\0";
    ofn.lpstrTitle = L"选择要合并进来的 PDF 文件（可多选）";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = static_cast<DWORD>(buf.size());
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    std::vector<std::wstring> picked;
    const wchar_t *p = buf.data();
    std::wstring first(p);
    p += first.size() + 1;
    if (*p == L'\0') {
        picked.push_back(first);
    } else {
        while (*p != L'\0') {
            std::wstring name(p);
            picked.push_back(first + L"\\" + name);
            p += name.size() + 1;
        }
        std::sort(picked.begin(), picked.end(), [](const std::wstring &a, const std::wstring &b) {
            return StrCmpLogicalW(a.c_str(), b.c_str()) < 0;
        });
    }
    AppendPdfsToCurrentDeck(hwnd, picked);
}

static void RotatePdfCardAt(HWND hwnd, int cardIdx, int deltaDeg) {
    if (!g_v.pdfCardsEditable || cardIdx < 0 || cardIdx >= static_cast<int>(g_v.pdfCards.size())) return;
    PushPdfUndoSnapshot();
    auto &c = g_v.pdfCards[static_cast<size_t>(cardIdx)];
    c.rotateDeg = ((c.rotateDeg + deltaDeg) % 360 + 360) % 360;
    g_v.pdfDirty = true;
    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual && cardIdx == g_v.pdfSelectedCard) {
        g_v.fitMode = true;
        g_v.panX = g_v.panY = 0.0;
        ClearVectorTile();
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void DeletePdfCardAt(HWND hwnd, int cardIdx) {
    if (!g_v.pdfCardsEditable || g_v.pdfCards.size() <= 1 || cardIdx < 0 || cardIdx >= static_cast<int>(g_v.pdfCards.size())) return;
    PushPdfUndoSnapshot();
    auto &c = g_v.pdfCards[static_cast<size_t>(cardIdx)];
    SafeRel(c.d2dBmp);
    if (c.hThumb) DeleteObject(c.hThumb);
    g_v.pdfCards.erase(g_v.pdfCards.begin() + cardIdx);
    g_v.pdfDirty = true;
    g_v.pdfHoverCard = -1;
    g_v.pdfHoverAction = 0;

    bool wasCur = (cardIdx == g_v.pdfSelectedCard);
    if (cardIdx < g_v.pdfSelectedCard) {
        g_v.pdfSelectedCard--;
    } else if (g_v.pdfSelectedCard >= static_cast<int>(g_v.pdfCards.size())) {
        g_v.pdfSelectedCard = static_cast<int>(g_v.pdfCards.size()) - 1;
    }

    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual && wasCur && !g_v.pdfCards.empty()) {
        SelectDeckCardAndLoad(g_v.pdfSelectedCard);
    }
    ShowViewerToast(hwnd, L"已移除该页（按 Ctrl+Z 可撤销，点击保存生效）");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void PrunePdfSelectedUids() {
    if (g_v.pdfSelectedUids.empty()) return;
    std::unordered_set<int> alive;
    alive.reserve(g_v.pdfCards.size());
    for (const auto &c : g_v.pdfCards) alive.insert(c.cardUid);
    for (auto it = g_v.pdfSelectedUids.begin(); it != g_v.pdfSelectedUids.end(); ) {
        if (alive.find(*it) == alive.end()) it = g_v.pdfSelectedUids.erase(it);
        else ++it;
    }
}

static void ToggleSelectAllPdfCards(HWND hwnd) {
    if (!g_v.pdfCardsEditable || g_v.pdfCards.empty()) return;
    PrunePdfSelectedUids();
    if (g_v.pdfSelectedUids.size() >= g_v.pdfCards.size()) {
        g_v.pdfSelectedUids.clear();
    } else {
        g_v.pdfSelectedUids.clear();
        for (const auto &c : g_v.pdfCards) g_v.pdfSelectedUids.insert(c.cardUid);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void BatchRotateSelectedPdfCards(HWND hwnd, int deltaDeg) {
    if (!g_v.pdfCardsEditable || g_v.pdfSelectedUids.empty()) return;
    PrunePdfSelectedUids();
    if (g_v.pdfSelectedUids.empty()) return;
    PushPdfUndoSnapshot();
    int cnt = 0;
    for (auto &c : g_v.pdfCards) {
        if (g_v.pdfSelectedUids.count(c.cardUid)) {
            c.rotateDeg = (c.rotateDeg + deltaDeg + 360) % 360;
            ++cnt;
        }
    }
    if (cnt > 0) {
        g_v.pdfDirty = true;
        wchar_t msg[96] = {};
        _snwprintf(msg, 95, L"已批量旋转 %d 页", cnt);
        ShowViewerToast(hwnd, msg);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void BatchDeleteSelectedPdfCards(HWND hwnd) {
    if (!g_v.pdfCardsEditable || g_v.pdfSelectedUids.empty()) return;
    PrunePdfSelectedUids();
    if (g_v.pdfSelectedUids.empty()) return;
    if (g_v.pdfSelectedUids.size() >= g_v.pdfCards.size()) {
        ShowViewerToast(hwnd, L"至少需要保留 1 个页面");
        return;
    }
    PushPdfUndoSnapshot();
    int removed = 0;
    std::vector<PdfPageCard> kept;
    kept.reserve(g_v.pdfCards.size());
    for (auto &c : g_v.pdfCards) {
        if (g_v.pdfSelectedUids.count(c.cardUid)) {
            SafeRel(c.d2dBmp);
            if (c.hThumb) DeleteObject(c.hThumb);
            ++removed;
        } else {
            kept.push_back(c);
        }
    }
    g_v.pdfCards = std::move(kept);
    g_v.pdfSelectedUids.clear();
    g_v.pdfLastSelectAnchor = -1;
    g_v.pdfDirty = true;
    if (!g_v.pdfCards.empty()) {
        g_v.pdfSelectedCard = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
    }
    wchar_t msg[96] = {};
    _snwprintf(msg, 95, L"已删除 %d 页（Ctrl+Z 可撤销）", removed);
    ShowViewerToast(hwnd, msg);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void ApplyPdfSnapshot(HWND hwnd, const std::vector<PdfUndoItem> &targetSnap) {
    // Reuse already-rendered bitmaps by cardUid!
    std::unordered_map<int, PdfPageCard> existing;
    for (auto &c : g_v.pdfCards) existing[c.cardUid] = c;

    std::vector<PdfPageCard> restored;
    restored.reserve(targetSnap.size());
    std::vector<PdfOrgThumbTask> missingTasks;
    for (const auto &itSnap : targetSnap) {
        auto it = existing.find(itSnap.cardUid);
        if (it != existing.end()) {
            it->second.rotateDeg = itSnap.rotateDeg;
            restored.push_back(it->second);
            existing.erase(it);
        } else {
            PdfPageCard nc;
            nc.cardUid = itSnap.cardUid;
            nc.sourcePdfPath = itSnap.sourcePdfPath;
            nc.origPageIdx = itSnap.origPageIdx;
            nc.rotateDeg = itSnap.rotateDeg;
            restored.push_back(nc);
            missingTasks.push_back({nc.cardUid, nc.sourcePdfPath, nc.origPageIdx});
        }
    }
    for (auto &kv : existing) {
        SafeRel(kv.second.d2dBmp);
        if (kv.second.hThumb) DeleteObject(kv.second.hThumb);
    }
    g_v.pdfCards = std::move(restored);
    g_v.pdfDirty = !g_v.pdfUndoStack.empty();
    if (!g_v.pdfCards.empty()) {
        g_v.pdfSelectedCard = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
    }
    PrunePdfSelectedUids();
    if (!missingTasks.empty()) {
        LaunchThumbPoolForTasks(hwnd, g_v.pageDeckGen, missingTasks);
    }
}

static void RedoPdfOrgAction(HWND hwnd) {
    if (g_v.pdfRedoStack.empty() || g_v.pdfOrgPath.empty()) return;
    std::vector<PdfUndoItem> curSnap;
    curSnap.reserve(g_v.pdfCards.size());
    for (const auto &c : g_v.pdfCards) {
        curSnap.push_back({c.cardUid, c.sourcePdfPath, c.origPageIdx, c.rotateDeg});
    }
    g_v.pdfUndoStack.push_back(std::move(curSnap));
    if (g_v.pdfUndoStack.size() > 32) g_v.pdfUndoStack.erase(g_v.pdfUndoStack.begin());
    auto nextSnap = std::move(g_v.pdfRedoStack.back());
    g_v.pdfRedoStack.pop_back();
    ApplyPdfSnapshot(hwnd, nextSnap);
    ShowViewerToast(hwnd, L"已重做上一步页面操作");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void UndoPdfOrgAction(HWND hwnd) {
    if (g_v.pdfUndoStack.empty() || g_v.pdfOrgPath.empty()) return;
    std::vector<PdfUndoItem> curSnap;
    curSnap.reserve(g_v.pdfCards.size());
    for (const auto &c : g_v.pdfCards) {
        curSnap.push_back({c.cardUid, c.sourcePdfPath, c.origPageIdx, c.rotateDeg});
    }
    g_v.pdfRedoStack.push_back(std::move(curSnap));
    if (g_v.pdfRedoStack.size() > 32) g_v.pdfRedoStack.erase(g_v.pdfRedoStack.begin());
    auto prevSnap = std::move(g_v.pdfUndoStack.back());
    g_v.pdfUndoStack.pop_back();

    // Reuse already-rendered bitmaps by cardUid!
    std::unordered_map<int, PdfPageCard> existing;
    for (auto &c : g_v.pdfCards) existing[c.cardUid] = c;

    std::vector<PdfPageCard> restored;
    restored.reserve(prevSnap.size());
    std::vector<PdfOrgThumbTask> missingTasks;
    for (const auto &itSnap : prevSnap) {
        auto it = existing.find(itSnap.cardUid);
        if (it != existing.end()) {
            it->second.rotateDeg = itSnap.rotateDeg;
            restored.push_back(it->second);
            existing.erase(it);
        } else {
            PdfPageCard nc;
            nc.cardUid = itSnap.cardUid;
            nc.sourcePdfPath = itSnap.sourcePdfPath;
            nc.origPageIdx = itSnap.origPageIdx;
            nc.rotateDeg = itSnap.rotateDeg;
            restored.push_back(nc);
            missingTasks.push_back({nc.cardUid, nc.sourcePdfPath, nc.origPageIdx});
        }
    }
    for (auto &kv : existing) {
        SafeRel(kv.second.d2dBmp);
        if (kv.second.hThumb) DeleteObject(kv.second.hThumb);
    }
    g_v.pdfCards = std::move(restored);
    g_v.pdfDirty = !g_v.pdfUndoStack.empty();
    PrunePdfSelectedUids();
    if (!g_v.pdfCards.empty()) {
        g_v.pdfSelectedCard = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
    }
    if (!missingTasks.empty()) {
        LaunchThumbPoolForTasks(hwnd, g_v.pageDeckGen, missingTasks);
    }
    ShowViewerToast(hwnd, L"已撤销上一步页面操作");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static bool SavePdfOrganizer(HWND hwnd, bool saveAs, bool skipConfirm = false) {
    if (!g_v.pdfCardsEditable || g_v.pdfOrgPath.empty() || g_v.pdfCards.empty()) return false;
    std::vector<FlyPdfEditor::PdfMergePageSpec> specs;
    specs.reserve(g_v.pdfCards.size());
    bool isMultiSource = false;
    for (const auto &c : g_v.pdfCards) {
        std::wstring sp = c.sourcePdfPath.empty() ? g_v.pdfOrgPath : c.sourcePdfPath;
        if (_wcsicmp(sp.c_str(), g_v.pdfOrgPath.c_str()) != 0) isMultiSource = true;
        specs.push_back({sp, c.origPageIdx, c.rotateDeg});
    }

    std::wstring dstPath = g_v.pdfOrgPath;
    if (saveAs) {
        wchar_t fileBuf[MAX_PATH * 2] = {};
        std::wstring base = g_v.pdfOrgPath;
        size_t dot = base.find_last_of(L'.');
        std::wstring suffix = isMultiSource ? L"_合并.pdf" : L"_已整理.pdf";
        std::wstring defName = (dot != std::wstring::npos) ? (base.substr(0, dot) + suffix) : (base + suffix);
        wcsncpy(fileBuf, defName.c_str(), ARRAYSIZE(fileBuf) - 1);

        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = L"PDF 文档 (*.pdf)\0*.pdf\0\0";
        ofn.lpstrFile = fileBuf;
        ofn.nMaxFile = ARRAYSIZE(fileBuf);
        ofn.lpstrDefExt = L"pdf";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&ofn)) return false;
        dstPath = fileBuf;
    } else if (!skipConfirm) {
        int ans = MessageBoxW(hwnd,
            isMultiSource
                ? L"确定将合并后的全部页面覆盖保存到当前原 PDF 吗？\n\n采用无损矢量导出，保留全部字体与精度（如需保留原稿，请点「另存为」）。"
                : L"确定覆盖保存当前 PDF 吗？\n\n采用无损更新保存，保留全部矢量精度、旋转角度与字体（如需保留原稿，请点「另存为」）。",
            L"FlyLook PDF 合并与页面整理", MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2);
        if (ans != IDYES) return false;
    }

    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::wstring err;
    bool ok = FlyPdfEditor::SaveMergedPdfLossless(specs, dstPath, GetInstallDir(), GetExeDir(), err);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));

    if (!ok) {
        MessageBoxW(hwnd, err.c_str(), L"FlyLook PDF 保存失败", MB_ICONERROR);
        return false;
    }

    bool wasInOverview = (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer);
    g_v.pdfDirty = false;
    g_v.pdfUndoStack.clear();
    g_v.pdfRedoStack.clear();
    if (_wcsicmp(dstPath.c_str(), g_v.pdfOrgPath.c_str()) == 0) {
        int newCnt = static_cast<int>(specs.size());
        bool keepSidebar = g_v.sidebarOpen;
        FreePdfOrganizer();
        if (wasInOverview) {
            EnterPdfOrganizer(dstPath, newCnt);
        } else {
            g_v.sidebarOpen = keepSidebar;
            StartLoadFile(dstPath, 0);
        }
        ShowViewerToast(hwnd, L"已无损覆盖保存当前 PDF！");
    } else {
        ShowViewerToast(hwnd, (L"已无损另存为：" + FileNameOf(dstPath)).c_str());
    }
    return true;
}

// Lossless .ai -> .pdf conversion (preserves Illustrator PDF-compatible vector streams & artboards, strips private AI bloat)
static bool ExportAiToPdfLossless(HWND hwnd, const std::wstring &aiPath) {
    if (aiPath.empty()) return false;
    // Quick header check: verify the .ai contains an Illustrator PDF-compatible stream (%PDF-)
    {
        HANDLE hf = CreateFileW(aiPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf == INVALID_HANDLE_VALUE) {
            MessageBoxW(hwnd, L"无法读取源 .ai 文件（文件不存在或被独占锁定）。", L"FlyLook .ai 转 PDF 失败", MB_ICONERROR);
            return false;
        }
        char hdr[16] = {};
        DWORD got = 0;
        ReadFile(hf, hdr, sizeof(hdr), &got, nullptr);
        CloseHandle(hf);
        if (got < 5 || memcmp(hdr, "%PDF-", 5) != 0) {
            MessageBoxW(hwnd, L"该 .ai 文件保存时未勾选「创建 PDF 兼容文件」，不包含 PDF 矢量流，无法无损转换。",
                        L"FlyLook .ai 转 PDF", MB_ICONINFORMATION);
            return false;
        }
    }
    std::vector<FlyPdfEditor::PdfMergePageSpec> specs;
    if (!g_v.pdfCards.empty() && _wcsicmp(g_v.pdfOrgPath.c_str(), aiPath.c_str()) == 0) {
        specs.reserve(g_v.pdfCards.size());
        for (const auto &c : g_v.pdfCards) {
            FlyPdfEditor::PdfMergePageSpec s;
            s.srcPath = c.sourcePdfPath.empty() ? aiPath : c.sourcePdfPath;
            s.pageIndex = c.origPageIdx;
            s.rotateDelta = c.rotateDeg;
            specs.push_back(s);
        }
    } else {
        int cnt = std::max(1, g_v.current ? std::max(g_v.current->visual.pageCount, g_v.aiKnownPageCount) : 1);
        for (int p = 0; p < cnt; ++p) {
            FlyPdfEditor::PdfMergePageSpec s;
            s.srcPath = aiPath;
            s.pageIndex = p;
            s.rotateDelta = 0;
            specs.push_back(s);
        }
    }
    wchar_t fileBuf[MAX_PATH * 2] = {};
    size_t dot = aiPath.find_last_of(L'.');
    std::wstring defName = (dot != std::wstring::npos) ? (aiPath.substr(0, dot) + L".pdf") : (aiPath + L".pdf");
    wcsncpy(fileBuf, defName.c_str(), ARRAYSIZE(fileBuf) - 1);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"PDF 文档 (*.pdf)\0*.pdf\0\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = ARRAYSIZE(fileBuf);
    ofn.lpstrDefExt = L"pdf";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return false;
    std::wstring dstPath = fileBuf;
    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::wstring err;
    bool ok = FlyPdfEditor::SaveMergedPdfLossless(specs, dstPath, GetInstallDir(), GetExeDir(), err, true);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    if (!ok) {
        MessageBoxW(hwnd, err.c_str(), L"FlyLook .ai 转 PDF 失败", MB_ICONERROR);
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    std::wstring szText;
    if (GetFileAttributesExW(dstPath.c_str(), GetFileExInfoStandard, &fad)) {
        ULARGE_INTEGER u = {}; u.LowPart = fad.nFileSizeLow; u.HighPart = fad.nFileSizeHigh;
        szText = FormatFileSizeW(u.QuadPart);
    }
    wchar_t toast[256] = {};
    if (!szText.empty()) {
        _snwprintf(toast, 255, L"已无损转为 PDF：%ls（%zu 页 · %ls）", FileNameOf(dstPath).c_str(), specs.size(), szText.c_str());
    } else {
        _snwprintf(toast, 255, L"已无损转为 PDF：%ls（%zu 页）", FileNameOf(dstPath).c_str(), specs.size());
    }
    ShowViewerToast(hwnd, toast);
    return true;
}

// Unsaved PDF changes guard (triggered before closing window OR switching to another file!)
// Returns true if safe to proceed (saved or explicitly discarded), false if user cancelled!
static bool ConfirmSaveDirtyPdfBeforeLeave(HWND hwnd) {
    if (!g_v.pdfCardsEditable || !g_v.pdfDirty || g_v.pdfCards.empty()) return true;

    int chosenBtn = 0;
    HMODULE hComCtl = GetModuleHandleW(L"comctl32.dll");
    if (!hComCtl) hComCtl = LoadLibraryW(L"comctl32.dll");
    using PFN_TDI = HRESULT (WINAPI *)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);
    auto pfnTdi = hComCtl ? reinterpret_cast<PFN_TDI>(GetProcAddress(hComCtl, "TaskDialogIndirect")) : nullptr;

    if (pfnTdi) {
        const TASKDIALOG_BUTTON btns[3] = {
            {101, L"无损另存为新 PDF…\n推荐：保留原文件不被改动，将合并/整理后的结果保存为新文件"},
            {102, L"无损覆盖保存原文件\n直接将修改写入当前打开的 PDF 原文件"},
            {103, L"不保存，直接离开\n放弃本次合并、排序、旋转或删除修改"}
        };
        TASKDIALOGCONFIG cfg = {};
        cfg.cbSize = sizeof(cfg);
        cfg.hwndParent = hwnd;
        cfg.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        cfg.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        cfg.pszWindowTitle = L"FlyLook — 保存 PDF 修改";
        cfg.pszMainIcon = TD_WARNING_ICON;
        cfg.pszMainInstruction = L"当前 PDF 有尚未保存的编辑修改";
        cfg.pszContent = L"你对当前 PDF 执行了合并、调序、旋转或删除操作，离开前是否需要无损保存？";
        cfg.cButtons = 3;
        cfg.pButtons = btns;
        cfg.nDefaultButton = 101;
        if (FAILED(pfnTdi(&cfg, &chosenBtn, nullptr, nullptr))) {
            chosenBtn = IDCANCEL;
        }
    } else {
        int ans = MessageBoxW(hwnd,
            L"当前 PDF 有未保存的合并/排序/旋转/删除修改。\n\n• 是(Y)：无损另存为新 PDF\n• 否(N)：不保存直接离开\n• 取消：留在此页面",
            L"FlyLook — 保存 PDF 修改", MB_ICONWARNING | MB_YESNOCANCEL | MB_DEFBUTTON1);
        chosenBtn = (ans == IDYES) ? 101 : ((ans == IDNO) ? 103 : IDCANCEL);
    }

    if (chosenBtn == 101) {
        return SavePdfOrganizer(hwnd, true, true);
    }
    if (chosenBtn == 102) {
        return SavePdfOrganizer(hwnd, false, true);
    }
    if (chosenBtn == 103) {
        g_v.pdfDirty = false;
        g_v.pdfUndoStack.clear();
        g_v.pdfRedoStack.clear();
        return true;
    }
    return false;
}

static void MaybeTriggerLazyFullPrecision() {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    if (IsLosslessVectorExt(LowerExt(g_v.current->filePath))) return; // Vector files use infinite lossless viewport tiles!
    if (g_v.current->isStage1Fast || g_v.current->isFullNative1to1 || g_v.requestedFull1to1 || g_v.upgradingToHd) return;
    const auto &v = g_v.current->visual;
    if (v.sourceWidth > v.renderedWidth + 16 || v.sourceHeight > v.renderedHeight + 16) {
        StartLoadFile(g_v.current->filePath, g_v.currentPage, true);
    }
}

// ============================================================================
// GPU Direct2D Painting (Viewport-Cropped Zoom + Lossless Vector + PDF Organizer)
// ============================================================================

static void FillRoundRect(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
    br->SetColor(col);
    rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br);
}

static void StrokeRoundRect(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, D2D1_RECT_F r, float rad, D2D1_COLOR_F col, float sw = 1.0f) {
    br->SetColor(col);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br, sw);
}

static void DrawTextBox(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, IDWriteTextFormat *tf,
                        const std::wstring &txt, D2D1_RECT_F r, D2D1_COLOR_F col,
                        DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    if (!tf || txt.empty()) return;
    tf->SetTextAlignment(align);
    br->SetColor(col);
    rt->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()), tf, r, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

static void DrawCheckerboardD2D(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, D2D1_RECT_F rc, float tileSz) {
    br->SetColor(g_v.pal.checkerA);
    rt->FillRectangle(rc, br);
    br->SetColor(g_v.pal.checkerB);
    rt->PushAxisAlignedClip(rc, D2D1_ANTIALIAS_MODE_ALIASED);
    for (float y = rc.top; y < rc.bottom; y += tileSz) {
        int row = static_cast<int>((y - rc.top) / tileSz);
        for (float x = rc.left; x < rc.right; x += tileSz) {
            int col = static_cast<int>((x - rc.left) / tileSz);
            if (((row + col) & 1) != 0) rt->FillRectangle(D2D1::RectF(x, y, x + tileSz, y + tileSz), br);
        }
    }
    rt->PopAxisAlignedClip();
}

static void DrawArtworkBackingD2D(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                                  D2D1_RECT_F dst, bool hasAlpha, bool isPdf, float tileSz) {
    if (g_v.canvasBgMode == 1) {
        DrawCheckerboardD2D(rt, br, dst, tileSz);
    } else if (g_v.canvasBgMode == 2) {
        br->SetColor(FlyTheme::Hex(0xFFFFFF));
        rt->FillRectangle(dst, br);
    } else if (g_v.canvasBgMode == 3) {
        br->SetColor(FlyTheme::Hex(0x111318));
        rt->FillRectangle(dst, br);
    } else {
        // Default mode: PDF renders on crisp white paper; AI/PNG/SVG transparent artwork shows checkerboard
        if (isPdf) {
            br->SetColor(FlyTheme::Hex(0xFFFFFF));
            rt->FillRectangle(dst, br);
        } else if (hasAlpha) {
            DrawCheckerboardD2D(rt, br, dst, tileSz);
        }
    }
}

static void PaintFolderGridD2D(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, D2D1_RECT_F rcStage) {
    const float pad = 16.0f, gap = 12.0f;
    const float stageW = rcStage.right - rcStage.left;
    const float stageH = rcStage.bottom - rcStage.top;
    int cols = std::max(2, static_cast<int>((stageW - pad * 2.0f + gap) / (142.0f + gap)));
    float tileW = (stageW - pad * 2.0f - gap * (cols - 1)) / static_cast<float>(cols);
    float tileH = 162.0f;

    int totalItems = static_cast<int>(g_v.folderItems.size());
    if (totalItems == 0) {
        DrawTextBox(rt, br, g_v.tfBody, L"（此文件夹为空）", rcStage, g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
        g_v.folderMaxScrollY = 0.0f;
        return;
    }

    int rows = (totalItems + cols - 1) / cols;
    float contentH = pad * 2.0f + rows * tileH + std::max(0, rows - 1) * gap;
    g_v.folderMaxScrollY = std::max(0.0f, contentH - stageH);
    g_v.folderScrollY = std::max(0.0f, std::min(g_v.folderScrollY, g_v.folderMaxScrollY));

    rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    for (int i = 0; i < totalItems; ++i) {
        auto &it = g_v.folderItems[static_cast<size_t>(i)];
        int r = i / cols, c = i % cols;
        float x = rcStage.left + pad + c * (tileW + gap);
        float y = rcStage.top + pad + r * (tileH + gap) - g_v.folderScrollY;
        D2D1_RECT_F rcTile = D2D1::RectF(x, y, x + tileW, y + tileH);
        it.rcHit = rcTile;
        if (rcTile.bottom < rcStage.top || rcTile.top > rcStage.bottom) continue;

        if (!it.d2dBmp) {
            if (it.hThumb) {
                it.d2dBmp = CreateD2DBitmapFromHBitmap(rt, it.hThumb, it.hasAlpha != FALSE);
                if (it.d2dBmp) { DeleteObject(it.hThumb); it.hThumb = nullptr; }
            } else if (it.hIcon) {
                it.d2dBmp = CreateD2DBitmapFromHIcon(rt, it.hIcon, 48);
                if (it.d2dBmp) { DestroyIcon(it.hIcon); it.hIcon = nullptr; }
            }
        }

        bool hov = (i == g_v.hoverTileIdx);
        FillRoundRect(rt, br, rcTile, 10.0f, hov ? g_v.pal.tileHoverBg : g_v.pal.tileBg);
        StrokeRoundRect(rt, br, rcTile, 10.0f, hov ? g_v.pal.accent : g_v.pal.tileBorder, hov ? 1.5f : 1.0f);

        D2D1_RECT_F rcImgBox = D2D1::RectF(x + 8.0f, y + 8.0f, x + tileW - 8.0f, y + tileH - 32.0f);
        float bw = rcImgBox.right - rcImgBox.left, bh = rcImgBox.bottom - rcImgBox.top;

        if (it.d2dBmp) {
            D2D1_SIZE_F bs = it.d2dBmp->GetSize();
            float dw = bs.width, dh = bs.height;
            if (it.thumbW > 0 && it.thumbH > 0) {
                float sc = std::min(bw / bs.width, bh / bs.height);
                dw = std::max(1.0f, bs.width * sc);
                dh = std::max(1.0f, bs.height * sc);
            }
            D2D1_RECT_F rcDst = D2D1::RectF(rcImgBox.left + (bw - dw) * 0.5f, rcImgBox.top + (bh - dh) * 0.5f,
                                            rcImgBox.left + (bw + dw) * 0.5f, rcImgBox.top + (bh + dh) * 0.5f);
            if (it.hasAlpha && it.thumbW > 0) DrawCheckerboardD2D(rt, br, rcDst, 8.0f);
            rt->DrawBitmap(it.d2dBmp, rcDst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            FillRoundRect(rt, br, D2D1::RectF(rcImgBox.left + 14.0f, rcImgBox.top + 14.0f, rcImgBox.right - 14.0f, rcImgBox.bottom - 14.0f),
                          6.0f, g_v.pal.viewerBtnBg);
        }

        if (!it.isDirectory && !it.extLabel.empty() && it.thumbW > 0) {
            D2D1_RECT_F rcTag = D2D1::RectF(x + 10.0f, y + 10.0f, x + 46.0f, y + 25.0f);
            FillRoundRect(rt, br, rcTag, 4.0f, BadgeColorD2D(it.extLabel));
            DrawTextBox(rt, br, g_v.tfSmall, it.extLabel, rcTag, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        DrawTextBox(rt, br, g_v.tfSmall, it.name,
                    D2D1::RectF(x + 8.0f, y + tileH - 27.0f, x + tileW - 8.0f, y + tileH - 6.0f),
                    hov ? g_v.pal.viewerText : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    if (g_v.folderMaxScrollY > 0.0f) {
        float barH = std::max(32.0f, stageH * stageH / contentH);
        float barY = rcStage.top + 6.0f + (g_v.folderScrollY / g_v.folderMaxScrollY) * (stageH - 12.0f - barH);
        FillRoundRect(rt, br, D2D1::RectF(rcStage.right - 8.0f, barY, rcStage.right - 3.0f, barY + barH),
                      2.5f, FlyTheme::Hex(0x888890, 0.7f));
    }
    rt->PopAxisAlignedClip();
}

static void DrawRotatedBitmapFitted(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                                    ID2D1Bitmap *bmp, D2D1_RECT_F box, int rotDeg,
                                    float alpha, bool drawBorder, bool hasAlpha = false) {
    if (!rt || !bmp) return;
    D2D1_SIZE_F bs = bmp->GetSize();
    if (bs.width <= 0.0f || bs.height <= 0.0f) return;
    int rot = ((rotDeg % 360) + 360) % 360;
    float effW = (rot == 90 || rot == 270) ? bs.height : bs.width;
    float effH = (rot == 90 || rot == 270) ? bs.width  : bs.height;
    float bw = std::max(1.0f, box.right - box.left);
    float bh = std::max(1.0f, box.bottom - box.top);
    float sc = std::min(bw / effW, bh / effH);
    float dw = std::max(1.0f, bs.width * sc);
    float dh = std::max(1.0f, bs.height * sc);
    float cx = (box.left + box.right) * 0.5f;
    float cy = (box.top + box.bottom) * 0.5f;
    D2D1_RECT_F dst = D2D1::RectF(cx - dw * 0.5f, cy - dh * 0.5f, cx + dw * 0.5f, cy + dh * 0.5f);

    D2D1_MATRIX_3X2_F oldTf;
    rt->GetTransform(&oldTf);
    if (rot != 0) {
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(static_cast<float>(rot), D2D1::Point2F(cx, cy)) * oldTf);
    }
    bool isPdfDoc = (!g_v.pdfOrgPath.empty() && LowerExt(g_v.pdfOrgPath) == L".pdf");
    DrawArtworkBackingD2D(rt, br, dst, hasAlpha, isPdfDoc, 6.0f);
    rt->DrawBitmap(bmp, dst, alpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    if (drawBorder) {
        D2D1_COLOR_F artBd = g_v.pal.isDark
            ? FlyTheme::Hex(0xFFFFFF, 0.24f * alpha)
            : FlyTheme::Hex(0x000000, 0.22f * alpha);
        StrokeRoundRect(rt, br, dst, 2.0f, artBd, 1.0f);
    }
    if (rot != 0) rt->SetTransform(oldTf);
}

static void PaintPdfOrganizerD2D(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, D2D1_RECT_F rcStage) {
    const float pad = 22.0f, gap = 18.0f;
    const float stageW = rcStage.right - rcStage.left;
    const float stageH = rcStage.bottom - rcStage.top;
    float targetColW = 190.0f + g_v.sidebarThumbScale * 130.0f; // 190..320 DIP (Ctrl+Wheel scalable!)
    int cols = std::max(2, std::min(6, static_cast<int>((stageW - pad * 2.0f + gap) / (targetColW + gap))));
    float cardW = (stageW - pad * 2.0f - gap * (cols - 1)) / static_cast<float>(cols);
    float cardH = std::max(176.0f, std::min(310.0f, cardW * 0.78f + 46.0f));
    g_v.pdfOrgCols = cols;
    g_v.pdfOrgCardH = cardH;
    bool isAiFile = (g_v.current && LowerExt(g_v.current->filePath) == L".ai");

    int total = static_cast<int>(g_v.pdfCards.size());
    int rows = std::max(1, (total + cols - 1) / cols);
    float contentH = pad * 2.0f + rows * cardH + std::max(0, rows - 1) * gap;
    g_v.pdfMaxScrollY = std::max(0.0f, contentH - stageH);
    g_v.pdfScrollY = std::max(0.0f, std::min(g_v.pdfScrollY, g_v.pdfMaxScrollY));

    rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    for (int i = 0; i < total; ++i) {
        auto &card = g_v.pdfCards[static_cast<size_t>(i)];
        int r = i / cols, c = i % cols;
        float x = rcStage.left + pad + c * (cardW + gap);
        float y = rcStage.top + pad + r * (cardH + gap) - g_v.pdfScrollY;
        card.rcCard = D2D1::RectF(x, y, x + cardW, y + cardH);
        card.rcRotCw = card.rcRotCcw = card.rcDel = card.rcCheck = {};
        if (g_v.pdfCardsEditable) {
            float bx = x + cardW - 28.0f;
            card.rcCheck = D2D1::RectF(bx, y + 5.0f, bx + 22.0f, y + 27.0f);
            bx -= 26.0f;
            if (total > 1) {
                card.rcDel = D2D1::RectF(bx, y + 6.0f, bx + 22.0f, y + 26.0f);
                bx -= 26.0f;
            }
            card.rcRotCcw = D2D1::RectF(bx, y + 6.0f, bx + 22.0f, y + 26.0f);
            bx -= 26.0f;
            card.rcRotCw  = D2D1::RectF(bx, y + 6.0f, bx + 22.0f, y + 26.0f);
        }

        if (card.rcCard.bottom < rcStage.top || card.rcCard.top > rcStage.bottom) continue;

        if (!card.d2dBmp && card.hThumb) {
            card.d2dBmp = CreateD2DBitmapFromHBitmap(rt, card.hThumb, card.hasAlpha != FALSE);
            if (card.d2dBmp) { DeleteObject(card.hThumb); card.hThumb = nullptr; }
        }

        bool isMultiSel = (g_v.pdfCardsEditable && g_v.pdfSelectedUids.count(card.cardUid) != 0);
        bool dragGroup = (g_v.pdfDraggingActive && !g_v.pdfDragInSidebar && g_v.pdfDragIdx >= 0 &&
                          g_v.pdfDragIdx < total && g_v.pdfSelectedUids.size() > 1 &&
                          g_v.pdfSelectedUids.count(g_v.pdfCards[static_cast<size_t>(g_v.pdfDragIdx)].cardUid) != 0);
        bool isDragged = (g_v.pdfDraggingActive && !g_v.pdfDragInSidebar &&
                          (g_v.pdfDragIdx == i || (dragGroup && isMultiSel)));
        bool hov = (!g_v.pdfDraggingActive && g_v.pdfHoverCard == i);
        bool isCur = (i == g_v.pdfSelectedCard);
        float alpha = isDragged ? 0.30f : 1.0f;

        D2D1_COLOR_F bg = hov ? g_v.pal.tileHoverBg : g_v.pal.tileBg; bg.a *= alpha;
        D2D1_COLOR_F bd = isMultiSel ? FlyTheme::Hex(0x10B981) : ((hov || isCur) ? g_v.pal.accent : g_v.pal.tileBorder); bd.a *= alpha;
        FillRoundRect(rt, br, card.rcCard, 10.0f, bg);
        StrokeRoundRect(rt, br, card.rcCard, 10.0f, bd, (isMultiSel || isCur) ? 2.0f : (hov ? 1.5f : 1.0f));

        // Top artboard/page title header (Illustrator All-Artboards style + Merged PDF source tag!)
        bool fromOtherPdf = (!card.sourcePdfPath.empty() && !g_v.pdfOrgPath.empty() &&
                             _wcsicmp(card.sourcePdfPath.c_str(), g_v.pdfOrgPath.c_str()) != 0);
        wchar_t pgLbl[160] = {};
        std::wstring srcTag = fromOtherPdf ? FileNameOf(card.sourcePdfPath) : FileNameOf(g_v.pdfOrgPath.empty() ? card.sourcePdfPath : g_v.pdfOrgPath);
        wchar_t dimTag[48] = {};
        if (card.thumbW > 0 && card.thumbH > 0) {
            int dw = (card.rotateDeg == 90 || card.rotateDeg == 270) ? card.thumbH : card.thumbW;
            int dh = (card.rotateDeg == 90 || card.rotateDeg == 270) ? card.thumbW : card.thumbH;
            _snwprintf(dimTag, 47, L" · %d×%d", dw, dh);
        }
        if (isAiFile) {
            _snwprintf(pgLbl, 159, L"%02d - 画板 %d%ls", i + 1, card.origPageIdx + 1, dimTag);
        } else if (fromOtherPdf) {
            if (card.rotateDeg != 0) _snwprintf(pgLbl, 159, L"%02d - %ls #%d · %d°%ls", i + 1, srcTag.c_str(), card.origPageIdx + 1, card.rotateDeg, dimTag);
            else _snwprintf(pgLbl, 159, L"%02d - %ls #%d%ls", i + 1, srcTag.c_str(), card.origPageIdx + 1, dimTag);
        } else if (card.origPageIdx == i && card.rotateDeg == 0) {
            _snwprintf(pgLbl, 159, L"%02d - %ls #%d%ls", i + 1, srcTag.c_str(), i + 1, dimTag);
        } else if (card.rotateDeg != 0) {
            _snwprintf(pgLbl, 159, L"%02d - 原#%d · %d°%ls", i + 1, card.origPageIdx + 1, card.rotateDeg, dimTag);
        } else {
            _snwprintf(pgLbl, 159, L"%02d - 第 %d 页 (原 %d)%ls", i + 1, i + 1, card.origPageIdx + 1, dimTag);
        }
        DrawTextBox(rt, br, g_v.tfSmall, pgLbl,
                    D2D1::RectF(x + 10.0f, y + 6.0f, x + cardW - (g_v.pdfCardsEditable ? (hov ? 112.0f : 34.0f) : 10.0f), y + 26.0f),
                    (hov || isCur) ? g_v.pal.viewerText : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Crisp page/artboard thumbnail preview
        D2D1_RECT_F imgBox = D2D1::RectF(x + 10.0f, y + 30.0f, x + cardW - 10.0f, y + cardH - 12.0f);
        if (card.d2dBmp) {
            DrawRotatedBitmapFitted(rt, br, card.d2dBmp, imgBox, card.rotateDeg, alpha, true, card.hasAlpha != FALSE);
        } else {
            FillRoundRect(rt, br, D2D1::RectF(imgBox.left + 12.0f, imgBox.top + 8.0f, imgBox.right - 12.0f, imgBox.bottom - 8.0f),
                          6.0f, g_v.pal.viewerBtnBg);
        }

        // Hover quick actions for editable PDF: Rotate CW, Rotate CCW, Delete!
        if (hov && g_v.pdfCardsEditable) {
            auto drawMiniAct = [&](D2D1_RECT_F r, const wchar_t *sym, int actId, bool danger) {
                if (r.right <= r.left) return;
                bool ah = (g_v.pdfHoverAction == actId);
                D2D1_COLOR_F abg = danger ? (ah ? FlyTheme::Hex(0xEF4444) : FlyTheme::Hex(0xDC2626, 0.88f))
                                          : (ah ? g_v.pal.accent : g_v.pal.viewerBtnBg);
                FillRoundRect(rt, br, r, 6.0f, abg);
                if (!danger && !ah) StrokeRoundRect(rt, br, r, 6.0f, g_v.pal.viewerBorder, 1.0f);
                DrawTextBox(rt, br, danger ? g_v.tfSmall : g_v.tfBody, sym, r, (danger || ah) ? FlyTheme::Hex(0xFFFFFF) : g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
            };
            drawMiniAct(card.rcRotCw,  L"↻", 1, false);
            drawMiniAct(card.rcRotCcw, L"↺", 2, false);
            drawMiniAct(card.rcDel,    L"✕", 3, true);
        }
        // Always show top-right multi-select circle checkbox on editable cards
        if (g_v.pdfCardsEditable && card.rcCheck.right > card.rcCheck.left && (isMultiSel || hov || !g_v.pdfSelectedUids.empty())) {
            bool chkHov = (hov && g_v.pdfHoverAction == 4);
            D2D1_COLOR_F cbg = isMultiSel ? FlyTheme::Hex(0x10B981) : (chkHov ? g_v.pal.viewerBtnHover : FlyTheme::Hex(0x000000, 0.35f));
            D2D1_COLOR_F cbd = isMultiSel ? FlyTheme::Hex(0x34D399) : (chkHov ? g_v.pal.accent : g_v.pal.viewerSubText);
            FillRoundRect(rt, br, card.rcCheck, 11.0f, cbg);
            StrokeRoundRect(rt, br, card.rcCheck, 11.0f, cbd, isMultiSel ? 1.5f : 1.0f);
            if (isMultiSel) {
                DrawTextBox(rt, br, g_v.tfSmall, L"✓", card.rcCheck, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }
    }

    // Insertion drop-indicator vertical accent bar + floating drag ghost card!
    if (g_v.pdfDraggingActive && !g_v.pdfDragInSidebar && g_v.pdfDragIdx >= 0 && g_v.pdfDragIdx < total) {
        if (g_v.pdfDropInsertIdx >= 0 && g_v.pdfDropInsertIdx <= total) {
            int slot = std::min(g_v.pdfDropInsertIdx, total - 1);
            int r = slot / cols, c = slot % cols;
            bool atEnd = (g_v.pdfDropInsertIdx == total);
            float barX = atEnd
                ? (rcStage.left + pad + ((total - 1) % cols) * (cardW + gap) + cardW + gap * 0.5f)
                : (rcStage.left + pad + c * (cardW + gap) - gap * 0.5f);
            float barY = rcStage.top + pad + r * (cardH + gap) - g_v.pdfScrollY;
            FillRoundRect(rt, br, D2D1::RectF(barX - 2.0f, barY + 6.0f, barX + 2.0f, barY + cardH - 6.0f),
                          2.0f, g_v.pal.accent);
        }

        const auto &dc = g_v.pdfCards[static_cast<size_t>(g_v.pdfDragIdx)];
        float gw = cardW * 0.84f, gh = cardH * 0.84f;
        D2D1_RECT_F rcGhost = D2D1::RectF(g_v.pdfDragCurX - gw * 0.5f, g_v.pdfDragCurY - gh * 0.5f,
                                          g_v.pdfDragCurX + gw * 0.5f, g_v.pdfDragCurY + gh * 0.5f);
        FillRoundRect(rt, br, rcGhost, 10.0f, g_v.pal.tileHoverBg);
        StrokeRoundRect(rt, br, rcGhost, 10.0f, g_v.pal.accent, 2.0f);
        if (dc.d2dBmp) {
            DrawRotatedBitmapFitted(rt, br, dc.d2dBmp,
                D2D1::RectF(rcGhost.left + 8.0f, rcGhost.top + 8.0f, rcGhost.right - 8.0f, rcGhost.bottom - 8.0f),
                dc.rotateDeg, 0.90f, false);
        }
        if (g_v.pdfSelectedUids.size() > 1 && g_v.pdfSelectedUids.count(dc.cardUid) != 0) {
            wchar_t cntTxt[32] = {};
            _snwprintf(cntTxt, 31, L"%zu 页", g_v.pdfSelectedUids.size());
            D2D1_RECT_F badge = D2D1::RectF(rcGhost.right - 56.0f, rcGhost.top + 8.0f, rcGhost.right - 8.0f, rcGhost.top + 30.0f);
            FillRoundRect(rt, br, badge, 10.0f, FlyTheme::Hex(0x10B981));
            DrawTextBox(rt, br, g_v.tfSmall, cntTxt, badge, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    if (g_v.pdfMarqueeActive && g_v.pdfCardsEditable) {
        float msY = g_v.pdfMarqueeStartY + (g_v.pdfMarqueeStartScrollY - g_v.pdfScrollY);
        D2D1_RECT_F rcSel = D2D1::RectF(
            std::min(g_v.pdfMarqueeStartX, g_v.pdfMarqueeCurX),
            std::min(msY, g_v.pdfMarqueeCurY),
            std::max(g_v.pdfMarqueeStartX, g_v.pdfMarqueeCurX),
            std::max(msY, g_v.pdfMarqueeCurY));
        D2D1_COLOR_F fillCol = g_v.pal.accent; fillCol.a = 0.16f;
        D2D1_COLOR_F strokeCol = g_v.pal.accent; strokeCol.a = 0.85f;
        br->SetColor(fillCol);
        rt->FillRectangle(rcSel, br);
        br->SetColor(strokeCol);
        rt->DrawRectangle(rcSel, br, 1.25f);
    }

    if (g_v.pdfMaxScrollY > 0.0f) {
        float barH = std::max(32.0f, stageH * stageH / contentH);
        float barY = rcStage.top + 6.0f + (g_v.pdfScrollY / g_v.pdfMaxScrollY) * (stageH - 12.0f - barH);
        FillRoundRect(rt, br, D2D1::RectF(rcStage.right - 8.0f, barY, rcStage.right - 3.0f, barY + barH),
                      2.5f, FlyTheme::Hex(0x888890, 0.7f));
    }
    rt->PopAxisAlignedClip();
}

// Acrobat-Style Collapsible Right Page Sidebar (thumbnail size slider, live rotate CW/CCW, delete, drag-reorder!)
static void PaintRightSidebarD2D(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float W, float hdrH, float H, float hudH) {
    g_v.rcSidebar = {};
    g_v.rcSbSliderTrack = {};
    g_v.rcSbSave = g_v.rcSbSaveAs = g_v.rcSbUndo = g_v.rcSbRedo = {};
    g_v.rcBtnSidebarToggle = {};
    g_v.rcBtnSidebarEdgeToggle = {};

    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    bool hasDeck = (!g_v.pdfCards.empty() && (g_v.pdfCards.size() > 1 || g_v.pdfDirty));
    if (!hasDeck) return;

    // Collapsed state -> sleek floating vertical tab on the right edge!
    if (!g_v.sidebarOpen) {
        float tabW = 26.0f, tabH = 74.0f;
        float midY = hdrH + (H - hdrH - hudH) * 0.5f;
        g_v.rcBtnSidebarToggle = D2D1::RectF(W - tabW, midY - tabH * 0.5f, W - 1.0f, midY + tabH * 0.5f);
        bool hov = (g_v.hoverBtn == 16);
        FillRoundRect(rt, br, g_v.rcBtnSidebarToggle, 8.0f, hov ? g_v.pal.viewerBtnHover : g_v.pal.viewerChrome);
        StrokeRoundRect(rt, br, g_v.rcBtnSidebarToggle, 8.0f, hov ? g_v.pal.accent : g_v.pal.viewerBorder, 1.0f);
        DrawTextBox(rt, br, g_v.tfSmall, L"‹\n页\n面", g_v.rcBtnSidebarToggle,
                    hov ? g_v.pal.accent : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }

    float sbW = GetSidebarWidthDip();
    D2D1_RECT_F sb = D2D1::RectF(W - sbW, hdrH, W, std::max(hdrH, H - hudH));
    g_v.rcSidebar = sb;

    // Sidebar backdrop + left hairline divider
    br->SetColor(g_v.pal.viewerChrome);
    rt->FillRectangle(sb, br);
    br->SetColor(g_v.pal.viewerBorder);
    rt->FillRectangle(D2D1::RectF(sb.left, sb.top, sb.left + 1.0f, sb.bottom), br);

    // Sleek Left-Edge Collapse Handle Tab ("›") vertically centered on the sidebar border!
    {
        float handleW = 18.0f, handleH = 60.0f;
        float midY = sb.top + (sb.bottom - sb.top) * 0.5f;
        g_v.rcBtnSidebarEdgeToggle = D2D1::RectF(sb.left - handleW, midY - handleH * 0.5f, sb.left + 1.0f, midY + handleH * 0.5f);
        bool eHov = (g_v.hoverBtn == 26);
        FillRoundRect(rt, br, g_v.rcBtnSidebarEdgeToggle, 7.0f, eHov ? g_v.pal.viewerBtnHover : g_v.pal.viewerChrome);
        StrokeRoundRect(rt, br, g_v.rcBtnSidebarEdgeToggle, 7.0f, eHov ? g_v.pal.accent : g_v.pal.viewerBorder, 1.0f);
        // Clean flush seam on right side touching sidebar
        br->SetColor(eHov ? g_v.pal.viewerBtnHover : g_v.pal.viewerChrome);
        rt->FillRectangle(D2D1::RectF(sb.left - 3.0f, midY - handleH * 0.5f + 1.0f, sb.left + 1.0f, midY + handleH * 0.5f - 1.0f), br);
        DrawTextBox(rt, br, g_v.tfBold, L"›", g_v.rcBtnSidebarEdgeToggle,
                    eHov ? g_v.pal.accent : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // 1. Sidebar Top Header (38 DIPs): "页面" + Thumbnail Size Slider + Collapse "✕"
    const float sbHdrH = 38.0f;
    br->SetColor(g_v.pal.viewerBorder);
    rt->FillRectangle(D2D1::RectF(sb.left + 1.0f, sb.top + sbHdrH - 1.0f, sb.right, sb.top + sbHdrH), br);

    DrawTextBox(rt, br, g_v.tfBold, L"页面",
                D2D1::RectF(sb.left + 12.0f, sb.top, sb.left + 50.0f, sb.top + sbHdrH),
                g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_LEADING);

    // Collapse button
    g_v.rcBtnSidebarToggle = D2D1::RectF(sb.right - 30.0f, sb.top + 8.0f, sb.right - 8.0f, sb.top + 30.0f);
    bool closeHov = (g_v.hoverBtn == 16);
    if (closeHov) FillRoundRect(rt, br, g_v.rcBtnSidebarToggle, 6.0f, g_v.pal.viewerBtnHover);
    DrawTextBox(rt, br, g_v.tfSmall, L"✕", g_v.rcBtnSidebarToggle,
                closeHov ? g_v.pal.viewerText : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);

    // Thumbnail Size Slider (Acrobat-style small icon — track & knob — large icon!)
    float slLeft = sb.left + 54.0f;
    float slRight = g_v.rcBtnSidebarToggle.left - 8.0f;
    if (slRight - slLeft >= 56.0f) {
        float midY = sb.top + sbHdrH * 0.5f;
        // Small thumb icon
        StrokeRoundRect(rt, br, D2D1::RectF(slLeft, midY - 4.0f, slLeft + 8.0f, midY + 4.0f), 1.5f, g_v.pal.viewerSubText, 1.1f);
        // Large thumb icon
        StrokeRoundRect(rt, br, D2D1::RectF(slRight - 11.0f, midY - 6.0f, slRight, midY + 6.0f), 2.0f, g_v.pal.viewerSubText, 1.1f);
        float trL = slLeft + 14.0f, trR = slRight - 17.0f;
        g_v.rcSbSliderTrack = D2D1::RectF(trL - 6.0f, sb.top + 6.0f, trR + 6.0f, sb.top + sbHdrH - 6.0f);
        float t = std::max(0.0f, std::min(1.0f, g_v.sidebarThumbScale));
        float knobX = trL + (trR - trL) * t;
        FillRoundRect(rt, br, D2D1::RectF(trL, midY - 1.5f, trR, midY + 1.5f), 1.5f, g_v.pal.viewerBorder);
        FillRoundRect(rt, br, D2D1::RectF(trL, midY - 1.5f, knobX, midY + 1.5f), 1.5f, g_v.pal.accent);
        br->SetColor(g_v.pal.accent);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, midY), 5.5f, 5.5f), br);
        br->SetColor(FlyTheme::Hex(0xFFFFFF));
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, midY), 5.5f, 5.5f), br, 1.2f);
    }

    // 2. Optional Bottom Save Bar (when .pdf has unsaved reorder / rotate / delete changes!)
    const float sbFootH = (g_v.pdfCardsEditable && g_v.pdfDirty) ? 40.0f : 0.0f;
    D2D1_RECT_F listRc = D2D1::RectF(sb.left + 1.0f, sb.top + sbHdrH, sb.right, std::max(sb.top + sbHdrH, sb.bottom - sbFootH));
    float listH = listRc.bottom - listRc.top;

    // 3. Scrollable Vertical Thumbnail List
    const float topPad = 12.0f, cardGap = 14.0f;
    const float actionColW = g_v.pdfCardsEditable ? 32.0f : 10.0f;
    float thumbH = 74.0f + g_v.sidebarThumbScale * 96.0f; // 74 .. 170 DIP
    float itemH = thumbH + 26.0f;
    float cardL = listRc.left + 14.0f;
    float cardR = std::max(cardL + 72.0f, listRc.right - actionColW - 10.0f);

    int total = static_cast<int>(g_v.pdfCards.size());
    float contentH = topPad * 2.0f + total * itemH + std::max(0, total - 1) * cardGap;
    g_v.sidebarMaxScrollY = std::max(0.0f, contentH - listH);
    if (g_v.sidebarPendingScrollToSel && total > 0) {
        g_v.sidebarPendingScrollToSel = false;
        int sel = std::max(0, std::min(total - 1, g_v.pdfSelectedCard));
        float selTop = topPad + sel * (itemH + cardGap);
        float selCenter = selTop + itemH * 0.5f;
        float desired = selCenter - listH * 0.5f;
        g_v.sidebarScrollY = std::max(0.0f, std::min(g_v.sidebarMaxScrollY, desired));
    }
    g_v.sidebarScrollY = std::max(0.0f, std::min(g_v.sidebarScrollY, g_v.sidebarMaxScrollY));

    rt->PushAxisAlignedClip(listRc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    for (int i = 0; i < total; ++i) {
        auto &card = g_v.pdfCards[static_cast<size_t>(i)];
        float y = listRc.top + topPad + i * (itemH + cardGap) - g_v.sidebarScrollY;
        D2D1_RECT_F rcThumbBox = D2D1::RectF(cardL, y, cardR, y + thumbH);
        // Expand hit rect slightly right to include the floating vertical action strip!
        card.rcCard = D2D1::RectF(cardL - 4.0f, y - 4.0f, listRc.right - 6.0f, y + itemH);
        card.rcRotCw = card.rcRotCcw = card.rcDel = {};

        if (card.rcCard.bottom < listRc.top || card.rcCard.top > listRc.bottom) continue;

        if (!card.d2dBmp && card.hThumb) {
            card.d2dBmp = CreateD2DBitmapFromHBitmap(rt, card.hThumb, card.hasAlpha != FALSE);
            if (card.d2dBmp) { DeleteObject(card.hThumb); card.hThumb = nullptr; }
        }

        bool isCur = (i == g_v.pdfSelectedCard);
        bool hov = (!g_v.pdfDraggingActive && g_v.pdfHoverCard == i);
        bool isDragged = (g_v.pdfDraggingActive && g_v.pdfDragInSidebar && g_v.pdfDragIdx == i);
        float alpha = isDragged ? 0.30f : 1.0f;

        D2D1_COLOR_F cbg = (hov || isCur) ? g_v.pal.tileHoverBg : g_v.pal.tileBg; cbg.a *= alpha;
        D2D1_COLOR_F cbd = isCur ? g_v.pal.accent : (hov ? g_v.pal.accent : g_v.pal.tileBorder); cbd.a *= alpha;
        FillRoundRect(rt, br, rcThumbBox, 7.0f, cbg);
        StrokeRoundRect(rt, br, rcThumbBox, 7.0f, cbd, isCur ? 2.0f : (hov ? 1.4f : 1.0f));

        D2D1_RECT_F imgBox = D2D1::RectF(rcThumbBox.left + 6.0f, rcThumbBox.top + 6.0f,
                                         rcThumbBox.right - 6.0f, rcThumbBox.bottom - 6.0f);
        if (card.d2dBmp) {
            DrawRotatedBitmapFitted(rt, br, card.d2dBmp, imgBox, card.rotateDeg, alpha, true, card.hasAlpha != FALSE);
        } else {
            FillRoundRect(rt, br, D2D1::RectF(imgBox.left + 8.0f, imgBox.top + 6.0f, imgBox.right - 8.0f, imgBox.bottom - 6.0f),
                          4.0f, g_v.pal.viewerBtnBg);
        }

        // Page index label centered below thumbnail
        wchar_t lbl[48] = {};
        if (card.rotateDeg != 0) _snwprintf(lbl, 47, L"%d · %d°", i + 1, card.rotateDeg);
        else _snwprintf(lbl, 47, L"%d", i + 1);
        DrawTextBox(rt, br, g_v.tfSmall, lbl,
                    D2D1::RectF(rcThumbBox.left, rcThumbBox.bottom + 3.0f, rcThumbBox.right, y + itemH),
                    isCur ? g_v.pal.accent : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Acrobat-style Floating Right Vertical Action Strip (CW Rotate / CCW Rotate / Delete) on Active or Hover PDF card!
        if (g_v.pdfCardsEditable && (hov || isCur) && !g_v.pdfDraggingActive) {
            float sx = rcThumbBox.right + 5.0f;
            float btnSz = 22.0f;
            int nBtns = (total > 1) ? 3 : 2;
            float stripH = nBtns * btnSz + (nBtns - 1) * 3.0f + 6.0f;
            float sy = rcThumbBox.top + std::max(0.0f, (thumbH - stripH) * 0.5f);
            D2D1_RECT_F stripRc = D2D1::RectF(sx, sy, sx + btnSz + 4.0f, sy + stripH);
            FillRoundRect(rt, br, stripRc, 7.0f, g_v.pal.viewerStage);
            StrokeRoundRect(rt, br, stripRc, 7.0f, g_v.pal.viewerBorder, 1.0f);

            float by = sy + 3.0f;
            card.rcRotCw = D2D1::RectF(sx + 2.0f, by, sx + 2.0f + btnSz, by + btnSz);
            by += btnSz + 3.0f;
            card.rcRotCcw = D2D1::RectF(sx + 2.0f, by, sx + 2.0f + btnSz, by + btnSz);
            if (total > 1) {
                by += btnSz + 3.0f;
                card.rcDel = D2D1::RectF(sx + 2.0f, by, sx + 2.0f + btnSz, by + btnSz);
            }

            auto drawSbAct = [&](D2D1_RECT_F r, const wchar_t *sym, int actId, bool danger) {
                if (r.right <= r.left) return;
                bool ah = (hov && g_v.pdfHoverAction == actId);
                if (ah) {
                    FillRoundRect(rt, br, r, 5.0f, danger ? FlyTheme::Hex(0xDC2626) : g_v.pal.accent);
                }
                DrawTextBox(rt, br, danger ? g_v.tfSmall : g_v.tfBody, sym, r,
                            ah ? FlyTheme::Hex(0xFFFFFF) : (danger ? FlyTheme::Hex(0xDC2626) : g_v.pal.viewerText),
                            DWRITE_TEXT_ALIGNMENT_CENTER);
            };
            drawSbAct(card.rcRotCw,  L"↻", 1, false);
            drawSbAct(card.rcRotCcw, L"↺", 2, false);
            drawSbAct(card.rcDel,    L"✕", 3, true);
        }
    }

    // Drag-and-drop horizontal blue insertion indicator + ghost preview in sidebar
    if (g_v.pdfDraggingActive && g_v.pdfDragInSidebar && g_v.pdfDragIdx >= 0 && g_v.pdfDragIdx < total) {
        if (g_v.pdfDropInsertIdx >= 0 && g_v.pdfDropInsertIdx <= total) {
            float barY = listRc.top + topPad + g_v.pdfDropInsertIdx * (itemH + cardGap) - cardGap * 0.5f - g_v.sidebarScrollY;
            FillRoundRect(rt, br, D2D1::RectF(cardL, barY - 2.0f, cardR, barY + 2.0f), 2.0f, g_v.pal.accent);
        }
        const auto &dc = g_v.pdfCards[static_cast<size_t>(g_v.pdfDragIdx)];
        float gw = (cardR - cardL) * 0.85f, gh = thumbH * 0.85f;
        D2D1_RECT_F rcGhost = D2D1::RectF(g_v.pdfDragCurX - gw * 0.5f, g_v.pdfDragCurY - gh * 0.5f,
                                          g_v.pdfDragCurX + gw * 0.5f, g_v.pdfDragCurY + gh * 0.5f);
        FillRoundRect(rt, br, rcGhost, 7.0f, g_v.pal.tileHoverBg);
        StrokeRoundRect(rt, br, rcGhost, 7.0f, g_v.pal.accent, 2.0f);
        if (dc.d2dBmp) DrawRotatedBitmapFitted(rt, br, dc.d2dBmp, rcGhost, dc.rotateDeg, 0.88f, false);
    }

    if (g_v.sidebarMaxScrollY > 0.0f) {
        float barH = std::max(28.0f, listH * listH / contentH);
        float barY = listRc.top + 4.0f + (g_v.sidebarScrollY / g_v.sidebarMaxScrollY) * (listH - 8.0f - barH);
        FillRoundRect(rt, br, D2D1::RectF(listRc.right - 5.0f, barY, listRc.right - 2.0f, barY + barH),
                      1.5f, FlyTheme::Hex(0x888890, 0.65f));
    }
    rt->PopAxisAlignedClip();

    // 4. Sticky Bottom Save Bar when PDF is modified
    if (sbFootH > 0.0f) {
        D2D1_RECT_F foot = D2D1::RectF(sb.left + 1.0f, sb.bottom - sbFootH, sb.right, sb.bottom);
        br->SetColor(g_v.pal.viewerChrome);
        rt->FillRectangle(foot, br);
        br->SetColor(g_v.pal.viewerBorder);
        rt->FillRectangle(D2D1::RectF(foot.left, foot.top, foot.right, foot.top + 1.0f), br);

        float padX = 8.0f, gapX = 5.0f;
        bool hasRedo = !g_v.pdfRedoStack.empty();
        float fy0 = foot.top + 7.0f, fy1 = foot.bottom - 7.0f;
        float fx = foot.left + padX;
        if (hasRedo) {
            float usableW = (foot.right - foot.left) - padX * 2.0f - gapX * 3.0f;
            float wUndo = std::max(34.0f, usableW * 0.22f);
            float wRedo = std::max(34.0f, usableW * 0.22f);
            float wSaveAs = std::max(44.0f, usableW * 0.30f);
            float wSave = std::max(38.0f, usableW - wUndo - wRedo - wSaveAs);
            g_v.rcSbUndo   = D2D1::RectF(fx, fy0, fx + wUndo, fy1); fx += wUndo + gapX;
            g_v.rcSbRedo   = D2D1::RectF(fx, fy0, fx + wRedo, fy1); fx += wRedo + gapX;
            g_v.rcSbSaveAs = D2D1::RectF(fx, fy0, fx + wSaveAs, fy1); fx += wSaveAs + gapX;
            g_v.rcSbSave   = D2D1::RectF(fx, fy0, fx + wSave, fy1);
        } else {
            float usableW = (foot.right - foot.left) - padX * 2.0f - gapX * 2.0f;
            float wUndo = std::max(38.0f, usableW * 0.28f);
            float wSaveAs = std::max(48.0f, usableW * 0.36f);
            float wSave = std::max(44.0f, usableW - wUndo - wSaveAs);
            g_v.rcSbUndo   = D2D1::RectF(fx, fy0, fx + wUndo, fy1); fx += wUndo + gapX;
            g_v.rcSbRedo   = {};
            g_v.rcSbSaveAs = D2D1::RectF(fx, fy0, fx + wSaveAs, fy1); fx += wSaveAs + gapX;
            g_v.rcSbSave   = D2D1::RectF(fx, fy0, fx + wSave, fy1);
        }

        auto drawFootBtn = [&](D2D1_RECT_F r, const wchar_t *txt, int id, bool accent) {
            bool h = (g_v.hoverBtn == id);
            FillRoundRect(rt, br, r, 6.0f, accent ? (h ? g_v.pal.primaryBtnHover : g_v.pal.accent)
                                                   : (h ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg));
            if (!accent) StrokeRoundRect(rt, br, r, 6.0f, g_v.pal.viewerBorder, 1.0f);
            DrawTextBox(rt, br, g_v.tfSmall, txt, r, accent ? FlyTheme::Hex(0xFFFFFF) : g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        };
        drawFootBtn(g_v.rcSbUndo,   L"撤销",   24, false);
        if (hasRedo) drawFootBtn(g_v.rcSbRedo, L"重做", 28, false);
        drawFootBtn(g_v.rcSbSaveAs, L"另存为", 23, false);
        drawFootBtn(g_v.rcSbSave,   L"保存",   22, true);
    }
}

static void PaintViewerD2D(HWND hwnd) {
    if (!EnsureViewerRenderTarget(hwnd)) return;
    ID2D1HwndRenderTarget *rt = g_v.rt;
    ID2D1SolidColorBrush *br = g_v.br;

    RECT rcCli = {};
    GetClientRect(hwnd, &rcCli);
    UINT pxW = static_cast<UINT>(std::max<LONG>(1, rcCli.right));
    UINT pxH = static_cast<UINT>(std::max<LONG>(1, rcCli.bottom));
    D2D1_SIZE_U curPx = rt->GetPixelSize();
    if (curPx.width != pxW || curPx.height != pxH) rt->Resize(D2D1::SizeU(pxW, pxH));

    float W = g_v.Dip(static_cast<int>(pxW));
    float H = g_v.Dip(static_cast<int>(pxH));
    const float hdrH = 44.0f;
    const float hudH = 36.0f;
    D2D1_RECT_F rcStage = GetCanvasRectDip(hwnd);

    rt->BeginDraw();
    rt->Clear(g_v.pal.viewerStage);
    g_v.lastArtRectDip = {};
    g_v.spreadHits.clear();

    bool isSpreadVisual = (g_v.current && g_v.spreadMode > 1 && g_v.pdfCards.size() > 1 &&
                           (g_v.current->kind == PreviewContentKind::Visual || g_v.current->kind == PreviewContentKind::Loading));
    bool isAnyVisual = (g_v.current && (g_v.current->kind == PreviewContentKind::Visual || isSpreadVisual));
    bool curIsPdf = (g_v.current && LowerExt(g_v.current->filePath) == L".pdf");
    if (isAnyVisual && g_v.canvasBgMode == 3) {
        br->SetColor(FlyTheme::Hex(0x111318));
        rt->FillRectangle(rcStage, br);
    }

    // 1. Stage Content
    if (g_v.current) {
        if (g_v.current->kind == PreviewContentKind::FolderGrid) {
            PaintFolderGridD2D(rt, br, rcStage);
        } else if (g_v.current->kind == PreviewContentKind::PdfOrganizer) {
            PaintPdfOrganizerD2D(rt, br, rcStage);
        } else if (g_v.current->kind == PreviewContentKind::Visual || isSpreadVisual) {
            if (!g_v.current->d2dBmp && g_v.current->visual.hBitmap) {
                g_v.current->d2dBmp = CreateD2DBitmapFromHBitmap(rt, g_v.current->visual.hBitmap,
                                                                 g_v.current->visual.hasTransparency != FALSE);
                if (g_v.current->d2dBmp) {
                    DeleteObject(g_v.current->visual.hBitmap);
                    g_v.current->visual.hBitmap = nullptr;
                }
            }
            if (isSpreadVisual) {
                int totalPages = static_cast<int>(g_v.pdfCards.size());
                int activeIdx = std::max(0, std::min(totalPages - 1, g_v.pdfSelectedCard));
                float stageW = std::max(40.0f, rcStage.right - rcStage.left);
                float stageH = std::max(40.0f, rcStage.bottom - rcStage.top);
                float pad = 14.0f, gap = 12.0f;

                // Determine reference aspect ratio from active HD bitmap or first available card
                D2D1_SIZE_F refSz = D2D1::SizeF(1000.0f, 1000.0f);
                if (g_v.current->d2dBmp) {
                    refSz = g_v.current->d2dBmp->GetSize();
                } else {
                    for (const auto &c : g_v.pdfCards) {
                        if (c.thumbW > 0 && c.thumbH > 0) { refSz = D2D1::SizeF(static_cast<float>(c.thumbW), static_cast<float>(c.thumbH)); break; }
                    }
                }
                float aspect = (refSz.height > 1.0f) ? (refSz.width / refSz.height) : 1.0f;
                bool isLandscape = (aspect > 1.15f);
                bool isUltraWide = (aspect > 2.2f);

                double baseFitZ = ComputeFitZoom(hwnd);
                double z = g_v.fitMode ? baseFitZ : g_v.zoom;
                g_v.zoom = z;
                float zFactor = g_v.fitMode ? 1.0f : static_cast<float>(std::max(0.2, std::min(16.0, z / std::max(0.01, baseFitZ))));
                D2D1_POINT_2F stageCtr = D2D1::Point2F((rcStage.left + rcStage.right) * 0.5f, (rcStage.top + rcStage.bottom) * 0.5f);

                auto transformRect = [&](D2D1_RECT_F r) -> D2D1_RECT_F {
                    if (zFactor == 1.0f && g_v.panX == 0.0 && g_v.panY == 0.0) return r;
                    auto xf = [&](float x, float y) -> D2D1_POINT_2F {
                        return D2D1::Point2F(stageCtr.x + (x - stageCtr.x) * zFactor + static_cast<float>(g_v.panX),
                                             stageCtr.y + (y - stageCtr.y) * zFactor + static_cast<float>(g_v.panY));
                    };
                    D2D1_POINT_2F p1 = xf(r.left, r.top), p2 = xf(r.right, r.bottom);
                    return D2D1::RectF(std::min(p1.x, p2.x), std::min(p1.y, p2.y), std::max(p1.x, p2.x), std::max(p1.y, p2.y));
                };

                bool darkStage = (g_v.canvasBgMode == 3) || ((g_v.canvasBgMode == 0 || g_v.canvasBgMode == 1) && g_v.pal.isDark);
                D2D1_COLOR_F idleBd = darkStage ? FlyTheme::Hex(0xFFFFFF, 0.24f) : FlyTheme::Hex(0x000000, 0.20f);

                D2D1_MATRIX_3X2_F oldXform;
                rt->GetTransform(&oldXform);
                rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                if (zFactor != 1.0f || g_v.panX != 0.0 || g_v.panY != 0.0) {
                    rt->SetTransform(D2D1::Matrix3x2F::Scale(zFactor, zFactor, stageCtr) *
                                     D2D1::Matrix3x2F::Translation(static_cast<float>(g_v.panX), static_cast<float>(g_v.panY)) *
                                     oldXform);
                }

                if (g_v.spreadMode == 2) {
                    // Paired dual-page spread: (1-2), (3-4), (5-6)... Selecting page 2 keeps page 1 in place!
                    g_v.spreadScrollY = 0.0f;
                    g_v.spreadMaxScrollY = 0.0f;
                    int pairStart = (activeIdx / 2) * 2;
                    int count = std::min(2, totalPages - pairStart);
                    int cols = (count <= 1) ? 1 : (isLandscape ? 1 : 2);
                    int rows = (count + cols - 1) / cols;
                    float cellW = std::max(40.0f, (stageW - pad * 2.0f - gap * (cols - 1)) / static_cast<float>(cols));
                    float cellH = std::max(40.0f, (stageH - pad * 2.0f - gap * (rows - 1)) / static_cast<float>(rows));
                    g_v.spreadFirstVisible = pairStart;
                    g_v.spreadLastVisible = pairStart + count - 1;
                    g_v.spreadPendingScrollToSel = false;

                    for (int s = 0; s < count; ++s) {
                        int pi = pairStart + s;
                        auto &card = g_v.pdfCards[static_cast<size_t>(pi)];
                        if (!card.d2dBmp && card.hThumb) {
                            card.d2dBmp = CreateD2DBitmapFromHBitmap(rt, card.hThumb, card.hasAlpha != FALSE);
                            if (card.d2dBmp) { DeleteObject(card.hThumb); card.hThumb = nullptr; }
                        }
                        ID2D1Bitmap *bmp = (pi == activeIdx && g_v.current->d2dBmp) ? g_v.current->d2dBmp : card.d2dBmp;
                        int r = s / cols, c = s % cols;
                        float x = rcStage.left + pad + c * (cellW + gap);
                        float y = rcStage.top + pad + r * (cellH + gap);
                        bool showFocus = (g_v.spreadFocusVisible && pi == activeIdx);
                        if (bmp) {
                            D2D1_SIZE_F bsz = bmp->GetSize();
                            if (bsz.width > 0 && bsz.height > 0) {
                                int rot = ((card.rotateDeg % 360) + 360) % 360;
                                bool swap = (rot == 90 || rot == 270);
                                float effW = swap ? bsz.height : bsz.width;
                                float effH = swap ? bsz.width  : bsz.height;
                                float sc = std::min(cellW / effW, cellH / effH);
                                float dw = std::max(1.0f, bsz.width * sc);
                                float dh = std::max(1.0f, bsz.height * sc);
                                float hitW = swap ? dh : dw;
                                float hitH = swap ? dw : dh;
                                float cx = x + cellW * 0.5f, cy = y + cellH * 0.5f;
                                D2D1_RECT_F dst = D2D1::RectF(cx - dw * 0.5f, cy - dh * 0.5f, cx + dw * 0.5f, cy + dh * 0.5f);
                                D2D1_RECT_F hitDst = D2D1::RectF(cx - hitW * 0.5f, cy - hitH * 0.5f, cx + hitW * 0.5f, cy + hitH * 0.5f);
                                D2D1_MATRIX_3X2_F preRot;
                                if (rot != 0) {
                                    rt->GetTransform(&preRot);
                                    rt->SetTransform(D2D1::Matrix3x2F::Rotation(static_cast<float>(rot), D2D1::Point2F(cx, cy)) * preRot);
                                }
                                DrawArtworkBackingD2D(rt, br, dst, card.hasAlpha != FALSE, curIsPdf, 8.0f);
                                rt->DrawBitmap(bmp, dst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                                StrokeRoundRect(rt, br, dst, 1.5f, showFocus ? g_v.pal.accent : idleBd,
                                                (showFocus ? 2.0f : 1.0f) / std::max(1.0f, zFactor));
                                if (rot != 0) rt->SetTransform(preRot);
                                wchar_t pnum[32] = {};
                                _snwprintf(pnum, 31, L"%d", pi + 1);
                                D2D1_RECT_F badge = D2D1::RectF(hitDst.left + 6.0f, hitDst.top + 6.0f, hitDst.left + 26.0f, hitDst.top + 24.0f);
                                FillRoundRect(rt, br, badge, 5.0f, showFocus ? g_v.pal.accent : FlyTheme::Hex(0x000000, 0.52f));
                                DrawTextBox(rt, br, g_v.tfSmall, pnum, badge, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
                                g_v.spreadHits.push_back({pi, transformRect(hitDst)});
                            }
                        }
                    }
                } else {
                    // Multi-page viewport-adaptive continuous flow starting from page 1 (never drops page 1!)
                    int cols = 2;
                    if (isUltraWide) cols = 1;
                    else if (isLandscape) cols = (stageW >= 920.0f && totalPages >= 2) ? 2 : 1;
                    else cols = std::max(2, std::min(4, static_cast<int>((stageW - pad * 2.0f + gap) / 300.0f)));
                    cols = std::max(1, std::min(cols, totalPages));
                    int rows = (totalPages + cols - 1) / cols;

                    float cellW = std::max(40.0f, (stageW - pad * 2.0f - gap * (cols - 1)) / static_cast<float>(cols));
                    float naturalH = std::max(96.0f, std::min(stageH * 0.54f, cellW / std::max(0.25f, aspect)));
                    float availH = std::max(80.0f, stageH - pad * 2.0f - gap * std::max(0, rows - 1));
                    // If all pages fit cleanly on screen (e.g. 2-4 pages), fit them all inside the current window!
                    float cellH = naturalH;
                    if (rows <= 4 && (availH / static_cast<float>(rows)) >= 96.0f && rows * naturalH > availH) {
                        cellH = availH / static_cast<float>(rows);
                    }
                    float contentH = pad * 2.0f + rows * cellH + std::max(0, rows - 1) * gap;
                    g_v.spreadMaxScrollY = std::max(0.0f, contentH - stageH);
                    g_v.spreadScrollY = std::max(0.0f, std::min(g_v.spreadMaxScrollY, g_v.spreadScrollY));

                    if (g_v.spreadPendingScrollToSel) {
                        g_v.spreadPendingScrollToSel = false;
                        int selRow = activeIdx / cols;
                        float rowTop = pad + selRow * (cellH + gap);
                        float rowBot = rowTop + cellH;
                        // ONLY scroll if the selected page is outside the currently visible viewport!
                        if (rowTop < g_v.spreadScrollY + 4.0f) {
                            g_v.spreadScrollY = std::max(0.0f, rowTop - pad);
                        } else if (rowBot > g_v.spreadScrollY + stageH - 4.0f) {
                            g_v.spreadScrollY = std::min(g_v.spreadMaxScrollY, rowBot - stageH + pad);
                        }
                    }

                    float topOffset = (g_v.spreadMaxScrollY <= 0.5f) ? std::max(0.0f, (stageH - contentH) * 0.5f) : 0.0f;
                    int firstVis = totalPages, lastVis = -1;

                    for (int pi = 0; pi < totalPages; ++pi) {
                        int r = pi / cols, c = pi % cols;
                        float x = rcStage.left + pad + c * (cellW + gap);
                        float y = rcStage.top + topOffset + pad + r * (cellH + gap) - g_v.spreadScrollY;
                        if (y + cellH < rcStage.top - 40.0f || y > rcStage.bottom + 40.0f) continue;
                        if (pi < firstVis) firstVis = pi;
                        if (pi > lastVis) lastVis = pi;

                        auto &card = g_v.pdfCards[static_cast<size_t>(pi)];
                        if (!card.d2dBmp && card.hThumb) {
                            card.d2dBmp = CreateD2DBitmapFromHBitmap(rt, card.hThumb, card.hasAlpha != FALSE);
                            if (card.d2dBmp) { DeleteObject(card.hThumb); card.hThumb = nullptr; }
                        }
                        ID2D1Bitmap *bmp = (pi == activeIdx && g_v.current->d2dBmp) ? g_v.current->d2dBmp : card.d2dBmp;
                        bool showFocus = (g_v.spreadFocusVisible && pi == activeIdx);
                        if (bmp) {
                            D2D1_SIZE_F bsz = bmp->GetSize();
                            if (bsz.width > 0 && bsz.height > 0) {
                                int rot = ((card.rotateDeg % 360) + 360) % 360;
                                bool swap = (rot == 90 || rot == 270);
                                float effW = swap ? bsz.height : bsz.width;
                                float effH = swap ? bsz.width  : bsz.height;
                                float sc = std::min(cellW / effW, cellH / effH);
                                float dw = std::max(1.0f, bsz.width * sc);
                                float dh = std::max(1.0f, bsz.height * sc);
                                float hitW = swap ? dh : dw;
                                float hitH = swap ? dw : dh;
                                float cx = x + cellW * 0.5f, cy = y + cellH * 0.5f;
                                D2D1_RECT_F dst = D2D1::RectF(cx - dw * 0.5f, cy - dh * 0.5f, cx + dw * 0.5f, cy + dh * 0.5f);
                                D2D1_RECT_F hitDst = D2D1::RectF(cx - hitW * 0.5f, cy - hitH * 0.5f, cx + hitW * 0.5f, cy + hitH * 0.5f);
                                D2D1_MATRIX_3X2_F preRot;
                                if (rot != 0) {
                                    rt->GetTransform(&preRot);
                                    rt->SetTransform(D2D1::Matrix3x2F::Rotation(static_cast<float>(rot), D2D1::Point2F(cx, cy)) * preRot);
                                }
                                DrawArtworkBackingD2D(rt, br, dst, card.hasAlpha != FALSE, curIsPdf, 8.0f);
                                rt->DrawBitmap(bmp, dst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                                StrokeRoundRect(rt, br, dst, 1.5f, showFocus ? g_v.pal.accent : idleBd,
                                                (showFocus ? 2.0f : 1.0f) / std::max(1.0f, zFactor));
                                if (rot != 0) rt->SetTransform(preRot);
                                wchar_t pnum[32] = {};
                                _snwprintf(pnum, 31, L"%d", pi + 1);
                                D2D1_RECT_F badge = D2D1::RectF(hitDst.left + 6.0f, hitDst.top + 6.0f, hitDst.left + 26.0f, hitDst.top + 24.0f);
                                FillRoundRect(rt, br, badge, 5.0f, showFocus ? g_v.pal.accent : FlyTheme::Hex(0x000000, 0.52f));
                                DrawTextBox(rt, br, g_v.tfSmall, pnum, badge, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
                                g_v.spreadHits.push_back({pi, transformRect(hitDst)});
                            }
                        }
                    }
                    if (firstVis <= lastVis) {
                        g_v.spreadFirstVisible = firstVis;
                        g_v.spreadLastVisible = lastVis;
                    }
                }
                EnsureSpreadPagesHighRes(hwnd);
                rt->SetTransform(oldXform);
                rt->PopAxisAlignedClip();
                g_v.lastArtRectDip = {};
            } else if (g_v.current->d2dBmp) {
                double z = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
                g_v.zoom = z;
                double bw = g_v.current->visual.renderedWidth;
                double bh = g_v.current->visual.renderedHeight;
                double drawW = std::max(1.0, bw * z);
                double drawH = std::max(1.0, bh * z);
                double cx = (rcStage.left + rcStage.right) * 0.5 + g_v.panX;
                double cy = (rcStage.top + rcStage.bottom) * 0.5 + g_v.panY;
                double artL = cx - drawW * 0.5, artT = cy - drawH * 0.5;
                double artR = artL + drawW,     artB = artT + drawH;

                int effRot = GetEffectiveViewRotateDeg();
                double effBoxW = (effRot == 90 || effRot == 270) ? drawH : drawW;
                double effBoxH = (effRot == 90 || effRot == 270) ? drawW : drawH;
                g_v.lastArtRectDip = D2D1::RectF(
                    static_cast<float>(cx - effBoxW * 0.5), static_cast<float>(cy - effBoxH * 0.5),
                    static_cast<float>(cx + effBoxW * 0.5), static_cast<float>(cy + effBoxH * 0.5));
                bool hasTransform = (effRot != 0 || g_v.viewFlipH || g_v.viewFlipV);
                bool isVec = IsLosslessVectorExt(LowerExt(g_v.current->filePath));
                D2D1_BITMAP_INTERPOLATION_MODE interp = (!isVec && z >= 4.0)
                    ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                    : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;

                if (!hasTransform) {
                    // VIEWPORT SOURCE-RECT CROPPING (eliminates ultra-high zoom coordinate overflow & black screen!)
                    double visL = std::max<double>(artL, rcStage.left);
                    double visT = std::max<double>(artT, rcStage.top);
                    double visR = std::min<double>(artR, rcStage.right);
                    double visB = std::min<double>(artB, rcStage.bottom);

                    if (visR > visL && visB > visT) {
                        D2D1_RECT_F rcVisDst = D2D1::RectF(static_cast<float>(visL), static_cast<float>(visT),
                                                           static_cast<float>(visR), static_cast<float>(visB));
                        D2D1_RECT_F rcVisSrc = D2D1::RectF(
                            static_cast<float>(std::max(0.0, (visL - artL) / drawW * bw)),
                            static_cast<float>(std::max(0.0, (visT - artT) / drawH * bh)),
                            static_cast<float>(std::min(bw,  (visR - artL) / drawW * bw)),
                            static_cast<float>(std::min(bh,  (visB - artT) / drawH * bh)));

                        rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                        DrawArtworkBackingD2D(rt, br, rcVisDst, g_v.current->visual.hasTransparency != FALSE, curIsPdf, 10.0f);
                        if (artL >= rcStage.left - 2 && artR <= rcStage.right + 2 &&
                                   artT >= rcStage.top - 2  && artB <= rcStage.bottom + 2) {
                            br->SetColor(g_v.pal.viewerBorder);
                            rt->DrawRectangle(D2D1::RectF(static_cast<float>(artL) - 0.5f, static_cast<float>(artT) - 0.5f,
                                                          static_cast<float>(artR) + 0.5f, static_cast<float>(artB) + 0.5f), br, 1.0f);
                        }

                        bool hasVectorTile = (g_v.vectorTileBmp && g_v.vtPageIndex == g_v.currentPage &&
                                              g_v.vtNormW > 0.0f && g_v.vtNormH > 0.0f);
                        bool tileCoversVis = false;
                        double vtL = 0, vtT = 0, vtR = 0, vtB = 0, clL = 0, clT = 0, clR = 0, clB = 0;
                        if (hasVectorTile) {
                            vtL = artL + g_v.vtNormX * drawW;
                            vtT = artT + g_v.vtNormY * drawH;
                            vtR = vtL  + g_v.vtNormW * drawW;
                            vtB = vtT  + g_v.vtNormH * drawH;
                            clL = std::max<double>(vtL, rcStage.left);
                            clT = std::max<double>(vtT, rcStage.top);
                            clR = std::min<double>(vtR, rcStage.right);
                            clB = std::min<double>(vtB, rcStage.bottom);
                            tileCoversVis = (clR > clL && clB > clT &&
                                             clL <= visL + 1.5 && clT <= visT + 1.5 &&
                                             clR >= visR - 1.5 && clB >= visB - 1.5);
                        }

                        if (!tileCoversVis) {
                            rt->DrawBitmap(g_v.current->d2dBmp, rcVisDst, 1.0f, interp, rcVisSrc);
                        }

                        // Overlay razor-sharp Lossless Vector Viewport Tile (.ai / .pdf / .svg / .dxf) if ready!
                        if (hasVectorTile && clR > clL && clB > clT) {
                            D2D1_SIZE_F vsz = g_v.vectorTileBmp->GetSize();
                            D2D1_RECT_F dstV = D2D1::RectF(static_cast<float>(clL), static_cast<float>(clT),
                                                           static_cast<float>(clR), static_cast<float>(clB));
                            D2D1_RECT_F srcV = D2D1::RectF(
                                static_cast<float>((clL - vtL) / (vtR - vtL) * vsz.width),
                                static_cast<float>((clT - vtT) / (vtB - vtT) * vsz.height),
                                static_cast<float>((clR - vtL) / (vtR - vtL) * vsz.width),
                                static_cast<float>((clB - vtT) / (vtB - vtT) * vsz.height));
                            rt->DrawBitmap(g_v.vectorTileBmp, dstV, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, srcV);
                        }
                        rt->PopAxisAlignedClip();
                    }
                } else {
                    // Instant 0 ms GPU Rotate & Flip transform (with viewport-safe crop in local space!)
                    rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                    D2D1_MATRIX_3X2_F oldTf;
                    rt->GetTransform(&oldTf);
                    D2D1_POINT_2F center = D2D1::Point2F(static_cast<float>(cx), static_cast<float>(cy));
                    float sx = g_v.viewFlipH ? -1.0f : 1.0f;
                    float sy = g_v.viewFlipV ? -1.0f : 1.0f;
                    D2D1_MATRIX_3X2_F xf = D2D1::Matrix3x2F::Scale(sx, sy, center) *
                                           D2D1::Matrix3x2F::Rotation(static_cast<float>(effRot), center);
                    rt->SetTransform(xf * oldTf);

                    // Compute stage bounding radius so even at ultra-high zoom, drawn rect stays safely within GPU bounds
                    double stageDiag = hypot(rcStage.right - rcStage.left, rcStage.bottom - rcStage.top) + 64.0;
                    double lL = std::max<double>(artL, cx - stageDiag);
                    double lT = std::max<double>(artT, cy - stageDiag);
                    double lR = std::min<double>(artR, cx + stageDiag);
                    double lB = std::min<double>(artB, cy + stageDiag);
                    if (lR > lL && lB > lT) {
                        D2D1_RECT_F rDst = D2D1::RectF(static_cast<float>(lL), static_cast<float>(lT),
                                                       static_cast<float>(lR), static_cast<float>(lB));
                        D2D1_RECT_F rSrc = D2D1::RectF(
                            static_cast<float>(std::max(0.0, (lL - artL) / drawW * bw)),
                            static_cast<float>(std::max(0.0, (lT - artT) / drawH * bh)),
                            static_cast<float>(std::min(bw,  (lR - artL) / drawW * bw)),
                            static_cast<float>(std::min(bh,  (lB - artT) / drawH * bh)));
                        DrawArtworkBackingD2D(rt, br, rDst, g_v.current->visual.hasTransparency != FALSE, curIsPdf, 10.0f);
                        rt->DrawBitmap(g_v.current->d2dBmp, rDst, 1.0f, interp, rSrc);
                    }
                    rt->SetTransform(oldTf);
                    rt->PopAxisAlignedClip();
                }
                g_v.lastArtL = artL; g_v.lastArtT = artT; g_v.lastArtR = artR; g_v.lastArtB = artB;
                if (g_v.cropDragging) {
                    float x0 = std::min(g_v.cropStartX, g_v.cropCurX);
                    float y0 = std::min(g_v.cropStartY, g_v.cropCurY);
                    float x1 = std::max(g_v.cropStartX, g_v.cropCurX);
                    float y1 = std::max(g_v.cropStartY, g_v.cropCurY);
                    D2D1_RECT_F cr = D2D1::RectF(x0, y0, x1, y1);
                    br->SetColor(FlyTheme::Hex(0x38BDF8, 0.16f));
                    rt->FillRectangle(cr, br);
                    br->SetColor(FlyTheme::Hex(0x38BDF8, 0.95f));
                    rt->DrawRectangle(cr, br, 1.8f);
                }
                if (g_v.measureMode && g_v.measureHasA && (g_v.lastArtR - g_v.lastArtL > 1.0) && (g_v.lastArtB - g_v.lastArtT > 1.0)) {
                    double aw = g_v.lastArtR - g_v.lastArtL;
                    double ah = g_v.lastArtB - g_v.lastArtT;
                    float ax = static_cast<float>(g_v.lastArtL + g_v.measureAxNorm * aw);
                    float ay = static_cast<float>(g_v.lastArtT + g_v.measureAyNorm * ah);
                    float bx = g_v.measureHasB ? static_cast<float>(g_v.lastArtL + g_v.measureBxNorm * aw) : g_v.mouseDipX;
                    float by = g_v.measureHasB ? static_cast<float>(g_v.lastArtT + g_v.measureByNorm * ah) : g_v.mouseDipY;
                    double nbx = g_v.measureHasB ? g_v.measureBxNorm : ((bx - g_v.lastArtL) / aw);
                    double nby = g_v.measureHasB ? g_v.measureByNorm : ((by - g_v.lastArtT) / ah);

                    br->SetColor(FlyTheme::Hex(0x22D3EE, 0.95f));
                    rt->DrawLine(D2D1::Point2F(ax, ay), D2D1::Point2F(bx, by), br, 2.0f);
                    auto drawPin = [&](float px, float py) {
                        br->SetColor(FlyTheme::Hex(0x0F172A, 0.95f));
                        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 5.0f, 5.0f), br);
                        br->SetColor(FlyTheme::Hex(0x22D3EE, 1.0f));
                        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 5.0f, 5.0f), br, 1.8f);
                    };
                    drawPin(ax, ay);
                    drawPin(bx, by);

                    if (g_v.dxfInfoValid && (g_v.dxfWorldR - g_v.dxfWorldL > 1e-9)) {
                        double wx = (nbx - g_v.measureAxNorm) * (g_v.dxfWorldR - g_v.dxfWorldL);
                        double wy = -(nby - g_v.measureAyNorm) * (g_v.dxfWorldT - g_v.dxfWorldB);
                        double dist = sqrt(wx * wx + wy * wy);
                        double ang = atan2(wy, wx) * 180.0 / 3.14159265358979323846;
                        const wchar_t *unit = L"单位";
                        switch (g_v.dxfInsUnits) {
                            case 1: unit = L"in"; break;
                            case 2: unit = L"ft"; break;
                            case 4: unit = L"mm"; break;
                            case 5: unit = L"cm"; break;
                            case 6: unit = L"m"; break;
                            default: unit = L"单位"; break;
                        }
                        wchar_t mBuf[160] = {};
                        _snwprintf(mBuf, 159, L"%.2f %ls  (ΔX %.2f, ΔY %.2f, %.1f°)", dist, unit, wx, wy, ang);
                        float mx = (ax + bx) * 0.5f;
                        float my = (ay + by) * 0.5f - 22.0f;
                        float pw = static_cast<float>(wcslen(mBuf)) * 7.2f + 22.0f;
                        pw = std::max(140.0f, std::min(380.0f, pw));
                        D2D1_RECT_F pill = D2D1::RectF(mx - pw * 0.5f, my - 13.0f, mx + pw * 0.5f, my + 13.0f);
                        if (pill.left < 8.0f) { float s = 8.0f - pill.left; pill.left += s; pill.right += s; }
                        if (pill.right > W - 8.0f) { float s = pill.right - (W - 8.0f); pill.left -= s; pill.right -= s; }
                        if (pill.top < 50.0f) { float s = 50.0f - pill.top; pill.top += s; pill.bottom += s; }
                        FillRoundRect(rt, br, pill, 7.0f, FlyTheme::Hex(0x0F172A, 0.90f));
                        StrokeRoundRect(rt, br, pill, 7.0f, FlyTheme::Hex(0x22D3EE, 0.85f), 1.2f);
                        DrawTextBox(rt, br, g_v.tfSmall, mBuf, pill, FlyTheme::Hex(0xE0F2FE), DWRITE_TEXT_ALIGNMENT_CENTER);
                    }
                }
            }
        } else if (g_v.current->kind == PreviewContentKind::Text) {
            rt->PushAxisAlignedClip(rcStage, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            D2D1_RECT_F rcTxt = D2D1::RectF(24.0f, rcStage.top + 16.0f - g_v.textScrollY, W - 24.0f, rcStage.bottom + 8000.0f);
            br->SetColor(g_v.pal.viewerText);
            rt->DrawText(g_v.current->textContent.c_str(), static_cast<UINT32>(g_v.current->textContent.size()),
                         g_v.tfMono, rcTxt, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
            rt->PopAxisAlignedClip();
        } else if (g_v.current->kind == PreviewContentKind::InfoCard) {
            float cardW = std::min(W - 80.0f, 460.0f), cardH = 210.0f;
            float cx = (W - cardW) * 0.5f, cy = rcStage.top + ((rcStage.bottom - rcStage.top) - cardH) * 0.5f;
            D2D1_RECT_F rcCard = D2D1::RectF(cx, cy, cx + cardW, cy + cardH);
            FillRoundRect(rt, br, rcCard, 14.0f, g_v.pal.viewerChrome);
            StrokeRoundRect(rt, br, rcCard, 14.0f, g_v.pal.viewerBorder, 1.0f);
            if (!g_v.current->d2dIcon && g_v.current->hShellIcon) g_v.current->d2dIcon = CreateD2DBitmapFromHIcon(rt, g_v.current->hShellIcon, 56);
            if (g_v.current->d2dIcon) rt->DrawBitmap(g_v.current->d2dIcon, D2D1::RectF((W - 56.0f) * 0.5f, cy + 22.0f, (W + 56.0f) * 0.5f, cy + 78.0f));
            DrawTextBox(rt, br, g_v.tfLarge, FileNameOf(g_v.current->filePath), D2D1::RectF(cx + 20.0f, cy + 88.0f, cx + cardW - 20.0f, cy + 116.0f), g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
            wchar_t meta[256] = {};
            _snwprintf(meta, 255, L"%ls  ·  %ls  ·  %ls", g_v.current->typeDesc.empty() ? L"文件" : g_v.current->typeDesc.c_str(), FormatFileSizeW(g_v.current->fileSizeBytes).c_str(), g_v.current->modifiedTime.c_str());
            DrawTextBox(rt, br, g_v.tfBody, meta, D2D1::RectF(cx + 20.0f, cy + 122.0f, cx + cardW - 20.0f, cy + 146.0f), g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
            DrawTextBox(rt, br, g_v.tfSmall, L"按 Enter 用默认程序打开   ·   按 Space / Esc 关闭", D2D1::RectF(cx + 20.0f, cy + 160.0f, cx + cardW - 20.0f, cy + 186.0f), g_v.pal.accent, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else if (g_v.current->kind == PreviewContentKind::Loading) {
            DrawTextBox(rt, br, g_v.tfBody, L"正在加载高清原图…", rcStage, g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            DrawTextBox(rt, br, g_v.tfBody, g_v.current->errText, rcStage, g_v.pal.red, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    // 2. Auto-Hiding Larger Translucent Prev/Next Chevrons (positioned inward away from sidebar collapse tab!)
    g_v.rcBtnPrevFile = {};
    g_v.rcBtnNextFile = {};
    bool canStepChev = (g_v.current && g_v.current->kind != PreviewContentKind::FolderGrid &&
                        (g_v.ctx.siblings.size() > 1 ||
                         (g_v.current->kind == PreviewContentKind::Visual && (g_v.pdfCards.size() > 1 || g_v.current->visual.pageCount > 1))));
    if (canStepChev) {
        float stageW = std::max(1.0f, rcStage.right - rcStage.left);
        float btnSz = 48.0f, midY = (rcStage.top + rcStage.bottom) * 0.5f;
        float leftInset  = std::max(32.0f, std::min(88.0f, stageW * 0.085f));
        float rightInset = std::max(54.0f, std::min(104.0f, stageW * 0.095f));
        auto drawArrow = [&](D2D1_RECT_F r, const wchar_t *sym, bool hov) {
            D2D1_COLOR_F bg = hov ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg;
            bg.a = hov ? 0.82f : 0.42f;
            D2D1_COLOR_F bd = g_v.pal.viewerBorder;
            bd.a = hov ? 0.68f : 0.36f;
            D2D1_COLOR_F tc = hov ? g_v.pal.viewerText : g_v.pal.viewerSubText;
            tc.a = hov ? 0.96f : 0.76f;
            FillRoundRect(rt, br, r, btnSz * 0.5f, bg);
            StrokeRoundRect(rt, br, r, btnSz * 0.5f, bd, 1.0f);
            D2D1_RECT_F rTxt = D2D1::RectF(r.left, r.top - 2.0f, r.right, r.bottom);
            DrawTextBox(rt, br, g_v.tfChevron ? g_v.tfChevron : g_v.tfLarge, sym, rTxt, tc, DWRITE_TEXT_ALIGNMENT_CENTER);
        };
        if (g_v.chevLeftVis) {
            float x0 = rcStage.left + leftInset;
            g_v.rcBtnPrevFile = D2D1::RectF(x0, midY - btnSz * 0.5f, x0 + btnSz, midY + btnSz * 0.5f);
            drawArrow(g_v.rcBtnPrevFile, L"‹", g_v.hoverBtn == 7);
        }
        if (g_v.chevRightVis) {
            float x1 = rcStage.right - rightInset;
            g_v.rcBtnNextFile = D2D1::RectF(x1 - btnSz, midY - btnSz * 0.5f, x1, midY + btnSz * 0.5f);
            drawArrow(g_v.rcBtnNextFile, L"›", g_v.hoverBtn == 8);
        }
    }

    // 2.5 Collapsible Right Page Sidebar (Acrobat-style, for multi-page PDF / AI / CDR!)
    PaintRightSidebarD2D(rt, br, W, hdrH, H, hudH);

    // 3. Top Header Bar (44 DIPs)
    br->SetColor(g_v.pal.viewerChrome);
    rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, hdrH), br);
    br->SetColor(g_v.pal.viewerBorder);
    rt->FillRectangle(D2D1::RectF(0.0f, hdrH - 1.0f, W, hdrH), br);

    if (g_v.upgradingToHd) {
        float segW = std::max(120.0f, W * 0.30f);
        float span = W + segW;
        float posX = fmodf(static_cast<float>(g_v.shimmerPhase) * 14.0f, span) - segW;
        D2D1_RECT_F rcProg = D2D1::RectF(std::max(0.0f, posX), hdrH - 2.0f, std::min(W, posX + segW), hdrH);
        if (rcProg.right > rcProg.left) { br->SetColor(g_v.pal.accent); rt->FillRectangle(rcProg, br); }
    }

    float lx = 14.0f;
    g_v.rcBtnBack = {};
    bool inPdfOrg = (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer);
    if (!g_v.backStack.empty() || inPdfOrg) {
        g_v.rcBtnBack = D2D1::RectF(lx, 9.0f, lx + (inPdfOrg ? 68.0f : 60.0f), hdrH - 9.0f);
        FillRoundRect(rt, br, g_v.rcBtnBack, 7.0f, (g_v.hoverBtn == 9) ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg);
        StrokeRoundRect(rt, br, g_v.rcBtnBack, 7.0f, g_v.pal.viewerBorder, 1.0f);
        DrawTextBox(rt, br, g_v.tfSmall, inPdfOrg ? L"← 返回单页" : L"← 返回", g_v.rcBtnBack, g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        lx = g_v.rcBtnBack.right + 8.0f;
    }

    std::wstring badgeLbl = (g_v.current && g_v.current->visual.formatLabel[0]) ? g_v.current->visual.formatLabel : L"FILE";
    float pillW = std::max(40.0f, static_cast<float>(badgeLbl.size()) * 9.5f + 16.0f);
    D2D1_RECT_F rcBadge = D2D1::RectF(lx, 11.0f, lx + pillW, hdrH - 11.0f);
    D2D1_COLOR_F badgeCol = BadgeColorD2D(badgeLbl);
    if (inPdfOrg && g_v.current) {
        std::wstring ext = LowerExt(g_v.current->filePath);
        badgeCol = (ext == L".ai") ? FlyTheme::Hex(0xF58210) : ((ext == L".pdf") ? FlyTheme::Hex(0xDC2E2E) : g_v.pal.accent);
    }
    FillRoundRect(rt, br, rcBadge, 6.0f, badgeCol);
    DrawTextBox(rt, br, g_v.tfSmall, badgeLbl, rcBadge, FlyTheme::Hex(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);

    // Top-right action pills (clean, intuitive, includes direct "设置" button!)
    float rx = W - 10.0f;
    auto placeTopBtn = [&](D2D1_RECT_F &outRc, float wDip, const wchar_t *txt, int id, bool isClose, bool isAccent = false) {
        outRc = D2D1::RectF(rx - wDip, 9.0f, rx, hdrH - 9.0f);
        rx = outRc.left - 6.0f;
        bool hov = (g_v.hoverBtn == id);
        D2D1_COLOR_F bg = isClose  ? (hov ? FlyTheme::Hex(0xDC3535) : g_v.pal.viewerBtnBg)
                        : isAccent ? (hov ? g_v.pal.primaryBtnHover : g_v.pal.accent)
                                   : (hov ? g_v.pal.viewerBtnHover  : g_v.pal.viewerBtnBg);
        FillRoundRect(rt, br, outRc, 7.0f, bg);
        if (!isAccent) StrokeRoundRect(rt, br, outRc, 7.0f, g_v.pal.viewerBorder, 1.0f);
        D2D1_COLOR_F tc = (isAccent || (isClose && hov)) ? FlyTheme::Hex(0xFFFFFF) : g_v.pal.viewerText;
        DrawTextBox(rt, br, g_v.tfSmall, txt, outRc, tc, DWRITE_TEXT_ALIGNMENT_CENTER);
    };

    g_v.rcBtnPdfOrg = g_v.rcBtnPdfSaveAs = g_v.rcBtnPdfUndo = g_v.rcBtnPdfRedo = g_v.rcBtnPdfSelectAll = g_v.rcBtnPdfBatchRot = g_v.rcBtnPdfBatchDel = g_v.rcBtnPdfMerge = g_v.rcBtnAiToPdf = g_v.rcBtnExportImg = g_v.rcBtnCropExport = g_v.rcBtnLayers = g_v.rcBtnMeasure = g_v.rcBtnOpen = g_v.rcBtnFit = g_v.rcBtnMin = {};
    g_v.rcBtnViewAll = {};
    placeTopBtn(g_v.rcBtnClose, 30.0f, L"✕", 4, true);
    placeTopBtn(g_v.rcBtnMax,   30.0f, IsZoomed(hwnd) ? L"❐" : L"□", 3, false);
    placeTopBtn(g_v.rcBtnMin,   30.0f, L"—", 10, false);
    placeTopBtn(g_v.rcBtnSettings, 48.0f, L"设置", 11, false);

    if (inPdfOrg) {
        if (g_v.pdfCardsEditable) {
            placeTopBtn(g_v.rcBtnPdfSaveAs, 58.0f, L"另存为", 13, false, true);
            placeTopBtn(g_v.rcBtnPdfOrg,    68.0f, L"覆盖保存", 12, false);
            placeTopBtn(g_v.rcBtnPdfMerge,  74.0f, L"+ 合并PDF", 25, false);
            if (!g_v.pdfRedoStack.empty()) {
                placeTopBtn(g_v.rcBtnPdfRedo, 46.0f, L"重做", 27, false);
            }
            if (!g_v.pdfUndoStack.empty()) {
                placeTopBtn(g_v.rcBtnPdfUndo, 46.0f, L"撤销", 14, false);
            }
            if (!g_v.pdfSelectedUids.empty()) {
                PrunePdfSelectedUids();
            }
            if (!g_v.pdfSelectedUids.empty()) {
                wchar_t delLbl[32] = {};
                _snwprintf(delLbl, 31, L"删(%zu)", g_v.pdfSelectedUids.size());
                placeTopBtn(g_v.rcBtnPdfBatchDel, 58.0f, delLbl, 31, true);
                placeTopBtn(g_v.rcBtnPdfBatchRot, 48.0f, L"↻ 旋", 30, false);
                bool allSel = (g_v.pdfSelectedUids.size() >= g_v.pdfCards.size());
                placeTopBtn(g_v.rcBtnPdfSelectAll, allSel ? 58.0f : 46.0f, allSel ? L"全不选" : L"全选", 29, false);
            } else if (!g_v.pdfCards.empty()) {
                placeTopBtn(g_v.rcBtnPdfSelectAll, 46.0f, L"全选", 29, false);
            }
        } else if (!g_v.pdfOrgPath.empty() && LowerExt(g_v.pdfOrgPath) == L".ai") {
            placeTopBtn(g_v.rcBtnAiToPdf, 58.0f, L"转 PDF", 36, false, true);
        }
        placeTopBtn(g_v.rcBtnExportImg, 48.0f, L"导出", 37, false);
        placeTopBtn(g_v.rcBtnViewAll, 52.0f, L"单页", 15, false);
    } else if (g_v.current) {
        std::wstring ext = LowerExt(g_v.current->filePath);
        if (g_v.current->kind == PreviewContentKind::FolderGrid) {
            placeTopBtn(g_v.rcBtnOpen, 68.0f, L"打开目录", 2, false);
        } else if (!IsStandardRasterExt(ext)) {
            // Keep top bar ultra-clean for ordinary images (Locate/Open moved to Right-Click Menu!)
            placeTopBtn(g_v.rcBtnOpen, 64.0f, L"外部打开", 2, false);
        }
        if (g_v.current->kind == PreviewContentKind::Visual && ext == L".ai") {
            placeTopBtn(g_v.rcBtnAiToPdf, 58.0f, L"转 PDF", 36, false);
        }
        if (g_v.current->kind == PreviewContentKind::Visual) {
            placeTopBtn(g_v.rcBtnCropExport, 48.0f, g_v.cropSelectMode ? L"取消" : L"框选", 38, g_v.cropSelectMode);
            placeTopBtn(g_v.rcBtnExportImg, 48.0f, L"导出", 37, false);
            if (ext == L".dwg" || ext == L".dxf") {
                placeTopBtn(g_v.rcBtnMeasure, 48.0f, g_v.measureMode ? L"退出" : L"测量", 40, g_v.measureMode);
                placeTopBtn(g_v.rcBtnLayers,  48.0f, L"图层", 39, false);
            }
        }

        // Multi-page / Multi-artboard files (.pdf / .ai / .cdr / .tif / .gif): unified crisp "总览" toggle!
        int knownPages = std::max(static_cast<int>(g_v.pdfCards.size()),
                                  std::max(g_v.current->visual.pageCount, (ext == L".ai") ? g_v.aiKnownPageCount : 1));
        if (g_v.current->kind == PreviewContentKind::Visual && knownPages > 1) {
            placeTopBtn(g_v.rcBtnViewAll, 52.0f, L"总览", 15, false, ext == L".pdf" || ext == L".ai");
        }
        if (g_v.current->kind == PreviewContentKind::Visual) {
            placeTopBtn(g_v.rcBtnFit, 46.0f, g_v.fitMode ? L"1:1" : L"适应", 1, false);
        }
    }

    std::wstring displayPath = (!g_v.pdfOrgPath.empty() && !g_v.pdfCards.empty()) ? g_v.pdfOrgPath : (g_v.current ? g_v.current->filePath : L"");
    std::wstring titleName = !displayPath.empty() ? FileNameOf(displayPath) : L"FlyLook";
    if (g_v.pdfCardsEditable && g_v.pdfDirty) {
        titleName += L"  ·  未保存";
    } else if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
        if (g_v.vectorTileBmp && g_v.vtPageIndex == g_v.currentPage) titleName += L"  ·  矢量无损";
        else if (g_v.current->isFullNative1to1) titleName += L"  ·  1:1 原图精度";
    }
    DrawTextBox(rt, br, g_v.tfBold, titleName,
                D2D1::RectF(rcBadge.right + 10.0f, 0.0f, std::max(rcBadge.right + 60.0f, rx - 8.0f), hdrH),
                g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_LEADING);

    // 4. Bottom HUD Bar (36 DIPs)
    br->SetColor(g_v.pal.viewerChrome);
    rt->FillRectangle(D2D1::RectF(0.0f, H - hudH, W, H), br);
    br->SetColor(g_v.pal.viewerBorder);
    rt->FillRectangle(D2D1::RectF(0.0f, H - hudH, W, H - hudH + 1.0f), br);

    bool showToast = (!g_v.viewerToast.empty() && GetTickCount64() < g_v.viewerToastUntil);
    std::wstring leftInfo;
    if (showToast) {
        leftInfo = g_v.viewerToast;
    } else if (g_v.current) {
        auto appendSep = [&](const std::wstring &part) {
            if (part.empty()) return;
            if (!leftInfo.empty()) leftInfo += L"   ·   ";
            leftInfo += part;
        };
        if (inPdfOrg) {
            wchar_t tmp[180] = {};
            if (g_v.pdfCardsEditable) {
                _snwprintf(tmp, 179, L"共 %zu 页（原 %d 页） · 方向键挑选 · 拖入新PDF合并 · 拖拽调序 · 回车/双击进单页",
                           g_v.pdfCards.size(), g_v.pdfOrgOrigCount);
            } else {
                _snwprintf(tmp, 179, L"全部 %zu 个页面/画板总览 · 方向键挑选 · 回车/双击进入单页 · Ctrl+滚轮缩放卡片",
                           g_v.pdfCards.size());
            }
            leftInfo = tmp;
        } else if (g_v.current->kind == PreviewContentKind::FolderGrid) {
            wchar_t tmp[128] = {};
            _snwprintf(tmp, 127, L"共 %zu 个项目  ·  单击任意缩略图即可高清查看", g_v.folderItems.size());
            leftInfo = tmp;
        } else if (g_v.current->kind == PreviewContentKind::Visual) {
            const auto &v = g_v.current->visual;
            wchar_t tmp[128] = {};
            bool hasPhys = (v.pageWidthMm > 0.5f && v.pageHeightMm > 0.5f);
            int natPxW = (v.sourceWidth > 0) ? v.sourceWidth : v.renderedWidth;
            int natPxH = (v.sourceHeight > 0) ? v.sourceHeight : v.renderedHeight;
            int effUnit = (g_v.unitMode >= 0) ? g_v.unitMode : (hasPhys ? 0 : 3); // 0=mm, 1=cm, 2=m, 3=px

            auto formatDim = [&](double wMm, double hMm, int pxW, int pxH) -> std::wstring {
                wchar_t buf[128] = {};
                if (effUnit == 3) {
                    _snwprintf(buf, 127, L"%d × %d px ↻", pxW, pxH);
                } else if (effUnit == 1) {
                    std::wstring cmW = FormatExactDecimalW(wMm / 10.0, 2);
                    std::wstring cmH = FormatExactDecimalW(hMm / 10.0, 2);
                    _snwprintf(buf, 127, L"%ls × %ls cm ↻", cmW.c_str(), cmH.c_str());
                } else if (effUnit == 2) {
                    std::wstring mW = FormatExactDecimalW(wMm / 1000.0, 2);
                    std::wstring mH = FormatExactDecimalW(hMm / 1000.0, 2);
                    _snwprintf(buf, 127, L"%ls × %ls m ↻", mW.c_str(), mH.c_str());
                } else {
                    std::wstring mmW = FormatExactDecimalW(wMm, 0);
                    std::wstring mmH = FormatExactDecimalW(hMm, 0);
                    _snwprintf(buf, 127, L"%ls × %ls mm ↻", mmW.c_str(), mmH.c_str());
                }
                return buf;
            };

            if (hasPhys) {
                // Design / Document file: native unit (mm default), linked directly with print DPI (no redundant px after DPI)
                double wMm = static_cast<double>(v.pageWidthMm);
                double hMm = static_cast<double>(v.pageHeightMm);
                int linkedPxW = (v.sourceWidth > 0) ? v.sourceWidth : std::max(1, static_cast<int>(round(wMm / 25.4 * g_v.printDpiTarget)));
                int linkedPxH = (v.sourceHeight > 0) ? v.sourceHeight : std::max(1, static_cast<int>(round(hMm / 25.4 * g_v.printDpiTarget)));
                if (v.sourceWidth > 0) {
                    // Raster-backed design file (e.g. PSD): recalculates physical size with selected print DPI
                    wMm = static_cast<double>(v.sourceWidth) / static_cast<double>(g_v.printDpiTarget) * 25.4;
                    hMm = static_cast<double>(v.sourceHeight) / static_cast<double>(g_v.printDpiTarget) * 25.4;
                }
                appendSep(formatDim(wMm, hMm, linkedPxW, linkedPxH));
                _snwprintf(tmp, 127, L"%d DPI ↻", g_v.printDpiTarget);
                appendSep(tmp);
            } else if (natPxW > 0 && natPxH > 0) {
                // Standard image: defaults to px, cycles px -> mm -> cm -> m, linked with print DPI
                double calcWMm = static_cast<double>(natPxW) / static_cast<double>(g_v.printDpiTarget) * 25.4;
                double calcHMm = static_cast<double>(natPxH) / static_cast<double>(g_v.printDpiTarget) * 25.4;
                appendSep(formatDim(calcWMm, calcHMm, natPxW, natPxH));
                _snwprintf(tmp, 127, L"%d DPI ↻", g_v.printDpiTarget);
                appendSep(tmp);
            }
            if (v.colorInfo[0]) appendSep(v.colorInfo);
            if (g_v.current->fileSizeBytes > 0) appendSep(FormatFileSizeW(g_v.current->fileSizeBytes));
        } else if (!g_v.current->isDirectory && g_v.current->fileSizeBytes > 0) {
            appendSep(FormatFileSizeW(g_v.current->fileSizeBytes));
        }
    }

    g_v.rcBtnPrevPage = {};
    g_v.rcBtnNextPage = {};
    g_v.rcBtnRotL = g_v.rcBtnRotR = g_v.rcBtnFlipH = g_v.rcBtnFlipV = {};
    g_v.rcHudUnit = {};
    g_v.rcHudDpi = {};
    g_v.rcBtnBgMode = {};
    g_v.rcBtnSpreadMode = {};
    int pageCount = 1;
    int displayPageNum = 1;
    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
        if (!g_v.pdfCards.empty()) {
            pageCount = static_cast<int>(g_v.pdfCards.size());
            displayPageNum = std::max(1, std::min(pageCount, g_v.pdfSelectedCard + 1));
        } else {
            pageCount = std::max(1, g_v.current->visual.pageCount);
            displayPageNum = g_v.current->visual.currentPage + 1;
        }
    }
    float centerLeftLimit = W - 170.0f;

    auto drawHudTransformBtns = [&](float startX, float topY, float btnW, float btnH) {
        const float gap = 5.0f;
        g_v.rcBtnRotL  = D2D1::RectF(startX, topY, startX + btnW, topY + btnH); startX += btnW + gap;
        g_v.rcBtnRotR  = D2D1::RectF(startX, topY, startX + btnW, topY + btnH); startX += btnW + gap;
        g_v.rcBtnFlipH = D2D1::RectF(startX, topY, startX + btnW, topY + btnH); startX += btnW + gap;
        g_v.rcBtnFlipV = D2D1::RectF(startX, topY, startX + btnW, topY + btnH);
        auto drawT = [&](D2D1_RECT_F r, const wchar_t *sym, int id, bool active) {
            bool h = (g_v.hoverBtn == id);
            FillRoundRect(rt, br, r, 6.0f, active ? g_v.pal.accent : (h ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg));
            if (!active) StrokeRoundRect(rt, br, r, 6.0f, h ? g_v.pal.accent : g_v.pal.viewerBorder, 1.0f);
            DrawTextBox(rt, br, g_v.tfBody, sym, r, active ? FlyTheme::Hex(0xFFFFFF) : g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        };
        drawT(g_v.rcBtnRotL,  L"↺", 18, false);
        drawT(g_v.rcBtnRotR,  L"↻", 19, false);
        drawT(g_v.rcBtnFlipH, L"⇄", 20, g_v.viewFlipH);
        drawT(g_v.rcBtnFlipV, L"⇅", 21, g_v.viewFlipV);
    };

    if (pageCount > 1 && !showToast) {
        float midX = W * 0.5f + 24.0f, btnW = 26.0f, btnH = 22.0f;
        float topY = H - hudH + (hudH - btnH) * 0.5f;
        wchar_t pgTxt[64] = {};
        _snwprintf(pgTxt, 63, L"第 %d / %d 页", displayPageNum, pageCount);
        float txtW = 82.0f;
        g_v.rcBtnPrevPage = D2D1::RectF(midX - txtW * 0.5f - btnW - 4.0f, topY, midX - txtW * 0.5f - 4.0f, topY + btnH);
        g_v.rcBtnNextPage = D2D1::RectF(midX + txtW * 0.5f + 4.0f, topY, midX + txtW * 0.5f + btnW + 4.0f, topY + btnH);
        centerLeftLimit = g_v.rcBtnPrevPage.left - 10.0f;

        FillRoundRect(rt, br, g_v.rcBtnPrevPage, 6.0f, (g_v.hoverBtn == 5) ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg);
        FillRoundRect(rt, br, g_v.rcBtnNextPage, 6.0f, (g_v.hoverBtn == 6) ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg);
        DrawTextBox(rt, br, g_v.tfSmall, L"◀", g_v.rcBtnPrevPage, g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextBox(rt, br, g_v.tfSmall, L"▶", g_v.rcBtnNextPage, g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextBox(rt, br, g_v.tfSmall, pgTxt, D2D1::RectF(g_v.rcBtnPrevPage.right, H - hudH, g_v.rcBtnNextPage.left, H), g_v.pal.viewerText, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (W >= 820.0f) {
            DrawTextBox(rt, br, g_v.tfSmall, L"Shift+滚轮翻页", D2D1::RectF(g_v.rcBtnNextPage.right + 8.0f, H - hudH, W - 155.0f, H), g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    } else if (g_v.current && g_v.current->kind == PreviewContentKind::Visual && !showToast && W >= 560.0f) {
        // Center bottom HUD bar: Rotate Left, Rotate Right, Flip Horizontal, Flip Vertical!
        float btnW = 28.0f, btnH = 22.0f, gap = 5.0f;
        float grpW = btnW * 4.0f + gap * 3.0f;
        float startX = W * 0.5f - grpW * 0.5f + 20.0f;
        if (startX + grpW > W - 150.0f) startX = W - 150.0f - grpW;
        float topY = H - hudH + (hudH - btnH) * 0.5f;
        centerLeftLimit = startX - 10.0f;
        drawHudTransformBtns(startX, topY, btnW, btnH);
    }

    float leftEndX = std::max(180.0f, showToast ? (W - 14.0f) : centerLeftLimit);
    DrawTextBox(rt, br, g_v.tfSmall, leftInfo,
                D2D1::RectF(14.0f, H - hudH, leftEndX, H),
                showToast ? g_v.pal.accent : g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_LEADING);
    if (!showToast && g_v.current && g_v.current->kind == PreviewContentKind::Visual && !inPdfOrg && !leftInfo.empty()) {
        auto measureW = [&](const std::wstring &s) -> float {
            if (!g_v.dwFac || !g_v.tfSmall || s.empty()) return static_cast<float>(s.size()) * 6.5f;
            IDWriteTextLayout *lay = nullptr;
            float w = static_cast<float>(s.size()) * 6.5f;
            if (SUCCEEDED(g_v.dwFac->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), g_v.tfSmall, 2000.0f, 32.0f, &lay)) && lay) {
                DWRITE_TEXT_METRICS m = {};
                if (SUCCEEDED(lay->GetMetrics(&m))) w = m.widthIncludingTrailingWhitespace;
                lay->Release();
            }
            return w;
        };
        const std::wstring sep = L"   ·   ";
        size_t p1 = leftInfo.find(sep);
        if (p1 != std::wstring::npos) {
            float x0 = 14.0f;
            float w1 = measureW(leftInfo.substr(0, p1));
            float wSep = measureW(sep);
            size_t p2 = leftInfo.find(sep, p1 + sep.size());
            std::wstring seg2 = (p2 != std::wstring::npos) ? leftInfo.substr(p1 + sep.size(), p2 - (p1 + sep.size())) : leftInfo.substr(p1 + sep.size());
            float w2 = measureW(seg2);
            g_v.rcHudUnit = D2D1::RectF(x0 - 2.0f, H - hudH, std::min(leftEndX, x0 + w1 + 4.0f), H);
            float x2 = x0 + w1 + wSep;
            if (x2 < leftEndX) {
                g_v.rcHudDpi = D2D1::RectF(x2 - 2.0f, H - hudH, std::min(leftEndX, x2 + w2 + 4.0f), H);
            }
        }
    }

    if (!showToast) {
        std::wstring rightInfo;
        if (inPdfOrg) {
            rightInfo = g_v.pdfCardsEditable ? (g_v.pdfDirty ? L"有未保存修改" : L"无损增量保存") : L"多画板矢量总览";
        } else if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) {
            rightInfo = L"Enter 打开目录";
        } else {
            if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                wchar_t zbuf[48] = {};
                _snwprintf(zbuf, 47, L"%d%%", static_cast<int>(round(g_v.zoom * 100.0)));
                rightInfo = zbuf;
            }
            if (g_v.ctx.siblings.size() > 1 && g_v.ctx.selectedIndex >= 0) {
                wchar_t ibuf[48] = {};
                _snwprintf(ibuf, 47, L"%d / %zu", g_v.ctx.selectedIndex + 1, g_v.ctx.siblings.size());
                if (!rightInfo.empty()) rightInfo += L"   ·   ";
                rightInfo += ibuf;
            }
        }
        float bgRight = W - 14.0f;
        if (!inPdfOrg && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
            const float bgW = 48.0f, bgH = 20.0f;
            float bgTop = H - hudH + (hudH - bgH) * 0.5f;
            g_v.rcBtnBgMode = D2D1::RectF(W - 14.0f - bgW, bgTop, W - 14.0f, bgTop + bgH);
            bool bgHov = (g_v.hoverBtn == 34);
            D2D1_COLOR_F bgFill = (g_v.canvasBgMode == 3) ? FlyTheme::Hex(0x181B22)
                                : (g_v.canvasBgMode == 2) ? FlyTheme::Hex(0xFFFFFF)
                                : (g_v.canvasBgMode == 1) ? g_v.pal.accent
                                : (bgHov ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg);
            D2D1_COLOR_F bgTxt  = (g_v.canvasBgMode == 3 || g_v.canvasBgMode == 1) ? FlyTheme::Hex(0xFFFFFF)
                                : (g_v.canvasBgMode == 2) ? FlyTheme::Hex(0x111827)
                                : g_v.pal.viewerText;
            const wchar_t *bgLabel = (g_v.canvasBgMode == 1) ? L"棋盘"
                                   : (g_v.canvasBgMode == 2) ? L"白底"
                                   : (g_v.canvasBgMode == 3) ? L"黑底" : L"默认";
            FillRoundRect(rt, br, g_v.rcBtnBgMode, 5.0f, bgFill);
            StrokeRoundRect(rt, br, g_v.rcBtnBgMode, 5.0f, bgHov ? g_v.pal.accent : g_v.pal.viewerBorder, 1.0f);
            DrawTextBox(rt, br, g_v.tfSmall, bgLabel, g_v.rcBtnBgMode, bgTxt, DWRITE_TEXT_ALIGNMENT_CENTER);
            bgRight = g_v.rcBtnBgMode.left - 8.0f;
            if (g_v.pdfCards.size() > 1) {
                const float spW = 48.0f;
                g_v.rcBtnSpreadMode = D2D1::RectF(bgRight - spW, bgTop, bgRight, bgTop + bgH);
                bool spHov = (g_v.hoverBtn == 35);
                bool spOn = (g_v.spreadMode > 1);
                D2D1_COLOR_F spFill = spOn ? g_v.pal.accent : (spHov ? g_v.pal.viewerBtnHover : g_v.pal.viewerBtnBg);
                D2D1_COLOR_F spTxt = spOn ? FlyTheme::Hex(0xFFFFFF) : g_v.pal.viewerText;
                const wchar_t *spLabel = (g_v.spreadMode == 2) ? L"双页" : (g_v.spreadMode == 3 ? L"多页" : L"单页");
                FillRoundRect(rt, br, g_v.rcBtnSpreadMode, 5.0f, spFill);
                StrokeRoundRect(rt, br, g_v.rcBtnSpreadMode, 5.0f, (spOn || spHov) ? g_v.pal.accent : g_v.pal.viewerBorder, 1.0f);
                DrawTextBox(rt, br, g_v.tfSmall, spLabel, g_v.rcBtnSpreadMode, spTxt, DWRITE_TEXT_ALIGNMENT_CENTER);
                bgRight = g_v.rcBtnSpreadMode.left - 8.0f;
            }
        }
        DrawTextBox(rt, br, g_v.tfSmall, rightInfo, D2D1::RectF(W - 225.0f, H - hudH, bgRight, H), g_v.pal.viewerSubText, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    br->SetColor(g_v.pal.viewerBorder);
    rt->DrawRectangle(D2D1::RectF(0.5f, 0.5f, W - 0.5f, H - 0.5f), br, 1.0f);

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) DiscardViewerGpuResources();
}

// ============================================================================
// Viewer Navigation & Input Handling
// ============================================================================

static bool CloseViewer(HWND hwnd, bool force = false) {
    if (!force && !ConfirmSaveDirtyPdfBeforeLeave(hwnd)) return false;
    InterlockedIncrement(&g_v.generation);
    InterlockedExchange(&g_hookViewerVisible, 0);
    KillTimer(hwnd, kTimerShimmerId);
    KillTimer(hwnd, kTimerFolderFlushId);
    KillTimer(hwnd, kTimerVectorRefineId);
    KillTimer(hwnd, kTimerViewerToastId);
    g_v.upgradingToHd = false;
    g_v.requestedFull1to1 = false;
    g_v.windowSizedOnce = false;
    g_v.aiAutoOverviewDonePath.clear();
    g_v.mouseInsideWnd = false;
    g_v.chevLeftVis = g_v.chevRightVis = false;
    g_v.backStack.clear();
    ShowWindow(hwnd, SW_HIDE);
    ClearVectorTile();
    ClearPreviewCache();
    FreeRenderResult(g_v.current);
    FreeFolderItems();
    FreePdfOrganizer();
    DiscardViewerGpuResources();
    if (g_v.standaloneMode) PostQuitMessage(0);
    return true;
}

static void GoBackNav() {
    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer) {
        if (!g_v.pdfCards.empty()) {
            int sel = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
            SelectDeckCardAndLoad(sel);
        } else if (!g_v.pdfOrgPath.empty()) {
            StartLoadFile(g_v.pdfOrgPath, std::max(0, g_v.currentPage), false, true);
        }
        return;
    }
    if (g_v.backStack.empty()) return;
    NavHistoryEntry prev = std::move(g_v.backStack.back());
    g_v.backStack.pop_back();
    g_v.ctx = std::move(prev.ctx);
    if (!prev.folderPath.empty()) StartLoadFolderGrid(prev.folderPath);
    else if (!g_v.ctx.selectedPath.empty()) StartLoadFile(g_v.ctx.selectedPath, 0);
}

static void OpenFolderTile(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_v.folderItems.size())) return;
    std::wstring targetPath = g_v.folderItems[static_cast<size_t>(idx)].path;
    bool isDir = g_v.folderItems[static_cast<size_t>(idx)].isDirectory;

    NavHistoryEntry hist;
    hist.ctx = g_v.ctx;
    hist.folderPath = g_v.folderPath;
    g_v.backStack.push_back(std::move(hist));

    if (isDir) {
        g_v.ctx.selectedPath = targetPath;
        StartLoadFolderGrid(targetPath);
    } else {
        ExplorerContext subCtx;
        subCtx.sourceHwnd = g_v.ctx.sourceHwnd;
        subCtx.selectedPath = targetPath;
        for (const auto &it : g_v.folderItems) {
            if (!it.isDirectory && (IsVisualPreviewExt(LowerExt(it.path)) || IsTextPreviewExt(LowerExt(it.path)) ||
                                    _wcsicmp(it.path.c_str(), targetPath.c_str()) == 0)) {
                if (_wcsicmp(it.path.c_str(), targetPath.c_str()) == 0) subCtx.selectedIndex = static_cast<int>(subCtx.siblings.size());
                subCtx.siblings.push_back(it.path);
            }
        }
        g_v.ctx = std::move(subCtx);
        StartLoadFile(targetPath, 0);
    }
}

static void EnsureSelectedOverviewCardVisible(HWND hwnd) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::PdfOrganizer || g_v.pdfCards.empty()) return;
    int cols = std::max(1, g_v.pdfOrgCols);
    int row = std::max(0, g_v.pdfSelectedCard) / cols;
    const float pad = 22.0f, gap = 18.0f;
    float cardTop = pad + row * (g_v.pdfOrgCardH + gap);
    float cardBot = cardTop + g_v.pdfOrgCardH;
    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
    float stageH = std::max(60.0f, st.bottom - st.top);
    if (cardTop < g_v.pdfScrollY + 12.0f) {
        g_v.pdfScrollY = std::max(0.0f, cardTop - 16.0f);
    } else if (cardBot > g_v.pdfScrollY + stageH - 12.0f) {
        g_v.pdfScrollY = std::min(g_v.pdfMaxScrollY, cardBot - stageH + 16.0f);
    }
}

static void SwitchSibling(HWND hwnd, int delta) {
    if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) return;
    if (g_v.ctx.siblings.size() <= 1 || g_v.ctx.selectedIndex < 0) return;
    if (!ConfirmSaveDirtyPdfBeforeLeave(hwnd)) return;
    int n = static_cast<int>(g_v.ctx.siblings.size());
    g_v.ctx.selectedIndex = (g_v.ctx.selectedIndex + delta + n) % n;
    g_v.ctx.selectedPath = g_v.ctx.siblings[static_cast<size_t>(g_v.ctx.selectedIndex)];
    StartLoadFile(g_v.ctx.selectedPath, 0);
}

static bool SwitchPage(int delta) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return false;
    if (!g_v.pdfCards.empty()) {
        int total = static_cast<int>(g_v.pdfCards.size());
        int curPos = std::max(0, std::min(total - 1, g_v.pdfSelectedCard));
        int np = curPos + delta;
        if (np >= 0 && np < total) {
            SelectDeckCardAndLoad(np);
            return true;
        }
        return false;
    }
    if (g_v.current->visual.pageCount <= 1) return false;
    int pc = g_v.current->visual.pageCount;
    int np = g_v.currentPage + delta;
    if (np >= 0 && np < pc) {
        StartLoadFile(g_v.current->filePath, np);
        return true;
    }
    return false;
}

// Smart sequential step: inside a multi-page file, flip internal pages FIRST;
// only move to the next/previous file when already at the last/first page!
static void NavigateSmartStep(HWND hwnd, int delta) {
    if (!g_v.current || g_v.current->kind == PreviewContentKind::FolderGrid) return;
    if (g_v.current->kind == PreviewContentKind::PdfOrganizer) {
        SwitchSibling(hwnd, delta);
        return;
    }
    if (g_v.current->kind == PreviewContentKind::Visual) {
        if (SwitchPage(delta)) return;
    }
    SwitchSibling(hwnd, delta);
}

static void ZoomAroundPoint(HWND hwnd, double factor, float ptX, float ptY) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    double oldZ = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
    double maxZ = IsLosslessVectorExt(LowerExt(g_v.current->filePath)) ? 500.0 : 16.0;
    double newZ = std::max(0.10, std::min(maxZ, oldZ * factor)); // Vector/CAD up to 50000%, raster up to 1600%
    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
    double cx = (st.left + st.right) * 0.5;
    double cy = (st.top + st.bottom) * 0.5;
    double relX = ptX - (cx + g_v.panX);
    double relY = ptY - (cy + g_v.panY);
    double ratio = newZ / oldZ;
    g_v.panX -= relX * (ratio - 1.0);
    g_v.panY -= relY * (ratio - 1.0);
    g_v.fitMode = false;
    g_v.zoom = newZ;
    ClampPanToStage(hwnd);
    if (newZ > 1.05) MaybeTriggerLazyFullPrecision();
    ScheduleVectorRefineIfNeeded(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static bool InRectF(D2D1_RECT_F r, float x, float y) {
    return (r.right > r.left && r.bottom > r.top && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom);
}

static int HitTestButtonsDip(float x, float y) {
    if (InRectF(g_v.rcBtnBack, x, y))          return 9;
    if (InRectF(g_v.rcBtnFit, x, y))           return 1;
    if (InRectF(g_v.rcBtnViewAll, x, y))           return 15;
    if (InRectF(g_v.rcBtnSidebarToggle, x, y))     return 16;
    if (InRectF(g_v.rcBtnSidebarEdgeToggle, x, y)) return 26;
    if (InRectF(g_v.rcBtnPdfOrg, x, y))        return 12;
    if (InRectF(g_v.rcBtnPdfSaveAs, x, y))     return 13;
    if (InRectF(g_v.rcBtnPdfUndo, x, y))       return 14;
    if (InRectF(g_v.rcBtnPdfRedo, x, y))       return 27;
    if (InRectF(g_v.rcBtnPdfSelectAll, x, y))  return 29;
    if (InRectF(g_v.rcBtnPdfBatchRot, x, y))   return 30;
    if (InRectF(g_v.rcBtnPdfBatchDel, x, y))   return 31;
    if (InRectF(g_v.rcBtnPdfMerge, x, y))      return 25;
    if (InRectF(g_v.rcBtnAiToPdf, x, y))       return 36;
    if (InRectF(g_v.rcBtnExportImg, x, y))     return 37;
    if (InRectF(g_v.rcBtnCropExport, x, y))    return 38;
    if (InRectF(g_v.rcBtnLayers, x, y))        return 39;
    if (InRectF(g_v.rcBtnMeasure, x, y))       return 40;
    if (InRectF(g_v.rcBtnOpen, x, y))          return 2;
    if (InRectF(g_v.rcBtnSettings, x, y))      return 11;
    if (InRectF(g_v.rcBtnMin, x, y))           return 10;
    if (InRectF(g_v.rcBtnMax, x, y))           return 3;
    if (InRectF(g_v.rcBtnClose, x, y))         return 4;
    if (InRectF(g_v.rcBtnPrevPage, x, y))      return 5;
    if (InRectF(g_v.rcBtnNextPage, x, y))      return 6;
    if (InRectF(g_v.rcBtnPrevFile, x, y))      return 7;
    if (InRectF(g_v.rcBtnNextFile, x, y))      return 8;
    if (InRectF(g_v.rcBtnRotL, x, y))          return 18;
    if (InRectF(g_v.rcBtnRotR, x, y))          return 19;
    if (InRectF(g_v.rcBtnFlipH, x, y))         return 20;
    if (InRectF(g_v.rcBtnFlipV, x, y))         return 21;
    if (InRectF(g_v.rcSbSave, x, y))           return 22;
    if (InRectF(g_v.rcSbSaveAs, x, y))         return 23;
    if (InRectF(g_v.rcSbUndo, x, y))           return 24;
    if (InRectF(g_v.rcSbRedo, x, y))           return 28;
    if (InRectF(g_v.rcHudUnit, x, y))          return 32;
    if (InRectF(g_v.rcHudDpi, x, y))           return 33;
    if (InRectF(g_v.rcBtnBgMode, x, y))        return 34;
    if (InRectF(g_v.rcBtnSpreadMode, x, y))    return 35;
    return 0;
}

static int HitTestSpreadPageDip(float x, float y) {
    if (g_v.spreadMode <= 1 || g_v.spreadHits.empty()) return -1;
    D2D1_RECT_F st = GetCanvasRectDip(g_v.hwnd);
    if (!InRectF(st, x, y)) return -1;
    for (int i = static_cast<int>(g_v.spreadHits.size()) - 1; i >= 0; --i) {
        if (InRectF(g_v.spreadHits[static_cast<size_t>(i)].rcHit, x, y)) {
            return g_v.spreadHits[static_cast<size_t>(i)].pageIdx;
        }
    }
    return -1;
}

static int HitTestFolderTileDip(float x, float y) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::FolderGrid) return -1;
    D2D1_RECT_F st = GetCanvasRectDip(g_v.hwnd);
    if (!InRectF(st, x, y)) return -1;
    for (int i = 0; i < static_cast<int>(g_v.folderItems.size()); ++i) {
        if (InRectF(g_v.folderItems[static_cast<size_t>(i)].rcHit, x, y)) return i;
    }
    return -1;
}

// Unified hit-test for BOTH All-Pages Overview AND Right Sidebar page cards!
// outAction: 0=card body, 1=rotate CW, 2=rotate CCW, 3=delete
static int HitTestPdfCardDip(float x, float y, int &outAction, bool &outInSidebar) {
    outAction = 0;
    outInSidebar = false;
    bool inOverview = (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer);
    bool inSidebar  = (!inOverview && HasMultiPageSidebar() && InRectF(g_v.rcSidebar, x, y) &&
                       y >= g_v.rcSidebar.top + 38.0f &&
                       !(g_v.pdfDirty && g_v.pdfCardsEditable && y >= g_v.rcSidebar.bottom - 40.0f));
    if (!inOverview && !inSidebar) return -1;
    if (inOverview && !InRectF(GetCanvasRectDip(g_v.hwnd), x, y)) return -1;

    outInSidebar = inSidebar;
    for (int i = 0; i < static_cast<int>(g_v.pdfCards.size()); ++i) {
        const auto &c = g_v.pdfCards[static_cast<size_t>(i)];
        if (InRectF(c.rcCard, x, y)) {
            if (g_v.pdfCardsEditable) {
                if (!inSidebar && InRectF(c.rcCheck, x, y))               outAction = 4;
                else if (g_v.pdfCards.size() > 1 && InRectF(c.rcDel, x, y)) outAction = 3;
                else if (InRectF(c.rcRotCw, x, y))                        outAction = 1;
                else if (InRectF(c.rcRotCcw, x, y))                       outAction = 2;
            }
            return i;
        }
    }
    return -1;
}

static int ComputePdfDropInsertIndex(float x, float y, bool inSidebar) {
    int total = static_cast<int>(g_v.pdfCards.size());
    if (total == 0) return 0;
    if (inSidebar) {
        for (int i = 0; i < total; ++i) {
            const auto &r = g_v.pdfCards[static_cast<size_t>(i)].rcCard;
            float midY = (r.top + r.bottom) * 0.5f;
            if (y < midY) return i;
        }
        return total;
    }
    for (int i = 0; i < total; ++i) {
        const auto &r = g_v.pdfCards[static_cast<size_t>(i)].rcCard;
        if (y >= r.top - 10.0f && y <= r.bottom + 10.0f && x >= r.left - 12.0f && x <= r.right + 12.0f) {
            return (x < (r.left + r.right) * 0.5f) ? i : (i + 1);
        }
    }
    return total;
}

static void UpdateSidebarSliderFromX(HWND hwnd, float dx) {
    float trL = g_v.rcSbSliderTrack.left + 6.0f;
    float trR = g_v.rcSbSliderTrack.right - 6.0f;
    if (trR <= trL + 1.0f) return;
    float t = (dx - trL) / (trR - trL);
    g_v.sidebarThumbScale = std::max(0.0f, std::min(1.0f, t));
    ClampPanToStage(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static bool IsPdfiumInstalled() {
    return FileExists(GetInstallDir() + L"\\pdfium.dll") || FileExists(GetExeDir() + L"\\pdfium.dll");
}

static bool UpdateChevronVisibility(HWND hwnd) {
    bool oldL = g_v.chevLeftVis;
    bool oldR = g_v.chevRightVis;
    bool canChev = (g_v.current && g_v.current->kind != PreviewContentKind::FolderGrid &&
                    (g_v.ctx.siblings.size() > 1 ||
                     (g_v.current->kind == PreviewContentKind::Visual && (g_v.pdfCards.size() > 1 || g_v.current->visual.pageCount > 1))));
    if (!canChev || !g_v.mouseInsideWnd) {
        g_v.chevLeftVis = false;
        g_v.chevRightVis = false;
    } else {
        D2D1_RECT_F st = GetCanvasRectDip(hwnd);
        float stageW = std::max(1.0f, st.right - st.left);
        float leftZone  = std::max(150.0f, std::min(260.0f, stageW * 0.22f));
        float rightZone = std::max(165.0f, std::min(280.0f, stageW * 0.24f));
        float rightMax  = HasMultiPageSidebar() ? (st.right - 22.0f) : st.right;
        bool inY = (g_v.mouseDipY >= st.top && g_v.mouseDipY <= st.bottom);
        g_v.chevLeftVis  = inY && (g_v.mouseDipX >= st.left && g_v.mouseDipX <= st.left + leftZone);
        g_v.chevRightVis = inY && (g_v.mouseDipX >= st.right - rightZone && g_v.mouseDipX <= rightMax);
    }
    return (g_v.chevLeftVis != oldL || g_v.chevRightVis != oldR);
}

static bool CopyTextToClipboard(HWND hwnd, const std::wstring &txt) {
    if (txt.empty() || !OpenClipboard(hwnd)) return false;
    EmptyClipboard();
    size_t bytes = (txt.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (hMem) {
        void *dst = GlobalLock(hMem);
        if (dst) {
            memcpy(dst, txt.c_str(), bytes);
            GlobalUnlock(hMem);
            ok = (SetClipboardData(CF_UNICODETEXT, hMem) != nullptr);
        }
        if (!ok) GlobalFree(hMem);
    }
    CloseClipboard();
    return ok;
}

static bool CopyCurrentBitmapToClipboard(HWND hwnd) {
    if (!g_v.current || g_v.current->filePath.empty()) return false;
    if (g_v.current->kind != PreviewContentKind::Visual && g_v.current->kind != PreviewContentKind::PdfOrganizer) return false;
    if (!EnsureRenderDllLoaded() || !g_pfnRenderPreview) return false;

    FlyPreviewResult r = {};
    if (FAILED(g_pfnRenderPreview(g_v.current->filePath.c_str(), 2400, std::max(0, g_v.currentPage), &r)) || !r.hBitmap) {
        ShowViewerToast(hwnd, L"复制图片失败");
        return false;
    }

    BITMAP bm = {};
    bool ok = false;
    if (GetObjectW(r.hBitmap, sizeof(bm), &bm) > 0 && bm.bmWidth > 0 && bm.bmHeight != 0) {
        int w = bm.bmWidth;
        int h = (bm.bmHeight < 0) ? -bm.bmHeight : bm.bmHeight;
        size_t pxBytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + pxBytes);
        if (hMem) {
            auto *hdr = static_cast<BITMAPINFOHEADER *>(GlobalLock(hMem));
            if (hdr) {
                memset(hdr, 0, sizeof(BITMAPINFOHEADER));
                hdr->biSize = sizeof(BITMAPINFOHEADER);
                hdr->biWidth = w;
                hdr->biHeight = h; // standard bottom-up DIB for maximum Windows app compatibility
                hdr->biPlanes = 1;
                hdr->biBitCount = 32;
                hdr->biCompression = BI_RGB;
                hdr->biSizeImage = static_cast<DWORD>(pxBytes);

                uint8_t *px = reinterpret_cast<uint8_t *>(hdr + 1);
                BITMAPINFO bmi = {};
                bmi.bmiHeader = *hdr;
                HDC hdc = GetDC(nullptr);
                int got = GetDIBits(hdc, r.hBitmap, 0, static_cast<UINT>(h), px, &bmi, DIB_RGB_COLORS);
                ReleaseDC(nullptr, hdc);

                if (got > 0) {
                    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
                    if (r.hasTransparency) {
                        // Composite premultiplied alpha cleanly over white so WeChat/Office never show black fringes
                        for (size_t i = 0; i < n; ++i) {
                            uint32_t a = px[i * 4 + 3];
                            uint32_t inv = 255u - a;
                            px[i * 4 + 0] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 0] + inv));
                            px[i * 4 + 1] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 1] + inv));
                            px[i * 4 + 2] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 2] + inv));
                            px[i * 4 + 3] = 255u;
                        }
                    } else {
                        for (size_t i = 0; i < n; ++i) px[i * 4 + 3] = 255u;
                    }
                    GlobalUnlock(hMem);
                    if (OpenClipboard(hwnd)) {
                        EmptyClipboard();
                        ok = (SetClipboardData(CF_DIB, hMem) != nullptr);
                        CloseClipboard();
                    }
                } else {
                    GlobalUnlock(hMem);
                }
            }
            if (!ok) GlobalFree(hMem);
        }
    }
    DeleteObject(r.hBitmap);
    ShowViewerToast(hwnd, ok ? L"已复制图片到剪贴板！" : L"复制图片失败");
    return ok;
}

struct ExportImageOptions {
    int sizeMode = 0;      // 0=原精度/1:1, 1=按分辨率(DPI), 2=按最大边长(px)
    int dpi = 72;          // 36..1200 (default 72 for screen/non-print)
    int maxEdgePx = 4096;  // 256..12000
    int formatIdx = 0;     // 0=PNG, 1=JPEG, 2=BMP
    int jpegQuality = 92;  // 1..100
    bool openFolder = false;
    bool accepted = false;
};

static ExportImageOptions g_lastExportOpts = { 2, 72, 4096, 0, 92, false, false };

struct ExportDlgState {
    ExportImageOptions opts;
    double pageWMm = 0.0;
    double pageHMm = 0.0;
    HWND hFmt = nullptr;
    HWND hMode = nullptr;
    HWND hDpiPreset = nullptr;
    HWND hDpiEdit = nullptr;
    HWND hDpiLbl = nullptr;
    HWND hPreset = nullptr;
    HWND hCustomPx = nullptr;
    HWND hPxLbl = nullptr;
    HWND hCalcHint = nullptr;
    HWND hQuality = nullptr;
    HWND hQualityLbl = nullptr;
    HWND hOpenFolder = nullptr;
    bool done = false;
};

static const int kExportDpiPresets[] = { 72, 96, 150, 300, 600 };
static const wchar_t *kExportDpiLabels[] = {
    L"72 DPI（常规 / 默认）",
    L"96 DPI（标准）",
    L"150 DPI（清晰）",
    L"300 DPI（印刷）",
    L"600 DPI（超精印刷）"
};
static const int kExportSizePresets[] = { 1024, 2048, 3000, 4096, 6000, 8000, 12000 };
static const wchar_t *kExportSizeLabels[] = {
    L"1024 px（小图 / 预览）",
    L"2048 px（网页 / 微信）",
    L"3000 px（高清）",
    L"4096 px（4K 超清）",
    L"6000 px（印刷级）",
    L"8000 px（超大幅面）",
    L"12000 px（极限超清）",
    L"自定义像素…"
};
static const int kExportQualityPresets[] = { 100, 95, 92, 85, 75 };
static const wchar_t *kExportQualityLabels[] = {
    L"100%（极高 · 近乎无损）",
    L"95%（高 · 推荐印刷）",
    L"92%（均衡高清）",
    L"85%（标准分享）",
    L"75%（轻巧体积）"
};

static void UpdateExportDlgCalcHint(ExportDlgState *st) {
    if (!st || !st->hCalcHint) return;
    int mode = static_cast<int>(SendMessageW(st->hMode, CB_GETCURSEL, 0, 0));
    bool hasPhys = (st->pageWMm > 0.5 && st->pageHMm > 0.5);
    // Keep DPI & Max-PX inputs always readable and editable — auto-switch mode if user types directly!
    EnableWindow(st->hDpiPreset, TRUE);
    EnableWindow(st->hDpiEdit, TRUE);
    EnableWindow(st->hDpiLbl, TRUE);
    EnableWindow(st->hPreset, TRUE);
    EnableWindow(st->hCustomPx, TRUE);
    EnableWindow(st->hPxLbl, TRUE);

    wchar_t hint[160] = {};
    if (mode == 0) {
        if (hasPhys) {
            int pw = std::max(1, static_cast<int>(std::lround(st->pageWMm / 25.4 * 72.0)));
            int ph = std::max(1, static_cast<int>(std::lround(st->pageHMm / 25.4 * 72.0)));
            _snwprintf(hint, 159, L"原精度 1:1：约 %d × %d px (72 DPI)", pw, ph);
        } else {
            wcscpy(hint, L"原精度 1:1：保留源文件原始像素尺寸");
        }
    } else if (mode == 1) {
        wchar_t dbuf[32] = {};
        GetWindowTextW(st->hDpiEdit, dbuf, 31);
        int dpi = std::max(36, std::min(1200, _wtoi(dbuf) > 0 ? _wtoi(dbuf) : 72));
        if (hasPhys) {
            int pw = std::max(1, static_cast<int>(std::lround(st->pageWMm / 25.4 * dpi)));
            int ph = std::max(1, static_cast<int>(std::lround(st->pageHMm / 25.4 * dpi)));
            int maxE = std::max(pw, ph);
            if (maxE > 12000) {
                _snwprintf(hint, 159, L"换算约 %d × %d px（超过 12000px 将自动收窄）", pw, ph);
            } else {
                _snwprintf(hint, 159, L"换算约 %d × %d px（写入 %d DPI 元数据）", pw, ph, dpi);
            }
        } else {
            _snwprintf(hint, 159, L"将写入 %d DPI 元数据（位图保留原始像素比例）", dpi);
        }
    } else {
        wchar_t pbuf[32] = {};
        GetWindowTextW(st->hCustomPx, pbuf, 31);
        int px = std::max(256, std::min(12000, _wtoi(pbuf) > 0 ? _wtoi(pbuf) : 4096));
        if (hasPhys) {
            double maxMm = std::max(st->pageWMm, st->pageHMm);
            int eqDpi = std::max(1, static_cast<int>(std::lround(px / (maxMm / 25.4))));
            _snwprintf(hint, 159, L"最大边 %d px（当前物理尺寸 ≈ %d DPI）", px, eqDpi);
        } else {
            _snwprintf(hint, 159, L"最大边长 %d px（支持 256 – 12000 px）", px);
        }
    }
    SetWindowTextW(st->hCalcHint, hint);
}

static void StartDownloadDwgVectorEngineAsync(HWND owner);

static void ApplyDarkRoundedWindowChrome(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    DWORD corner = 2 /* DWMWCP_ROUND */;
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));
    // Subtle Apple Liquid Glass / Windows 11 Mica/Acrylic translucent backdrop
    DWORD backdrop = 3 /* DWMSBT_TRANSIENTWINDOW (Acrylic) */;
    DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdrop, sizeof(backdrop));
}

static HBRUSH GetExportDarkBgBrush() {
    static HBRUSH s_br = CreateSolidBrush(RGB(22, 27, 38)); // high-contrast deep glass slate #161B26
    return s_br;
}
static HBRUSH GetExportDarkInputBrush() {
    static HBRUSH s_br = CreateSolidBrush(RGB(34, 41, 56)); // #222938
    return s_br;
}

static LRESULT CALLBACK ExportOptionsDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto *st = reinterpret_cast<ExportDlgState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
            st = cs ? static_cast<ExportDlgState *>(cs->lpCreateParams) : nullptr;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            return TRUE;
        }
        case WM_CREATE:
            ApplyDarkRoundedWindowChrome(hwnd);
            return 0;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND hCtl = reinterpret_cast<HWND>(lParam);
            SetBkMode(hdc, TRANSPARENT);
            if (st && hCtl == st->hCalcHint) SetTextColor(hdc, RGB(125, 211, 252)); // #7DD3FC
            else SetTextColor(hdc, RGB(226, 232, 240)); // #E2E8F0
            return reinterpret_cast<LRESULT>(GetExportDarkBgBrush());
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, RGB(27, 31, 41));
            SetTextColor(hdc, RGB(226, 232, 240));
            return reinterpret_cast<LRESULT>(GetExportDarkBgBrush());
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, RGB(37, 43, 56));
            SetTextColor(hdc, RGB(241, 245, 249));
            return reinterpret_cast<LRESULT>(GetExportDarkInputBrush());
        }
        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == 101 && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(st->hFmt, CB_GETCURSEL, 0, 0));
                bool isJpg = (sel == 1);
                EnableWindow(st->hQuality, isJpg);
                EnableWindow(st->hQualityLbl, isJpg);
                return 0;
            }
            if (id == 106 && code == CBN_SELCHANGE) {
                UpdateExportDlgCalcHint(st);
                return 0;
            }
            if (id == 107 && code == CBN_SELCHANGE) {
                SendMessageW(st->hMode, CB_SETCURSEL, 1, 0);
                int sel = static_cast<int>(SendMessageW(st->hDpiPreset, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(ARRAYSIZE(kExportDpiPresets))) {
                    wchar_t buf[32] = {};
                    _snwprintf(buf, 31, L"%d", kExportDpiPresets[sel]);
                    SetWindowTextW(st->hDpiEdit, buf);
                }
                UpdateExportDlgCalcHint(st);
                return 0;
            }
            if (id == 108 && code == EN_CHANGE) {
                if (GetFocus() == st->hDpiEdit) SendMessageW(st->hMode, CB_SETCURSEL, 1, 0);
                UpdateExportDlgCalcHint(st);
                return 0;
            }
            if (id == 103 && code == EN_CHANGE) {
                if (GetFocus() == st->hCustomPx) SendMessageW(st->hMode, CB_SETCURSEL, 2, 0);
                UpdateExportDlgCalcHint(st);
                return 0;
            }
            if (id == 102 && code == CBN_SELCHANGE) {
                SendMessageW(st->hMode, CB_SETCURSEL, 2, 0);
                int sel = static_cast<int>(SendMessageW(st->hPreset, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(ARRAYSIZE(kExportSizePresets))) {
                    wchar_t buf[32] = {};
                    _snwprintf(buf, 31, L"%d", kExportSizePresets[sel]);
                    SetWindowTextW(st->hCustomPx, buf);
                } else {
                    SetFocus(st->hCustomPx);
                    SendMessageW(st->hCustomPx, EM_SETSEL, 0, -1);
                }
                UpdateExportDlgCalcHint(st);
                return 0;
            }
            if (id == 109) {
                StartDownloadDwgVectorEngineAsync(hwnd);
                return 0;
            }
            if (id == IDOK) {
                st->opts.sizeMode = std::max(0, std::min(2, static_cast<int>(SendMessageW(st->hMode, CB_GETCURSEL, 0, 0))));
                wchar_t dbuf[32] = {};
                GetWindowTextW(st->hDpiEdit, dbuf, 31);
                int dpi = _wtoi(dbuf);
                if (dpi < 36) dpi = 72;
                if (dpi > 1200) dpi = 1200;
                st->opts.dpi = dpi;

                wchar_t buf[32] = {};
                GetWindowTextW(st->hCustomPx, buf, 31);
                int px = _wtoi(buf);
                if (px < 256) px = 256;
                if (px > 12000) px = 12000;
                st->opts.maxEdgePx = px;

                st->opts.formatIdx = std::max(0, std::min(2, static_cast<int>(SendMessageW(st->hFmt, CB_GETCURSEL, 0, 0))));
                int qSel = static_cast<int>(SendMessageW(st->hQuality, CB_GETCURSEL, 0, 0));
                if (qSel >= 0 && qSel < static_cast<int>(ARRAYSIZE(kExportQualityPresets))) {
                    st->opts.jpegQuality = kExportQualityPresets[qSel];
                }
                st->opts.openFolder = (SendMessageW(st->hOpenFolder, BM_GETCHECK, 0, 0) == BST_CHECKED);
                st->opts.accepted = true;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                st->opts.accepted = false;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st) {
                st->opts.accepted = false;
                st->done = true;
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static std::wstring FindDwgVectorEnginePath() {
    std::wstring candidates[2];
    candidates[0] = GetInstallDir() + L"\\engines\\dwg2dxf.exe";
    wchar_t localApp[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH) > 0) {
        candidates[1] = std::wstring(localApp) + L"\\FlyLook\\engines\\dwg2dxf.exe";
    }
    for (const auto &c : candidates) {
        if (!c.empty() && GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return c;
        }
    }
    return {};
}

static bool TryConvertDwgToTempDxf(const std::wstring &dwgPath, std::wstring &outTempDxf) {
    outTempDxf.clear();
    std::wstring exePath = FindDwgVectorEnginePath();
    if (exePath.empty()) return false;

    wchar_t tmpDir[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tmpDir) == 0) return false;
    std::wstring tmpDxf = std::wstring(tmpDir) + L"flylook_dwg_" + std::to_wstring(GetTickCount64()) + L".dxf";
    std::wstring cmd = L"\"" + exePath + L"\" -y -o \"" + tmpDxf + L"\" \"" + dwgPath + L"\"";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exePath.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    // LibreDWG dwg2dxf returns non-zero warning bitmasks even when DXF export succeeds!
    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (GetFileAttributesExW(tmpDxf.c_str(), GetFileExInfoStandard, &fad)) {
        ULARGE_INTEGER u = {}; u.LowPart = fad.nFileSizeLow; u.HighPart = fad.nFileSizeHigh;
        if (u.QuadPart > 256) {
            outTempDxf = tmpDxf;
            return true;
        }
    }
    DeleteFileW(tmpDxf.c_str());
    return false;
}

struct DwgDlState {
    HWND dlg = nullptr;
    HWND hStatus = nullptr;
    HWND hProg = nullptr;
    HWND hBtnStart = nullptr;
    HWND hBtnCancel = nullptr;
    volatile bool cancelled = false;
    bool running = false;
    bool finished = false;
    bool success = false;
    bool done = false;
    std::wstring statusText;
    int percent = 0;
};

static constexpr UINT WM_DWG_DL_PROGRESS = WM_APP + 77;
static constexpr UINT WM_DWG_DL_DONE     = WM_APP + 78;

static void PostDwgDlStatus(DwgDlState *st, int pct, const std::wstring &txt) {
    if (!st || !st->dlg || !IsWindow(st->dlg)) return;
    auto *msgTxt = new std::wstring(txt);
    PostMessageW(st->dlg, WM_DWG_DL_PROGRESS, static_cast<WPARAM>(pct), reinterpret_cast<LPARAM>(msgTxt));
}

static LRESULT CALLBACK DwgDownloadDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto *st = reinterpret_cast<DwgDlState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
            st = cs ? static_cast<DwgDlState *>(cs->lpCreateParams) : nullptr;
            if (st) st->dlg = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            return TRUE;
        }
        case WM_CREATE:
            ApplyDarkRoundedWindowChrome(hwnd);
            return 0;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(226, 232, 240));
            return reinterpret_cast<LRESULT>(GetExportDarkBgBrush());
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, RGB(27, 31, 41));
            SetTextColor(hdc, RGB(226, 232, 240));
            return reinterpret_cast<LRESULT>(GetExportDarkBgBrush());
        }
        case WM_DWG_DL_PROGRESS: {
            auto *txt = reinterpret_cast<std::wstring *>(lParam);
            if (st) {
                int pct = std::max(0, std::min(100, static_cast<int>(wParam)));
                if (st->hProg) SendMessageW(st->hProg, PBM_SETPOS, static_cast<WPARAM>(pct), 0);
                if (st->hStatus && txt) SetWindowTextW(st->hStatus, txt->c_str());
            }
            delete txt;
            return 0;
        }
        case WM_DWG_DL_DONE: {
            if (st) {
                st->running = false;
                st->finished = true;
                st->success = (wParam != 0);
                if (st->hProg && st->success) SendMessageW(st->hProg, PBM_SETPOS, 100, 0);
                if (st->hStatus) {
                    SetWindowTextW(st->hStatus,
                                   st->success ? L"✅ 安装完成！重新导出 .dwg 将自动走纯矢量高清渲染。"
                                               : (st->cancelled ? L"已取消下载。" : L"下载或解压失败，请检查网络连接（GitHub）后重试。"));
                }
                if (st->hBtnStart) EnableWindow(st->hBtnStart, FALSE);
                if (st->hBtnCancel) SetWindowTextW(st->hBtnCancel, L"完成");
            }
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            if (id == IDOK && !st->running && !st->finished) {
                st->running = true;
                st->cancelled = false;
                EnableWindow(st->hBtnStart, FALSE);
                SetWindowTextW(st->hStatus, L"正在连接 GitHub 官方源…");
                SendMessageW(st->hProg, PBM_SETPOS, 0, 0);
                HANDLE hThread = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
                    auto *s = static_cast<DwgDlState *>(p);
                    bool ok = false;
                    wchar_t tmpDir[MAX_PATH] = {};
                    GetTempPathW(MAX_PATH, tmpDir);
                    std::wstring zipPath = std::wstring(tmpDir) + L"libredwg-0.15.9622-win64.zip";

                    // Streaming download via WinHTTP (supports system proxy automatically)
                    HINTERNET hSess = WinHttpOpen(L"FlyLook/1.9.7", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
                    if (!hSess) {
                        hSess = WinHttpOpen(L"FlyLook/1.9.7", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
                    }
                    if (hSess) {
                        DWORD sec = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
                        WinHttpSetOption(hSess, WINHTTP_OPTION_SECURE_PROTOCOLS, &sec, sizeof(sec));
                        WinHttpSetTimeouts(hSess, 15000, 15000, 30000, 60000);
                        HINTERNET hConn = WinHttpConnect(hSess, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
                        if (hConn) {
                            HINTERNET hReq = WinHttpOpenRequest(
                                hConn, L"GET",
                                L"/LibreDWG/libredwg/releases/download/0.15.9622/libredwg-0.15.9622-win64.zip",
                                nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
                            if (hReq) {
                                DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
                                WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
                                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
                                    WinHttpReceiveResponse(hReq, nullptr)) {
                                    DWORD code = 0, sz = sizeof(code);
                                    WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                                        WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
                                    if (code >= 200 && code < 300) {
                                        wchar_t clBuf[64] = {}; DWORD clSz = sizeof(clBuf);
                                        uint64_t totalBytes = 0;
                                        if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH,
                                                                WINHTTP_HEADER_NAME_BY_INDEX, clBuf, &clSz, WINHTTP_NO_HEADER_INDEX)) {
                                            totalBytes = _wcstoui64(clBuf, nullptr, 10);
                                        }
                                        if (totalBytes == 0) totalBytes = 33560000ull; // ~32 MB fallback estimate
                                        HANDLE hf = CreateFileW(zipPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                                        if (hf != INVALID_HANDLE_VALUE) {
                                            std::vector<uint8_t> buf(65536);
                                            uint64_t gotTotal = 0;
                                            ULONGLONG lastUi = 0;
                                            bool writeOk = true;
                                            while (!s->cancelled) {
                                                DWORD avail = 0;
                                                if (!WinHttpQueryDataAvailable(hReq, &avail) || avail == 0) break;
                                                DWORD toRead = std::min<DWORD>(avail, static_cast<DWORD>(buf.size()));
                                                DWORD got = 0;
                                                if (!WinHttpReadData(hReq, buf.data(), toRead, &got) || got == 0) break;
                                                DWORD written = 0;
                                                if (!WriteFile(hf, buf.data(), got, &written, nullptr) || written != got) {
                                                    writeOk = false; break;
                                                }
                                                gotTotal += got;
                                                ULONGLONG now = GetTickCount64();
                                                if (now - lastUi >= 80 || gotTotal >= totalBytes) {
                                                    lastUi = now;
                                                    int pct = static_cast<int>(std::min<uint64_t>(95, gotTotal * 95 / totalBytes));
                                                    wchar_t line[128] = {};
                                                    _snwprintf(line, 127, L"正在下载：%.1f MB / %.1f MB (%d%%)",
                                                               gotTotal / 1048576.0, totalBytes / 1048576.0,
                                                               static_cast<int>(std::min<uint64_t>(100, gotTotal * 100 / totalBytes)));
                                                    PostDwgDlStatus(s, pct, line);
                                                }
                                            }
                                            CloseHandle(hf);
                                            if (writeOk && !s->cancelled && gotTotal > 1024 * 1024) {
                                                PostDwgDlStatus(s, 96, L"下载完成，正在解压 dwg2dxf.exe…");
                                                std::wstring psCmd =
                                                    L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \""
                                                    L"$ErrorActionPreference='Stop'; "
                                                    L"$dst=Join-Path $env:LOCALAPPDATA 'FlyLook\\engines'; "
                                                    L"$zip='" + zipPath + L"'; "
                                                    L"$tmp=Join-Path $env:TEMP 'libredwg_extract_tmp'; "
                                                    L"New-Item -ItemType Directory -Force $dst | Out-Null; "
                                                    L"if(Test-Path $tmp){Remove-Item -Recurse -Force $tmp}; "
                                                    L"Expand-Archive -Path $zip -DestinationPath $tmp -Force; "
                                                    L"Get-ChildItem -Path $tmp -Recurse -Include 'dwg2dxf.exe','*.dll' | Copy-Item -Destination $dst -Force; "
                                                    L"Remove-Item -Force $zip -ErrorAction SilentlyContinue; "
                                                    L"Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue;\"";
                                                std::vector<wchar_t> cmdBuf(psCmd.begin(), psCmd.end());
                                                cmdBuf.push_back(L'\0');
                                                STARTUPINFOW si = {}; si.cb = sizeof(si);
                                                si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
                                                PROCESS_INFORMATION pi = {};
                                                if (CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                                                                   CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                                                    WaitForSingleObject(pi.hProcess, 60000);
                                                    DWORD ec = 1;
                                                    GetExitCodeProcess(pi.hProcess, &ec);
                                                    CloseHandle(pi.hThread);
                                                    CloseHandle(pi.hProcess);
                                                    ok = (ec == 0 && !FindDwgVectorEnginePath().empty());
                                                }
                                            } else {
                                                DeleteFileW(zipPath.c_str());
                                            }
                                        }
                                    }
                                }
                                WinHttpCloseHandle(hReq);
                            }
                            WinHttpCloseHandle(hConn);
                        }
                        WinHttpCloseHandle(hSess);
                    }
                    if (s->dlg && IsWindow(s->dlg)) {
                        PostMessageW(s->dlg, WM_DWG_DL_DONE, ok ? 1 : 0, 0);
                    }
                    return 0;
                }, st, 0, nullptr);
                if (hThread) CloseHandle(hThread);
                return 0;
            }
            if (id == IDCANCEL) {
                if (st->running) {
                    st->cancelled = true;
                    SetWindowTextW(st->hStatus, L"正在取消…");
                    return 0;
                }
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st) {
                if (st->running) {
                    st->cancelled = true;
                    return 0;
                }
                st->done = true;
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void StartDownloadDwgVectorEngineAsync(HWND owner) {
    static bool s_reg = false;
    const wchar_t *kCls = L"FlyLookDwgDownloadDlg";
    if (!s_reg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DwgDownloadDlgProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetExportDarkBgBrush();
        wc.lpszClassName = kCls;
        RegisterClassW(&wc);
        s_reg = true;
    }

    DwgDlState st;
    const int W = 440, H = 265;
    RECT rcOwner = {};
    GetWindowRect(owner, &rcOwner);
    int x = rcOwner.left + ((rcOwner.right - rcOwner.left) - W) / 2;
    int y = rcOwner.top + ((rcOwner.bottom - rcOwner.top) - H) / 2;

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kCls, L"安装 DWG 矢量增强模块（可选）",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, owner, nullptr, GetModuleHandleW(nullptr), &st);
    if (!dlg) return;

    HFONT hFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    auto setFont = [&](HWND h) { if (h && hFont) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE); };
    HINSTANCE hi = GetModuleHandleW(nullptr);

    HWND lblDesc = CreateWindowW(
        L"STATIC",
        L"将从 GitHub 官方源按需下载 LibreDWG 0.15.9622（约 32 MB），\n"
        L"仅提取 dwg2dxf.exe 与依赖 DLL 至 %LOCALAPPDATA%\\FlyLook\\engines\\。\n"
        L"• 不增加主程序体积  • 独立外部进程（符合 GPLv3 边界）\n"
        L"• 安装后 .dwg 导出将自动转为纯矢量高清渲染",
        WS_CHILD | WS_VISIBLE, 22, 18, 392, 86, dlg, nullptr, hi, nullptr);

    st.hStatus = CreateWindowW(L"STATIC", L"点击「立即下载」开始获取矢量增强模块。",
                               WS_CHILD | WS_VISIBLE, 22, 114, 392, 24, dlg, nullptr, hi, nullptr);
    st.hProg = CreateWindowExW(0, PROGRESS_CLASSW, nullptr,
                               WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                               22, 144, 392, 18, dlg, nullptr, hi, nullptr);
    SendMessageW(st.hProg, PBM_SETRANGE, 0, MAKELPARAM(0, 100));

    st.hBtnStart = CreateWindowW(L"BUTTON", L"立即下载", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                                 228, 178, 102, 32, dlg, reinterpret_cast<HMENU>(IDOK), hi, nullptr);
    st.hBtnCancel = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                  338, 178, 76, 32, dlg, reinterpret_cast<HMENU>(IDCANCEL), hi, nullptr);

    setFont(lblDesc); setFont(st.hStatus); setFont(st.hBtnStart); setFont(st.hBtnCancel);

    EnableWindow(owner, FALSE);
    MSG msg = {};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    if (hFont) DeleteObject(hFont);
}

static bool ShowExportImageOptionsDialog(HWND owner, const wchar_t *srcExt, double pageWMm, double pageHMm, ExportImageOptions &outOpts) {
    static bool s_reg = false;
    const wchar_t *kCls = L"FlyLookExportOptionsDlg";
    if (!s_reg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = ExportOptionsDlgProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetExportDarkBgBrush();
        wc.lpszClassName = kCls;
        RegisterClassW(&wc);
        s_reg = true;
    }

    ExportDlgState st;
    st.opts = g_lastExportOpts;
    st.opts.accepted = false;
    st.pageWMm = pageWMm;
    st.pageHMm = pageHMm;

    const int W = 450, H = 415;
    RECT rcOwner = {};
    GetWindowRect(owner, &rcOwner);
    int x = rcOwner.left + ((rcOwner.right - rcOwner.left) - W) / 2;
    int y = rcOwner.top + ((rcOwner.bottom - rcOwner.top) - H) / 2;

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kCls, L"导出图片选项 — FlyLook",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, owner, nullptr, GetModuleHandleW(nullptr), &st);
    if (!dlg) return false;

    HFONT hFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    auto setFont = [&](HWND h) { if (h && hFont) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE); };
    HINSTANCE hi = GetModuleHandleW(nullptr);

    HWND lbl1 = CreateWindowW(L"STATIC", L"导出格式：", WS_CHILD | WS_VISIBLE, 22, 24, 96, 22, dlg, nullptr, hi, nullptr);
    st.hFmt = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                            120, 20, 286, 160, dlg, reinterpret_cast<HMENU>(101), hi, nullptr);
    SendMessageW(st.hFmt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"PNG（无损 · 保留透明通道）"));
    SendMessageW(st.hFmt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"JPEG（高清压缩 · 自动白底）"));
    SendMessageW(st.hFmt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"BMP（无损位图 · 自动白底）"));
    SendMessageW(st.hFmt, CB_SETCURSEL, st.opts.formatIdx, 0);

    HWND lblMode = CreateWindowW(L"STATIC", L"尺寸模式：", WS_CHILD | WS_VISIBLE, 22, 62, 96, 22, dlg, nullptr, hi, nullptr);
    st.hMode = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                             120, 58, 286, 160, dlg, reinterpret_cast<HMENU>(106), hi, nullptr);
    SendMessageW(st.hMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按原精度 / 1:1 原始像素导出"));
    SendMessageW(st.hMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按分辨率 (DPI) 导出（常规 72 DPI）"));
    SendMessageW(st.hMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按最大边长 (px) 导出（最高 12000）"));
    SendMessageW(st.hMode, CB_SETCURSEL, st.opts.sizeMode, 0);

    st.hDpiLbl = CreateWindowW(L"STATIC", L"分辨率 (DPI)：", WS_CHILD | WS_VISIBLE, 22, 102, 96, 22, dlg, nullptr, hi, nullptr);
    st.hDpiPreset = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                                  120, 98, 204, 200, dlg, reinterpret_cast<HMENU>(107), hi, nullptr);
    int matchedDpi = 0;
    for (int i = 0; i < static_cast<int>(ARRAYSIZE(kExportDpiLabels)); ++i) {
        SendMessageW(st.hDpiPreset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kExportDpiLabels[i]));
        if (kExportDpiPresets[i] == st.opts.dpi) matchedDpi = i;
    }
    SendMessageW(st.hDpiPreset, CB_SETCURSEL, matchedDpi, 0);
    st.hDpiEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"72",
                                  WS_CHILD | WS_VISIBLE | ES_NUMBER | WS_TABSTOP,
                                  332, 98, 74, 24, dlg, reinterpret_cast<HMENU>(108), hi, nullptr);
    wchar_t dpiBuf[32] = {};
    _snwprintf(dpiBuf, 31, L"%d", st.opts.dpi);
    SetWindowTextW(st.hDpiEdit, dpiBuf);

    st.hPxLbl = CreateWindowW(L"STATIC", L"最大边长：", WS_CHILD | WS_VISIBLE, 22, 142, 96, 22, dlg, nullptr, hi, nullptr);
    st.hPreset = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                               120, 138, 204, 260, dlg, reinterpret_cast<HMENU>(102), hi, nullptr);
    int matchedPreset = static_cast<int>(ARRAYSIZE(kExportSizePresets));
    for (int i = 0; i < static_cast<int>(ARRAYSIZE(kExportSizeLabels)); ++i) {
        SendMessageW(st.hPreset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kExportSizeLabels[i]));
        if (i < static_cast<int>(ARRAYSIZE(kExportSizePresets)) && kExportSizePresets[i] == st.opts.maxEdgePx) {
            matchedPreset = i;
        }
    }
    SendMessageW(st.hPreset, CB_SETCURSEL, matchedPreset, 0);
    st.hCustomPx = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"4096",
                                   WS_CHILD | WS_VISIBLE | ES_NUMBER | WS_TABSTOP,
                                   332, 138, 74, 24, dlg, reinterpret_cast<HMENU>(103), hi, nullptr);
    wchar_t pxBuf[32] = {};
    _snwprintf(pxBuf, 31, L"%d", st.opts.maxEdgePx);
    SetWindowTextW(st.hCustomPx, pxBuf);

    st.hCalcHint = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE, 120, 170, 290, 20, dlg, nullptr, hi, nullptr);

    st.hQualityLbl = CreateWindowW(L"STATIC", L"JPEG 精度：", WS_CHILD | WS_VISIBLE, 22, 204, 96, 22, dlg, nullptr, hi, nullptr);
    st.hQuality = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                                120, 200, 286, 200, dlg, reinterpret_cast<HMENU>(104), hi, nullptr);
    int matchedQ = 2;
    for (int i = 0; i < static_cast<int>(ARRAYSIZE(kExportQualityLabels)); ++i) {
        SendMessageW(st.hQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kExportQualityLabels[i]));
        if (kExportQualityPresets[i] == st.opts.jpegQuality) matchedQ = i;
    }
    SendMessageW(st.hQuality, CB_SETCURSEL, matchedQ, 0);
    bool isJpg = (st.opts.formatIdx == 1);
    EnableWindow(st.hQuality, isJpg);
    EnableWindow(st.hQualityLbl, isJpg);

    std::wstring extCheck = srcExt ? srcExt : L"";
    bool isDwg = (extCheck == L".dwg");
    bool hasDwgEngine = isDwg && !FindDwgVectorEnginePath().empty();
    bool isEmbedded = ((isDwg && !hasDwgEngine) || extCheck == L".dwf" || extCheck == L".cdr" ||
                       extCheck == L".sketch" || extCheck == L".fig" ||
                       extCheck == L".afdesign" || extCheck == L".afphoto" || extCheck == L".afpub");
    const wchar_t *tipTxt = hasDwgEngine
        ? L"🔒 纯本地处理 · 零上传\n✅ 已安装 DWG 矢量增强模块，将按所选 DPI/px 纯矢量导出"
        : (isEmbedded
            ? L"🔒 纯本地处理 · 零上传\n提示：当前格式仅内嵌预览图，放大导出不会提升清晰度"
            : L"🔒 纯本地处理 · 零上传\n矢量文件按所选 DPI/px 重新渲染，并写入真实 DPI 元数据");
    HWND lblTip = CreateWindowW(L"STATIC", tipTxt, WS_CHILD | WS_VISIBLE, 22, 240, 392, 36, dlg, nullptr, hi, nullptr);
    st.hOpenFolder = CreateWindowW(L"BUTTON", L"导出完成后打开所在文件夹", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
                                   22, 284, 202, 22, dlg, reinterpret_cast<HMENU>(105), hi, nullptr);
    if (st.opts.openFolder) SendMessageW(st.hOpenFolder, BM_SETCHECK, BST_CHECKED, 0);

    HWND btnDwgEng = nullptr;
    if (isDwg && !hasDwgEngine) {
        btnDwgEng = CreateWindowW(L"BUTTON", L"下载 DWG 矢量模块 (~32MB)", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                  232, 281, 176, 26, dlg, reinterpret_cast<HMENU>(109), hi, nullptr);
        setFont(btnDwgEng);
    }

    HWND btnOk = CreateWindowW(L"BUTTON", L"选择保存位置…", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                               200, 326, 122, 32, dlg, reinterpret_cast<HMENU>(IDOK), hi, nullptr);
    HWND btnCancel = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                   330, 326, 78, 32, dlg, reinterpret_cast<HMENU>(IDCANCEL), hi, nullptr);

    setFont(lbl1); setFont(st.hFmt);
    setFont(lblMode); setFont(st.hMode);
    setFont(st.hDpiLbl); setFont(st.hDpiPreset); setFont(st.hDpiEdit);
    setFont(st.hPxLbl); setFont(st.hPreset); setFont(st.hCustomPx);
    setFont(st.hCalcHint);
    setFont(st.hQualityLbl); setFont(st.hQuality);
    setFont(lblTip); setFont(st.hOpenFolder);
    setFont(btnOk); setFont(btnCancel);
    UpdateExportDlgCalcHint(&st);

    EnableWindow(owner, FALSE);
    MSG msg = {};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            SendMessageW(dlg, WM_CLOSE, 0, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(dlg, WM_COMMAND, IDOK, 0);
            continue;
        }
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    if (hFont) DeleteObject(hFont);

    if (st.opts.accepted) {
        g_lastExportOpts = st.opts;
        outOpts = st.opts;
        return true;
    }
    return false;
}

static bool EnsureDxfInfoLoaded(HWND hwnd, std::wstring *outLayersText = nullptr) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return false;
    if (!EnsureRenderDllLoaded() || !g_pfnGetDxfInfo) return false;
    std::wstring srcPath = g_v.current->filePath;
    std::wstring ext = LowerExt(srcPath);
    if (ext != L".dwg" && ext != L".dxf") return false;

    std::wstring dxfPath = srcPath;
    if (ext == L".dwg") {
        if (!GetOrConvertDwgDxfCached(srcPath, dxfPath)) {
            ShowViewerToast(hwnd, L"请先安装 DWG 矢量增强模块");
            return false;
        }
    }
    const int kBufCap = 262144;
    std::vector<wchar_t> buf(kBufCap, L'\0');
    int units = 0;
    double wl = 0, wb = 0, wr = 0, wt = 0;
    HRESULT hr = g_pfnGetDxfInfo(dxfPath.c_str(), &units, &wl, &wb, &wr, &wt, buf.data(), kBufCap);
    if (FAILED(hr)) return false;
    g_v.dxfCachedPath = dxfPath;
    g_v.dxfInfoForFile = srcPath;
    g_v.dxfInsUnits = units;
    g_v.dxfWorldL = wl; g_v.dxfWorldB = wb; g_v.dxfWorldR = wr; g_v.dxfWorldT = wt;
    g_v.dxfInfoValid = (wr > wl && wt > wb);
    if (outLayersText) *outLayersText = buf.data();
    return true;
}

struct DxfLayerRow {
    int id = 0;
    uint32_t rgb = 0xE8EDF5;
    uint32_t count = 0;
    bool hidden = false;
    std::wstring name;
};

struct DxfLayerDlgState {
    HWND viewerHwnd = nullptr;
    std::wstring dxfPath;
    std::vector<DxfLayerRow> allRows;
    std::vector<int> visibleIdx;
    HWND hSearch = nullptr;
    HWND hList = nullptr;
    HWND hInfo = nullptr;
    bool updatingChecks = false;
    HBRUSH hBg = nullptr;
    HBRUSH hEditBg = nullptr;
    HFONT hFont = nullptr;
    bool done = false;
};

static void ApplyDxfLayersLive(DxfLayerDlgState *st) {
    if (!st || !g_pfnSetDxfLayerHidden) return;
    std::vector<int> hiddenIds;
    int shownCount = 0;
    for (const auto &r : st->allRows) {
        if (r.hidden) hiddenIds.push_back(r.id);
        else ++shownCount;
    }
    g_pfnSetDxfLayerHidden(st->dxfPath.c_str(),
                           hiddenIds.empty() ? nullptr : hiddenIds.data(),
                           static_cast<int>(hiddenIds.size()));
    if (st->hInfo) {
        wchar_t ibuf[128] = {};
        _snwprintf(ibuf, 127, L"共 %zu 个图层 · 当前显示 %d 个（导出时自动同步）", st->allRows.size(), shownCount);
        SetWindowTextW(st->hInfo, ibuf);
    }
    // Re-render current viewer bitmap & clear vector tile instantly from cached DXF memory!
    if (st->viewerHwnd && IsWindow(st->viewerHwnd) && g_v.current && g_v.current->kind == PreviewContentKind::Visual && g_pfnRenderPreview) {
        ClearVectorTile();
        FlyPreviewResult nr = {};
        if (SUCCEEDED(g_pfnRenderPreview(st->dxfPath.c_str(), 2200, 0, &nr)) && nr.hBitmap) {
            if (g_v.current->visual.hBitmap) DeleteObject(g_v.current->visual.hBitmap);
            g_v.current->visual.hBitmap = nr.hBitmap;
            g_v.current->visual.renderedWidth = nr.renderedWidth;
            g_v.current->visual.renderedHeight = nr.renderedHeight;
            if (g_v.current->d2dBmp) { g_v.current->d2dBmp->Release(); g_v.current->d2dBmp = nullptr; }
            if (g_v.rt) g_v.current->d2dBmp = CreateD2DBitmapFromHBitmap(g_v.rt, nr.hBitmap, nr.hasTransparency != FALSE);
            ScheduleVectorRefineIfNeeded(st->viewerHwnd);
            InvalidateRect(st->viewerHwnd, nullptr, FALSE);
        }
    }
}

static void RefreshDxfLayerList(DxfLayerDlgState *st) {
    if (!st || !st->hList) return;
    wchar_t qbuf[128] = {};
    if (st->hSearch) GetWindowTextW(st->hSearch, qbuf, 127);
    std::wstring q = qbuf;
    for (auto &ch : q) ch = static_cast<wchar_t>(towlower(ch));

    st->updatingChecks = true;
    SendMessageW(st->hList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(st->hList);
    st->visibleIdx.clear();
    for (size_t i = 0; i < st->allRows.size(); ++i) {
        const auto &r = st->allRows[i];
        if (!q.empty()) {
            std::wstring nm = r.name;
            for (auto &ch : nm) ch = static_cast<wchar_t>(towlower(ch));
            if (nm.find(q) == std::wstring::npos) continue;
        }
        int row = static_cast<int>(st->visibleIdx.size());
        st->visibleIdx.push_back(static_cast<int>(i));
        LVITEMW lvi = {};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = row;
        lvi.iSubItem = 0;
        lvi.pszText = const_cast<wchar_t *>(r.hidden ? L"隐藏" : L"显示");
        ListView_InsertItem(st->hList, &lvi);
        ListView_SetItemText(st->hList, row, 1, const_cast<wchar_t *>(r.name.c_str()));
        wchar_t cbuf[32] = {};
        _snwprintf(cbuf, 31, L"%u", r.count);
        ListView_SetItemText(st->hList, row, 2, cbuf);
        ListView_SetCheckState(st->hList, row, r.hidden ? FALSE : TRUE);
    }
    SendMessageW(st->hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(st->hList, nullptr, TRUE);
    st->updatingChecks = false;
}

static LRESULT CALLBACK DxfLayerDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto *st = reinterpret_cast<DxfLayerDlgState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORDLG:
            if (st && st->hBg) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                SetTextColor(hdc, RGB(236, 240, 247));
                SetBkColor(hdc, RGB(24, 28, 36));
                return reinterpret_cast<LRESULT>(st->hBg);
            }
            break;
        case WM_CTLCOLOREDIT:
            if (st && st->hEditBg) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                SetTextColor(hdc, RGB(244, 247, 252));
                SetBkColor(hdc, RGB(34, 40, 52));
                return reinterpret_cast<LRESULT>(st->hEditBg);
            }
            break;
        case WM_NOTIFY: {
            auto *nm = reinterpret_cast<NMHDR *>(lParam);
            if (st && nm && nm->hwndFrom == st->hList && nm->code == LVN_ITEMCHANGED && !st->updatingChecks) {
                auto *lv = reinterpret_cast<NMLISTVIEW *>(lParam);
                if ((lv->uChanged & LVIF_STATE) && ((lv->uNewState ^ lv->uOldState) & LVIS_STATEIMAGEMASK)) {
                    int row = lv->iItem;
                    if (row >= 0 && row < static_cast<int>(st->visibleIdx.size())) {
                        BOOL checked = ((lv->uNewState & LVIS_STATEIMAGEMASK) >> 12) == 2;
                        auto &data = st->allRows[static_cast<size_t>(st->visibleIdx[row])];
                        data.hidden = !checked;
                        st->updatingChecks = true;
                        ListView_SetItemText(st->hList, row, 0, const_cast<wchar_t *>(data.hidden ? L"隐藏" : L"显示"));
                        st->updatingChecks = false;
                        ApplyDxfLayersLive(st);
                    }
                }
            }
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == 201 && code == EN_CHANGE) {
                RefreshDxfLayerList(st);
                return 0;
            }
            if (id == 202) { // 全显
                for (int idx : st->visibleIdx) st->allRows[static_cast<size_t>(idx)].hidden = false;
                RefreshDxfLayerList(st);
                ApplyDxfLayersLive(st);
                return 0;
            }
            if (id == 203) { // 全隐
                for (int idx : st->visibleIdx) st->allRows[static_cast<size_t>(idx)].hidden = true;
                RefreshDxfLayerList(st);
                ApplyDxfLayersLive(st);
                return 0;
            }
            if (id == 204) { // 仅看选中
                int sel = ListView_GetNextItem(st->hList, -1, LVNI_SELECTED);
                if (sel >= 0 && sel < static_cast<int>(st->visibleIdx.size())) {
                    int keepId = st->allRows[static_cast<size_t>(st->visibleIdx[sel])].id;
                    for (auto &r : st->allRows) r.hidden = (r.id != keepId);
                    RefreshDxfLayerList(st);
                    ApplyDxfLayersLive(st);
                }
                return 0;
            }
            if (id == 205) { // 反选
                for (int idx : st->visibleIdx) st->allRows[static_cast<size_t>(idx)].hidden = !st->allRows[static_cast<size_t>(idx)].hidden;
                RefreshDxfLayerList(st);
                ApplyDxfLayersLive(st);
                return 0;
            }
            if (id == IDOK || id == IDCANCEL) {
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st) st->done = true;
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void ShowDxfLayerPanelDialog(HWND hwnd) {
    std::wstring rawText;
    if (!EnsureDxfInfoLoaded(hwnd, &rawText) || rawText.empty()) {
        ShowViewerToast(hwnd, L"未读取到 CAD 图层信息");
        return;
    }
    DxfLayerDlgState st;
    st.viewerHwnd = hwnd;
    st.dxfPath = g_v.dxfCachedPath;
    size_t pos = 0;
    while (pos < rawText.size()) {
        size_t nl = rawText.find(L'\n', pos);
        if (nl == std::wstring::npos) nl = rawText.size();
        std::wstring line = rawText.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.empty()) continue;
        // id \t rgbHex \t count \t hidden \t name
        size_t t1 = line.find(L'\t');
        size_t t2 = (t1 != std::wstring::npos) ? line.find(L'\t', t1 + 1) : std::wstring::npos;
        size_t t3 = (t2 != std::wstring::npos) ? line.find(L'\t', t2 + 1) : std::wstring::npos;
        size_t t4 = (t3 != std::wstring::npos) ? line.find(L'\t', t3 + 1) : std::wstring::npos;
        if (t4 == std::wstring::npos) continue;
        DxfLayerRow row;
        row.id = _wtoi(line.substr(0, t1).c_str());
        row.rgb = static_cast<uint32_t>(wcstoul(line.substr(t1 + 1, t2 - t1 - 1).c_str(), nullptr, 16));
        row.count = static_cast<uint32_t>(wcstoul(line.substr(t2 + 1, t3 - t2 - 1).c_str(), nullptr, 10));
        row.hidden = (_wtoi(line.substr(t3 + 1, t4 - t3 - 1).c_str()) != 0);
        row.name = line.substr(t4 + 1);
        st.allRows.push_back(std::move(row));
    }
    std::sort(st.allRows.begin(), st.allRows.end(), [](const DxfLayerRow &a, const DxfLayerRow &b) {
        return a.count > b.count;
    });

    static bool reg = false;
    HINSTANCE hi = GetModuleHandleW(nullptr);
    if (!reg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DxfLayerDlgProc;
        wc.hInstance = hi;
        wc.lpszClassName = L"FlyLookDxfLayerDlg";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        RegisterClassW(&wc);
        reg = true;
    }

    st.hBg = CreateSolidBrush(RGB(24, 28, 36));
    st.hEditBg = CreateSolidBrush(RGB(34, 40, 52));
    st.hFont = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");

    int dlgW = 460, dlgH = 540;
    RECT prc = {}; GetWindowRect(hwnd, &prc);
    int dx = prc.right - dlgW - 24;
    int dy = prc.top + 56;
    if (dx < prc.left + 12) dx = prc.left + (prc.right - prc.left - dlgW) / 2;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"FlyLookDxfLayerDlg", L"CAD 图层管理（勾选 = 显示 · 实时同步导出）",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU, dx, dy, dlgW, dlgH, hwnd, nullptr, hi, &st);
    if (!dlg) { DeleteObject(st.hBg); DeleteObject(st.hEditBg); DeleteObject(st.hFont); return; }

    DWORD dwmDark = 1;
    DwmSetWindowAttribute(dlg, 20, &dwmDark, sizeof(dwmDark));

    auto setF = [&](HWND h) { if (h && st.hFont) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(st.hFont), TRUE); };
    HWND lbl = CreateWindowW(L"STATIC", L"搜索：", WS_CHILD | WS_VISIBLE, 14, 15, 44, 22, dlg, nullptr, hi, nullptr); setF(lbl);
    st.hSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
                                 58, 12, 382, 26, dlg, reinterpret_cast<HMENU>(201), hi, nullptr); setF(st.hSearch);

    st.hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                               WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP,
                               14, 48, 426, 376, dlg, nullptr, hi, nullptr);
    setF(st.hList);
    ListView_SetExtendedListViewStyle(st.hList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetBkColor(st.hList, RGB(30, 35, 45));
    ListView_SetTextBkColor(st.hList, RGB(30, 35, 45));
    ListView_SetTextColor(st.hList, RGB(236, 240, 247));

    LVCOLUMNW col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH;
    col.cx = 64; col.pszText = const_cast<wchar_t *>(L"👁 状态");
    ListView_InsertColumn(st.hList, 0, &col);
    col.cx = 270; col.pszText = const_cast<wchar_t *>(L"图层名称");
    ListView_InsertColumn(st.hList, 1, &col);
    col.cx = 72; col.pszText = const_cast<wchar_t *>(L"数量");
    ListView_InsertColumn(st.hList, 2, &col);

    st.hInfo = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE, 14, 434, 426, 20, dlg, nullptr, hi, nullptr); setF(st.hInfo);
    HWND b1 = CreateWindowW(L"BUTTON", L"全显",     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 14,  462, 72, 30, dlg, reinterpret_cast<HMENU>(202), hi, nullptr); setF(b1);
    HWND b2 = CreateWindowW(L"BUTTON", L"全隐",     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 92,  462, 72, 30, dlg, reinterpret_cast<HMENU>(203), hi, nullptr); setF(b2);
    HWND b3 = CreateWindowW(L"BUTTON", L"仅看选中", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 170, 462, 86, 30, dlg, reinterpret_cast<HMENU>(204), hi, nullptr); setF(b3);
    HWND b4 = CreateWindowW(L"BUTTON", L"反选",     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 262, 462, 72, 30, dlg, reinterpret_cast<HMENU>(205), hi, nullptr); setF(b4);
    HWND b5 = CreateWindowW(L"BUTTON", L"完成",     WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 360, 462, 80, 30, dlg, reinterpret_cast<HMENU>(IDOK), hi, nullptr); setF(b5);

    RefreshDxfLayerList(&st);
    int shownCount = 0;
    for (const auto &r : st.allRows) if (!r.hidden) ++shownCount;
    wchar_t ibuf[128] = {};
    _snwprintf(ibuf, 127, L"共 %zu 个图层 · 当前显示 %d 个（导出时自动同步）", st.allRows.size(), shownCount);
    SetWindowTextW(st.hInfo, ibuf);

    EnableWindow(hwnd, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
    MSG msg = {};
    while (!st.done && IsWindow(dlg) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(hwnd, TRUE);
    SetForegroundWindow(hwnd);
    DeleteObject(st.hBg);
    DeleteObject(st.hEditBg);
    DeleteObject(st.hFont);
}

struct ExportCropRect {
    float nx = 0.0f, ny = 0.0f, nw = 1.0f, nh = 1.0f;
};

static bool ExportCurrentImageToFile(HWND hwnd, const ExportCropRect *crop = nullptr) {
    if (!g_v.current) return false;
    bool isOverview = (g_v.current->kind == PreviewContentKind::PdfOrganizer);
    if (g_v.current->kind != PreviewContentKind::Visual && !isOverview) return false;
    std::wstring srcPath = isOverview ? g_v.pdfOrgPath : g_v.current->filePath;
    if (srcPath.empty()) return false;
    if (!EnsureRenderDllLoaded() || !g_pfnRenderPreview) return false;

    std::wstring srcExtForTip = LowerExt(srcPath);
    double pageWMm = (!isOverview && g_v.current) ? static_cast<double>(g_v.current->visual.pageWidthMm) : 0.0;
    double pageHMm = (!isOverview && g_v.current) ? static_cast<double>(g_v.current->visual.pageHeightMm) : 0.0;
    if (crop) {
        if (crop->nw > 0.00001f && crop->nh > 0.00001f) {
            if (pageWMm > 0.5 && pageHMm > 0.5) {
                pageWMm *= static_cast<double>(crop->nw);
                pageHMm *= static_cast<double>(crop->nh);
            }
        }
    }
    ExportImageOptions opts;
    if (!ShowExportImageOptionsDialog(hwnd, srcExtForTip.c_str(), pageWMm, pageHMm, opts)) return false;

    int pageIdx = isOverview ? std::max(0, g_v.pdfSelectedCard) : std::max(0, g_v.currentPage);
    int renderPage = pageIdx;
    if (g_v.pdfCardsEditable && pageIdx >= 0 && pageIdx < static_cast<int>(g_v.pdfCards.size()) &&
        _wcsicmp(g_v.pdfOrgPath.c_str(), srcPath.c_str()) == 0) {
        const auto &card = g_v.pdfCards[pageIdx];
        if (!card.sourcePdfPath.empty()) srcPath = card.sourcePdfPath;
        renderPage = card.origPageIdx;
    }

    const wchar_t *defExt = (opts.formatIdx == 1) ? L".jpg" : (opts.formatIdx == 2 ? L".bmp" : L".png");
    const wchar_t *defExtNoDot = (opts.formatIdx == 1) ? L"jpg" : (opts.formatIdx == 2 ? L"bmp" : L"png");
    std::wstring extLower = LowerExt(srcPath);
    int pageCount = isOverview ? static_cast<int>(g_v.pdfCards.size())
                               : std::max(static_cast<int>(g_v.pdfCards.size()),
                                          std::max(g_v.current->visual.pageCount, (extLower == L".ai") ? g_v.aiKnownPageCount : 1));
    size_t dot = srcPath.find_last_of(L'.');
    std::wstring stem = (dot != std::wstring::npos) ? srcPath.substr(0, dot) : srcPath;
    std::wstring defName = (pageCount > 1)
                               ? (stem + L"_p" + std::to_wstring(pageIdx + 1) + defExt)
                               : (stem + defExt);

    wchar_t fileBuf[MAX_PATH * 2] = {};
    wcsncpy(fileBuf, defName.c_str(), ARRAYSIZE(fileBuf) - 1);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"PNG 图片 (*.png)\0*.png\0JPEG 图片 (*.jpg)\0*.jpg;*.jpeg\0BMP 位图 (*.bmp)\0*.bmp\0\0";
    ofn.nFilterIndex = static_cast<DWORD>(opts.formatIdx + 1);
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = ARRAYSIZE(fileBuf);
    ofn.lpstrDefExt = defExtNoDot;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return false;

    std::wstring dstPath = fileBuf;
    std::wstring outExt = LowerExt(dstPath);
    GUID containerGuid = GUID_ContainerFormatPng;
    bool isJpeg = false;
    bool isBmp = false;
    if (outExt == L".jpg" || outExt == L".jpeg") {
        containerGuid = GUID_ContainerFormatJpeg;
        isJpeg = true;
    } else if (outExt == L".bmp") {
        containerGuid = GUID_ContainerFormatBmp;
        isBmp = true;
    } else if (outExt != L".png") {
        if (ofn.nFilterIndex == 2) {
            containerGuid = GUID_ContainerFormatJpeg; isJpeg = true; dstPath += L".jpg";
        } else if (ofn.nFilterIndex == 3) {
            containerGuid = GUID_ContainerFormatBmp; isBmp = true; dstPath += L".bmp";
        } else {
            dstPath += L".png";
        }
    }

    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::wstring renderPath = srcPath;
    if (LowerExt(srcPath) == L".dwg") {
        std::wstring cachedDxf;
        if (GetOrConvertDwgDxfCached(srcPath, cachedDxf)) {
            renderPath = cachedDxf;
        }
    }
    int targetMaxPx = opts.maxEdgePx;
    double targetDpi = 72.0;
    if (opts.sizeMode == 0) {
        // Native 1:1 precision: 0 for raster/PSD/images, 72 DPI for physical vector docs
        if (pageWMm > 0.5 && pageHMm > 0.5) {
            targetMaxPx = std::max(64, std::min(12000, static_cast<int>(std::lround(std::max(pageWMm, pageHMm) / 25.4 * 72.0))));
            targetDpi = 72.0;
        } else {
            targetMaxPx = 0;
            targetDpi = 72.0;
        }
    } else if (opts.sizeMode == 1) {
        targetDpi = static_cast<double>(std::max(36, std::min(1200, opts.dpi)));
        if (pageWMm > 0.5 && pageHMm > 0.5) {
            targetMaxPx = std::max(64, std::min(12000, static_cast<int>(std::lround(std::max(pageWMm, pageHMm) / 25.4 * targetDpi))));
        } else {
            targetMaxPx = 0; // raster keeps native pixels and stamps requested DPI metadata
        }
    } else {
        targetMaxPx = std::max(256, std::min(12000, opts.maxEdgePx));
        if (pageWMm > 0.5 && pageHMm > 0.5) {
            targetDpi = std::max(1.0, static_cast<double>(targetMaxPx) / (std::max(pageWMm, pageHMm) / 25.4));
        }
    }

    FlyPreviewResult r = {};
    bool usedVecCrop = false;
    if (crop && g_pfnRenderVectorRegion && crop->nw > 0.00001f && crop->nh > 0.00001f) {
        std::wstring rExt = LowerExt(renderPath);
        if (rExt == L".pdf" || rExt == L".ai" || rExt == L".svg" || rExt == L".dxf") {
            // Use exact rendered pixel dimensions so normalized crop fractions map 1:1 to true visual aspect ratio!
            double refFullW = (!isOverview && g_v.current && g_v.current->visual.renderedWidth > 0)
                                  ? static_cast<double>(g_v.current->visual.renderedWidth)
                                  : ((pageWMm > 0.5 && crop->nw > 0.00001f) ? (pageWMm / static_cast<double>(crop->nw)) : 1.0);
            double refFullH = (!isOverview && g_v.current && g_v.current->visual.renderedHeight > 0)
                                  ? static_cast<double>(g_v.current->visual.renderedHeight)
                                  : ((pageHMm > 0.5 && crop->nh > 0.00001f) ? (pageHMm / static_cast<double>(crop->nh)) : 1.0);
            double aspect = (static_cast<double>(crop->nw) * refFullW) /
                            std::max(1e-6, static_cast<double>(crop->nh) * refFullH);
            int maxEdge = targetMaxPx > 0 ? targetMaxPx : 2400;
            int outW = maxEdge;
            int outH = maxEdge;
            if (aspect >= 1.0) outH = std::max(16, static_cast<int>(std::lround(maxEdge / aspect)));
            else outW = std::max(16, static_cast<int>(std::lround(maxEdge * aspect)));
            if (SUCCEEDED(g_pfnRenderVectorRegion(renderPath.c_str(), renderPage,
                                                  crop->nx, crop->ny, crop->nw, crop->nh,
                                                  outW, outH, &r.hBitmap)) && r.hBitmap) {
                usedVecCrop = true;
            }
        }
    }
    if (!usedVecCrop) {
        if (FAILED(g_pfnRenderPreview(renderPath.c_str(), targetMaxPx, renderPage, &r)) || !r.hBitmap) {
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            ShowViewerToast(hwnd, L"导出图片失败：无法渲染当前页面");
            return false;
        }
    }

    bool ok = false;
    int outW = 0, outH = 0;
    BITMAP bm = {};
    if (GetObjectW(r.hBitmap, sizeof(bm), &bm) > 0 && bm.bmWidth > 0 && bm.bmHeight != 0) {
        int w = bm.bmWidth;
        int h = (bm.bmHeight < 0) ? -bm.bmHeight : bm.bmHeight;
        outW = w; outH = h;
        UINT stride = static_cast<UINT>(w) * 4u;
        size_t pxBytes = static_cast<size_t>(stride) * static_cast<size_t>(h);
        std::vector<uint8_t> px(pxBytes);

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = -h; // top-down DIB matches WIC row order
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        bmi.bmiHeader.biSizeImage = static_cast<DWORD>(pxBytes);

        HDC hdc = GetDC(nullptr);
        int got = GetDIBits(hdc, r.hBitmap, 0, static_cast<UINT>(h), px.data(), &bmi, DIB_RGB_COLORS);
        ReleaseDC(nullptr, hdc);

        if (got > 0) {
            bool keepAlpha = (!isJpeg && !isBmp && r.hasTransparency);
            const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
            if (!keepAlpha) {
                if (r.hasTransparency) {
                    for (size_t i = 0; i < n; ++i) {
                        uint32_t a = px[i * 4 + 3];
                        uint32_t inv = 255u - a;
                        px[i * 4 + 0] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 0] + inv));
                        px[i * 4 + 1] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 1] + inv));
                        px[i * 4 + 2] = static_cast<uint8_t>(std::min<uint32_t>(255u, px[i * 4 + 2] + inv));
                        px[i * 4 + 3] = 255u;
                    }
                } else {
                    for (size_t i = 0; i < n; ++i) px[i * 4 + 3] = 255u;
                }
            }

            IWICImagingFactory *wic = nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) && wic) {
                IWICBitmap *wb = nullptr;
                WICPixelFormatGUID srcFmt = keepAlpha ? GUID_WICPixelFormat32bppPBGRA : GUID_WICPixelFormat32bppBGRA;
                if (SUCCEEDED(wic->CreateBitmapFromMemory(static_cast<UINT>(w), static_cast<UINT>(h),
                                                          srcFmt, stride, static_cast<UINT>(pxBytes), px.data(), &wb)) && wb) {
                    IWICBitmapSource *src = wb;
                    IWICBitmapClipper *clipper = nullptr;
                    if (crop && !usedVecCrop && crop->nw > 0.00001f && crop->nh > 0.00001f) {
                        WICRect wr = {};
                        wr.X = std::max(0, std::min(w - 1, static_cast<int>(std::lround(crop->nx * w))));
                        wr.Y = std::max(0, std::min(h - 1, static_cast<int>(std::lround(crop->ny * h))));
                        wr.Width = std::max(1, std::min(w - wr.X, static_cast<int>(std::lround(crop->nw * w))));
                        wr.Height = std::max(1, std::min(h - wr.Y, static_cast<int>(std::lround(crop->nh * h))));
                        if (SUCCEEDED(wic->CreateBitmapClipper(&clipper)) && SUCCEEDED(clipper->Initialize(src, &wr))) {
                            src = clipper;
                        }
                    }
                    IWICBitmapFlipRotator *rot = nullptr;
                    IWICBitmapFlipRotator *flip = nullptr;
                    int rotDeg = isOverview ? 0 : g_v.viewRotateDeg;
                    if (g_v.pdfCardsEditable && pageIdx >= 0 && pageIdx < static_cast<int>(g_v.pdfCards.size()) &&
                        _wcsicmp(g_v.pdfOrgPath.c_str(), (isOverview ? g_v.pdfOrgPath : g_v.current->filePath).c_str()) == 0) {
                        rotDeg = (rotDeg + g_v.pdfCards[pageIdx].rotateDeg) % 360;
                    }
                    rotDeg = ((rotDeg % 360) + 360) % 360;
                    if (rotDeg != 0) {
                        WICBitmapTransformOptions opt = WICBitmapTransformRotate0;
                        if (rotDeg == 90) opt = WICBitmapTransformRotate90;
                        else if (rotDeg == 180) opt = WICBitmapTransformRotate180;
                        else if (rotDeg == 270) opt = WICBitmapTransformRotate270;
                        if (SUCCEEDED(wic->CreateBitmapFlipRotator(&rot)) && SUCCEEDED(rot->Initialize(src, opt))) {
                            src = rot;
                        }
                    }
                    if (!isOverview && (g_v.viewFlipH || g_v.viewFlipV)) {
                        UINT fopt = WICBitmapTransformRotate0;
                        if (g_v.viewFlipH) fopt |= WICBitmapTransformFlipHorizontal;
                        if (g_v.viewFlipV) fopt |= WICBitmapTransformFlipVertical;
                        if (SUCCEEDED(wic->CreateBitmapFlipRotator(&flip)) &&
                            SUCCEEDED(flip->Initialize(src, static_cast<WICBitmapTransformOptions>(fopt)))) {
                            src = flip;
                        }
                    }

                    UINT fw = 0, fh = 0;
                    if (SUCCEEDED(src->GetSize(&fw, &fh)) && fw > 0 && fh > 0) {
                        outW = static_cast<int>(fw);
                        outH = static_cast<int>(fh);
                    }

                    IWICFormatConverter *conv = nullptr;
                    WICPixelFormatGUID encFmt = (isJpeg || isBmp) ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
                    if (SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
                        SUCCEEDED(conv->Initialize(src, encFmt, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
                        src = conv;
                    }

                    IWICStream *stream = nullptr;
                    IWICBitmapEncoder *enc = nullptr;
                    IWICBitmapFrameEncode *frame = nullptr;
                    IPropertyBag2 *props = nullptr;
                    if (SUCCEEDED(wic->CreateStream(&stream)) &&
                        SUCCEEDED(stream->InitializeFromFilename(dstPath.c_str(), GENERIC_WRITE)) &&
                        SUCCEEDED(wic->CreateEncoder(containerGuid, nullptr, &enc)) &&
                        SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
                        SUCCEEDED(enc->CreateNewFrame(&frame, &props))) {
                        if (isJpeg && props) {
                            PROPBAG2 opt = {};
                            opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
                            VARIANT var = {};
                            var.vt = VT_R4;
                            var.fltVal = static_cast<float>(std::max(1, std::min(100, opts.jpegQuality))) / 100.0f;
                            props->Write(1, &opt, &var);
                        }
                        if (SUCCEEDED(frame->Initialize(props))) {
                            frame->SetResolution(targetDpi, targetDpi);
                            WICPixelFormatGUID outFmt = encFmt;
                            frame->SetPixelFormat(&outFmt);
                            if (SUCCEEDED(frame->WriteSource(src, nullptr)) &&
                                SUCCEEDED(frame->Commit()) &&
                                SUCCEEDED(enc->Commit())) {
                                ok = true;
                            }
                        }
                    }
                    if (props) props->Release();
                    if (frame) frame->Release();
                    if (enc) enc->Release();
                    if (stream) stream->Release();
                    if (conv) conv->Release();
                    if (clipper) clipper->Release();
                    if (flip) flip->Release();
                    if (rot) rot->Release();
                    wb->Release();
                }
                wic->Release();
            }
        }
    }
    DeleteObject(r.hBitmap);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));

    if (ok) {
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        std::wstring szText;
        if (GetFileAttributesExW(dstPath.c_str(), GetFileExInfoStandard, &fad)) {
            ULARGE_INTEGER u = {}; u.LowPart = fad.nFileSizeLow; u.HighPart = fad.nFileSizeHigh;
            szText = FormatFileSizeW(u.QuadPart);
        }
        size_t sl = dstPath.find_last_of(L"\\/");
        std::wstring fname = (sl != std::wstring::npos) ? dstPath.substr(sl + 1) : dstPath;
        wchar_t dimBuf[64] = {};
        _snwprintf(dimBuf, 63, L"%d×%d", outW, outH);
        std::wstring msg = L"已导出：" + fname + L" (" + dimBuf + (szText.empty() ? L"" : (L" · " + szText)) + L")";
        ShowViewerToast(hwnd, msg.c_str());
        if (opts.openFolder) {
            std::wstring arg = L"/select,\"" + dstPath + L"\"";
            ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        }
    } else {
        ShowViewerToast(hwnd, L"导出图片失败");
    }
    return ok;
}

static void ToggleAllPagesOverviewMode() {
    if (!g_v.current) return;
    if (g_v.current->kind == PreviewContentKind::PdfOrganizer) {
        bool hasVisualBack = false;
        if (hasVisualBack) {
            GoBackNav();
        } else if (!g_v.pdfCards.empty()) {
            int idx = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
            SelectDeckCardAndLoad(idx);
        }
        return;
    }
    if (g_v.current->kind == PreviewContentKind::Visual) {
        std::wstring ext = LowerExt(g_v.current->filePath);
        int pc = std::max(static_cast<int>(g_v.pdfCards.size()),
                          std::max(g_v.current->visual.pageCount, (ext == L".ai") ? g_v.aiKnownPageCount : 1));
        if (pc > 1) EnterPdfOrganizer(g_v.current->filePath, pc);
    }
}

static void ShowViewerContextMenu(HWND hwnd, POINT clientPt) {
    if (!g_v.current) return;
    float dx = g_v.Dip(clientPt.x), dy = g_v.Dip(clientPt.y);

    enum CtxCmd : UINT {
        CMD_COPY_IMG = 5001,
        CMD_EXPORT_IMG,
        CMD_TOGGLE_FIT,
        CMD_ROT_L,
        CMD_ROT_R,
        CMD_FLIP_H,
        CMD_FLIP_V,
        CMD_RESET_XFORM,
        CMD_TOGGLE_OVERVIEW,
        CMD_TOGGLE_SIDEBAR,
        CMD_PDF_MERGE,
        CMD_PDF_ROT_CW,
        CMD_PDF_ROT_CCW,
        CMD_PDF_DEL,
        CMD_PDF_UNDO,
        CMD_PDF_REDO,
        CMD_PDF_SAVE_AS,
        CMD_PDF_SAVE_OVERWRITE,
        CMD_AI_TO_PDF,
        CMD_OPEN_EXT,
        CMD_LOCATE_FILE,
        CMD_COPY_PATH,
        CMD_OPEN_SETTINGS
    };

    int hitAct = 0; bool inSb = false;
    int targetCard = HitTestPdfCardDip(dx, dy, hitAct, inSb);
    if (targetCard < 0 && g_v.pdfCardsEditable && !g_v.pdfCards.empty()) {
        targetCard = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
    }

    bool isVisual = (g_v.current->kind == PreviewContentKind::Visual);
    bool isOverview = (g_v.current->kind == PreviewContentKind::PdfOrganizer);
    bool isFolder = (g_v.current->kind == PreviewContentKind::FolderGrid);
    std::wstring primaryPath = !g_v.pdfOrgPath.empty() ? g_v.pdfOrgPath : g_v.current->filePath;
    std::wstring ext = LowerExt(primaryPath);
    bool isPdfFile = (ext == L".pdf");
    int knownPages = isOverview ? static_cast<int>(g_v.pdfCards.size())
                                : std::max(static_cast<int>(g_v.pdfCards.size()),
                                           std::max(g_v.current->visual.pageCount, (ext == L".ai") ? g_v.aiKnownPageCount : 1));

    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    bool hasTopGroup = false;
    if (isVisual) {
        AppendMenuW(hMenu, MF_STRING, CMD_COPY_IMG, L"复制图片到剪贴板\tCtrl+C");
        AppendMenuW(hMenu, MF_STRING, CMD_EXPORT_IMG, L"导出为图片…\tCtrl+E");
        AppendMenuW(hMenu, MF_STRING, CMD_TOGGLE_FIT, g_v.fitMode ? L"1:1 原始比例\t1" : L"适应窗口\t0");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hMenu, MF_STRING, CMD_ROT_L, L"向左旋转 90°\tL");
        AppendMenuW(hMenu, MF_STRING, CMD_ROT_R, L"向右旋转 90°\tR");
        AppendMenuW(hMenu, MF_STRING | (g_v.viewFlipH ? MF_CHECKED : 0), CMD_FLIP_H, L"水平镜像\tH");
        AppendMenuW(hMenu, MF_STRING | (g_v.viewFlipV ? MF_CHECKED : 0), CMD_FLIP_V, L"垂直镜像\tV");
        if (g_v.viewRotateDeg != 0 || g_v.viewFlipH || g_v.viewFlipV) {
            AppendMenuW(hMenu, MF_STRING, CMD_RESET_XFORM, L"重置旋转与镜像");
        }
        hasTopGroup = true;
    }

    if ((isVisual || isOverview) && knownPages > 1) {
        if (hasTopGroup) AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        if (isOverview) {
            AppendMenuW(hMenu, MF_STRING, CMD_EXPORT_IMG, L"导出当前选中页为图片…\tCtrl+E");
        }
        AppendMenuW(hMenu, MF_STRING, CMD_TOGGLE_OVERVIEW, isOverview ? L"返回单页高清视图\tG" : L"切换到总览视图\tG");
        if (isVisual) {
            AppendMenuW(hMenu, MF_STRING, CMD_TOGGLE_SIDEBAR, g_v.sidebarOpen ? L"收起页面侧边栏" : L"展开页面侧边栏");
        }
        hasTopGroup = true;
    }

    if (isPdfFile && (isVisual || isOverview)) {
        if (hasTopGroup) AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hMenu, MF_STRING, CMD_PDF_MERGE, L"合并其他 PDF 到当前文档…");
        if (g_v.pdfCardsEditable && !g_v.pdfCards.empty()) {
            if (targetCard >= 0 && targetCard < static_cast<int>(g_v.pdfCards.size())) {
                wchar_t lblCw[64] = {}, lblCcw[64] = {}, lblDel[64] = {};
                _snwprintf(lblCw,  63, L"顺时针旋转第 %d 页 (90°)", targetCard + 1);
                _snwprintf(lblCcw, 63, L"逆时针旋转第 %d 页 (90°)", targetCard + 1);
                _snwprintf(lblDel, 63, L"删除第 %d 页", targetCard + 1);
                AppendMenuW(hMenu, MF_STRING, CMD_PDF_ROT_CW,  lblCw);
                AppendMenuW(hMenu, MF_STRING, CMD_PDF_ROT_CCW, lblCcw);
                AppendMenuW(hMenu, MF_STRING | (g_v.pdfCards.size() <= 1 ? MF_GRAYED : 0), CMD_PDF_DEL, lblDel);
            }
            if (!g_v.pdfUndoStack.empty()) {
                AppendMenuW(hMenu, MF_STRING, CMD_PDF_UNDO, L"撤销上一步页面操作\tCtrl+Z");
            }
            if (!g_v.pdfRedoStack.empty()) {
                AppendMenuW(hMenu, MF_STRING, CMD_PDF_REDO, L"重做上一步页面操作\tCtrl+Y");
            }
            AppendMenuW(hMenu, MF_STRING, CMD_PDF_SAVE_AS, L"无损另存为 PDF…");
            if (g_v.pdfDirty) {
                AppendMenuW(hMenu, MF_STRING, CMD_PDF_SAVE_OVERWRITE, L"无损覆盖保存当前 PDF");
            }
        }
        hasTopGroup = true;
    }

    if (ext == L".ai" && (isVisual || isOverview)) {
        if (hasTopGroup) AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(hMenu, MF_STRING, CMD_AI_TO_PDF, L"无损转为 PDF 导出…");
        hasTopGroup = true;
    }

    if (hasTopGroup) AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_OPEN_EXT, isFolder ? L"在资源管理器中打开目录\tEnter" : L"用默认程序外部打开\tEnter");
    if (!isFolder) {
        AppendMenuW(hMenu, MF_STRING, CMD_LOCATE_FILE, L"在资源管理器中定位文件");
    }
    AppendMenuW(hMenu, MF_STRING, CMD_COPY_PATH, L"复制文件路径");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, CMD_OPEN_SETTINGS, L"打开 FlyLook 偏好设置");

    POINT screenPt = clientPt;
    ClientToScreen(hwnd, &screenPt);
    UINT cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, hwnd, nullptr);
    DestroyMenu(hMenu);

    switch (cmd) {
        case CMD_COPY_IMG:
            CopyCurrentBitmapToClipboard(hwnd);
            break;
        case CMD_EXPORT_IMG:
            ExportCurrentImageToFile(hwnd);
            break;
        case CMD_TOGGLE_FIT:
            g_v.fitMode = !g_v.fitMode;
            g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
            g_v.panX = 0.0; g_v.panY = 0.0;
            if (!g_v.fitMode) MaybeTriggerLazyFullPrecision();
            ScheduleVectorRefineIfNeeded(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_ROT_L:
            g_v.viewRotateDeg = (g_v.viewRotateDeg + 270) % 360;
            g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_ROT_R:
            g_v.viewRotateDeg = (g_v.viewRotateDeg + 90) % 360;
            g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_FLIP_H:
            g_v.viewFlipH = !g_v.viewFlipH; ClearVectorTile();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_FLIP_V:
            g_v.viewFlipV = !g_v.viewFlipV; ClearVectorTile();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_RESET_XFORM:
            g_v.viewRotateDeg = 0; g_v.viewFlipH = false; g_v.viewFlipV = false;
            g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_TOGGLE_OVERVIEW:
            ToggleAllPagesOverviewMode();
            break;
        case CMD_TOGGLE_SIDEBAR:
            g_v.sidebarOpen = !g_v.sidebarOpen;
            g_v.sidebarUserClosed = !g_v.sidebarOpen;
            if (g_v.sidebarOpen) g_v.sidebarPendingScrollToSel = true;
            ClampPanToStage(hwnd);
            ScheduleVectorRefineIfNeeded(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        case CMD_PDF_MERGE:
            PickAndMergePdfsDialog(hwnd);
            break;
        case CMD_PDF_ROT_CW:
            if (targetCard >= 0) RotatePdfCardAt(hwnd, targetCard, +90);
            break;
        case CMD_PDF_ROT_CCW:
            if (targetCard >= 0) RotatePdfCardAt(hwnd, targetCard, -90);
            break;
        case CMD_PDF_DEL:
            if (targetCard >= 0) DeletePdfCardAt(hwnd, targetCard);
            break;
        case CMD_PDF_UNDO:
            UndoPdfOrgAction(hwnd);
            break;
        case CMD_PDF_REDO:
            RedoPdfOrgAction(hwnd);
            break;
        case CMD_PDF_SAVE_AS:
            SavePdfOrganizer(hwnd, true);
            break;
        case CMD_PDF_SAVE_OVERWRITE:
            SavePdfOrganizer(hwnd, false);
            break;
        case CMD_AI_TO_PDF:
            ExportAiToPdfLossless(hwnd, primaryPath);
            break;
        case CMD_OPEN_EXT:
            if (!g_v.current->filePath.empty()) {
                ShellExecuteW(nullptr, L"open", g_v.current->filePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                if (!isOverview) CloseViewer(hwnd);
            }
            break;
        case CMD_LOCATE_FILE:
            if (!g_v.current->filePath.empty()) {
                std::wstring arg = L"/select,\"" + g_v.current->filePath + L"\"";
                ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
            }
            break;
        case CMD_COPY_PATH:
            if (!g_v.current->filePath.empty() && CopyTextToClipboard(hwnd, g_v.current->filePath)) {
                ShowViewerToast(hwnd, L"已复制文件路径到剪贴板");
            }
            break;
        case CMD_OPEN_SETTINGS:
            LaunchOrFocusSettingsWindow();
            break;
    }
}

static LRESULT CALLBACK ViewerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
        auto *st = cs ? static_cast<ViewerState *>(cs->lpCreateParams) : nullptr;
        if (st) {
            st->hwnd = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    ViewerState *wndState = GetViewerState(hwnd);
    if (!wndState) return DefWindowProcW(hwnd, msg, wParam, lParam);
    ScopedViewerBind viewerBind(wndState);

    switch (msg) {
        case WM_CREATE: {
            g_v.hwnd = hwnd;
            g_hookViewerHwnd = hwnd;
            HMODULE hU32 = GetModuleHandleW(L"user32.dll");
            using PFN_GetDpi = UINT (WINAPI *)(HWND);
            auto pfnDpi = hU32 ? reinterpret_cast<PFN_GetDpi>(GetProcAddress(hU32, "GetDpiForWindow")) : nullptr;
            g_v.dpi = pfnDpi ? pfnDpi(hwnd) : 96;
            if (g_v.dpi < 96) g_v.dpi = 96;
            SyncViewerTheme(hwnd);
            DWORD corner = 2;
            DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));
            DragAcceptFiles(hwnd, TRUE);
            return 0;
        }
        case WM_DROPFILES: {
            HDROP hDrop = reinterpret_cast<HDROP>(wParam);
            UINT cnt = DragQueryFileW(hDrop, 0xFFFFFFFFu, nullptr, 0);
            std::vector<std::wstring> allDropped, pdfDropped;
            for (UINT i = 0; i < cnt; ++i) {
                UINT len = DragQueryFileW(hDrop, i, nullptr, 0);
                if (len == 0) continue;
                std::wstring p(len, L'\0');
                DragQueryFileW(hDrop, i, &p[0], len + 1);
                allDropped.push_back(p);
                if (LowerExt(p) == L".pdf") pdfDropped.push_back(p);
            }
            DragFinish(hDrop);

            bool curIsPdf = (g_v.current &&
                             (g_v.current->kind == PreviewContentKind::Visual || g_v.current->kind == PreviewContentKind::PdfOrganizer) &&
                             LowerExt(!g_v.pdfOrgPath.empty() ? g_v.pdfOrgPath : g_v.current->filePath) == L".pdf");
            if (curIsPdf && !pdfDropped.empty()) {
                std::sort(pdfDropped.begin(), pdfDropped.end(), [](const std::wstring &a, const std::wstring &b) {
                    return StrCmpLogicalW(a.c_str(), b.c_str()) < 0;
                });
                AppendPdfsToCurrentDeck(hwnd, pdfDropped);
            } else if (!allDropped.empty()) {
                if (ConfirmSaveDirtyPdfBeforeLeave(hwnd)) {
                    g_v.ctx.selectedPath = allDropped[0];
                    g_v.ctx.siblings = {allDropped[0]};
                    g_v.ctx.selectedIndex = 0;
                    StartLoadFile(allDropped[0], 0);
                    StartAsyncSiblingScan(allDropped[0], g_v.generation);
                }
            }
            return 0;
        }
        case WM_NCCALCSIZE:
            if (wParam == TRUE) return 0;
            break;
        case WM_NCHITTEST: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);
            RECT rc = {}; GetClientRect(hwnd, &rc);
            const int b = g_v.Px(6);
            if (!IsZoomed(hwnd)) {
                bool L = pt.x < b, R = pt.x >= rc.right - b, T = pt.y < b, B = pt.y >= rc.bottom - b;
                if (T && L) return HTTOPLEFT;
                if (T && R) return HTTOPRIGHT;
                if (B && L) return HTBOTTOMLEFT;
                if (B && R) return HTBOTTOMRIGHT;
                if (L) return HTLEFT;
                if (R) return HTRIGHT;
                if (T) return HTTOP;
                if (B) return HTBOTTOM;
            }
            float dx = g_v.Dip(pt.x), dy = g_v.Dip(pt.y);
            if (dy < 44.0f && HitTestButtonsDip(dx, dy) == 0) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            BeginPaint(hwnd, &ps);
            PaintViewerD2D(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wParam == kTimerShimmerId && g_v.upgradingToHd) {
                g_v.shimmerPhase++;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (wParam == kTimerFolderFlushId) {
                KillTimer(hwnd, kTimerFolderFlushId);
                if (g_v.folderDirty) { g_v.folderDirty = false; InvalidateRect(hwnd, nullptr, FALSE); }
            } else if (wParam == kTimerVectorRefineId) {
                KillTimer(hwnd, kTimerVectorRefineId);
                TriggerVectorRegionRender(hwnd);
            } else if (wParam == kTimerViewerToastId) {
                KillTimer(hwnd, kTimerViewerToastId);
                g_v.viewerToast.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_APP_THEME_CHANGED:
            SyncViewerTheme(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_APP_SIBLINGS_READY: {
            auto *sr = reinterpret_cast<SiblingScanResult *>(lParam);
            if (sr) {
                if (g_v.current && _wcsicmp(g_v.ctx.selectedPath.c_str(), sr->selectedPath.c_str()) == 0) {
                    g_v.ctx.siblings = std::move(sr->siblings);
                    g_v.ctx.selectedIndex = sr->selectedIndex;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    if (!g_v.upgradingToHd) SchedulePrefetchNext(hwnd);
                }
                delete sr;
            }
            return 0;
        }
        case WM_APP_RENDER_FAST: {
            auto *fast = reinterpret_cast<RenderWorkerResult *>(lParam);
            if (!fast) return 0;
            if (fast->generation != g_v.generation || !g_v.upgradingToHd) { FreeRenderResult(fast); return 0; }
            FreeRenderResult(g_v.current);
            g_v.current = fast;
            g_v.fitMode = true; g_v.panX = 0.0; g_v.panY = 0.0;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_APP_RENDER_DONE: {
            auto *res = reinterpret_cast<RenderWorkerResult *>(lParam);
            if (!res) return 0;
            if (res->generation != g_v.generation) { FreeRenderResult(res); return 0; }
            bool hadFast = (g_v.current && g_v.current->isStage1Fast);
            bool keepZoom = (res->isFullNative1to1 && g_v.current && g_v.current->kind == PreviewContentKind::Visual && !g_v.fitMode);
            double prevZoom = g_v.zoom;
            int prevW = (g_v.current && g_v.current->visual.renderedWidth > 0) ? g_v.current->visual.renderedWidth : 1;

            KillTimer(hwnd, kTimerShimmerId);
            g_v.upgradingToHd = false;
            FreeRenderResult(g_v.current);
            g_v.current = res;

            // Auto-fetch standalone Google PDFium engine (China-direct CDN) once if missing on Win10/Win11
            // Fixes BOTH stripped Win10 missing Windows.Data.Pdf AND Illustrator Freeform Gradients (/ShadingType 4)!
            if (!res->filePath.empty()) {
                std::wstring ext = LowerExt(res->filePath);
                bool isPdfOrAi = (ext == L".pdf" || ext == L".ai");
                if (isPdfOrAi && !IsPdfiumInstalled()) {
                    static bool s_pdfiumTriedOnce = false;
                    if (!s_pdfiumTriedOnce) {
                        s_pdfiumTriedOnce = true;
                        bool winPdfFailed = (res->kind == PreviewContentKind::Visual && wcsstr(res->visual.colorInfo, L"(S") != nullptr) ||
                                            (res->kind == PreviewContentKind::Error);
                        if (FlyUpdater::StartDownloadPdfiumAsync(hwnd, WM_APP_PDFIUM_READY, GetInstallDir(), GetExeDir())) {
                            ShowViewerToast(hwnd, winPdfFailed
                                ? L"检测到系统缺少 PDF 组件，正在国内直连获取独立矢量引擎（约 3.8 MB）…"
                                : L"正在后台直连升级专业矢量引擎（支持自由渐变与透明画布）…");
                        }
                    }
                }
            }

            // Multi-artboard .ai opens directly in crisp Multi-Artboard Overview ("总览") by default!
            if (res->kind == PreviewContentKind::Visual && res->visual.pageCount > 1) {
                std::wstring ext = LowerExt(res->filePath);
                if (ext == L".ai") {
                    g_v.aiKnownPageCount = res->visual.pageCount;
                    if (_wcsicmp(g_v.aiAutoOverviewDonePath.c_str(), res->filePath.c_str()) != 0) {
                        g_v.aiAutoOverviewDonePath = res->filePath;
                        if (!g_v.windowSizedOnce && !IsZoomed(hwnd)) {
                            PositionWindowSmart(hwnd, g_v.ctx.sourceHwnd, 0, 0, true);
                        }
                        g_v.windowSizedOnce = true;
                        std::wstring aiPath = res->filePath;
                        int aiPages = res->visual.pageCount;
                        EnterPdfOrganizer(aiPath, aiPages);
                        return 0;
                    }
                }
                if (g_v.pdfCards.empty()) {
                    EnsurePageDeckLoaded(res->filePath, res->visual.pageCount);
                }
                RECT rcW = {}; GetClientRect(hwnd, &rcW);
                if (!g_v.sidebarUserClosed && g_v.Dip(rcW.right) >= 720.0f) {
                    g_v.sidebarOpen = true;
                    g_v.sidebarPendingScrollToSel = true;
                }
            }
            if (keepZoom && res->visual.renderedWidth > 0) {
                g_v.zoom = prevZoom * (static_cast<double>(prevW) / static_cast<double>(res->visual.renderedWidth));
            } else {
                g_v.fitMode = true; g_v.panX = 0.0; g_v.panY = 0.0;
                // Only auto-size the window ONCE on initial open; never jump/resize when flipping pages or toggling sidebar!
                if (!g_v.windowSizedOnce && res->kind == PreviewContentKind::Visual &&
                    !IsZoomed(hwnd) && !hadFast && !res->isFullNative1to1) {
                    PositionWindowSmart(hwnd, g_v.ctx.sourceHwnd, res->visual.renderedWidth, res->visual.renderedHeight, false);
                }
                g_v.windowSizedOnce = true;
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            SchedulePrefetchNext(hwnd);
            return 0;
        }
        case WM_APP_PREFETCH_DONE: {
            auto *pay = reinterpret_cast<PrefetchDonePayload *>(lParam);
            if (!pay) return 0;
            if (IsWindowVisible(hwnd) && pay->res) {
                StoreInPreviewCache(pay->res, pay->pageIndex, pay->maxEdgePx, pay->fileSize, pay->lastWriteTime);
            } else {
                FreeRenderResult(pay->res);
            }
            delete pay;
            return 0;
        }
        case WM_APP_PDFIUM_READY: {
            if (wParam == 1) {
                ShowViewerToast(hwnd, L"专业矢量引擎已就绪，已切换至完整渐变与透明画布渲染！");
                if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfOrgPath.empty()) {
                    std::wstring p = g_v.pdfOrgPath;
                    int cnt = std::max(1, g_v.pdfOrgOrigCount);
                    FreePdfOrganizer();
                    EnterPdfOrganizer(p, cnt);
                } else if (g_v.current && !g_v.current->filePath.empty()) {
                    std::wstring p = g_v.current->filePath;
                    int pg = std::max(0, g_v.currentPage);
                    FreePdfOrganizer();
                    StartLoadFile(p, pg);
                }
            } else {
                ShowViewerToast(hwnd, L"独立矢量引擎下载失败，请检查网络连接后重试");
            }
            return 0;
        }
        case WM_APP_VECTOR_TILE_DONE: {
            auto *vt = reinterpret_cast<VectorTileResult *>(lParam);
            if (vt) {
                if (vt->generation == g_v.generation && vt->pageIndex == g_v.currentPage &&
                    vt->hBitmap && EnsureViewerRenderTarget(hwnd)) {
                    bool tileHasAlpha = (g_v.current && g_v.current->visual.hasTransparency != FALSE);
                    ID2D1Bitmap *nb = CreateD2DBitmapFromHBitmap(g_v.rt, vt->hBitmap, tileHasAlpha);
                    if (nb) {
                        SafeRel(g_v.vectorTileBmp);
                        g_v.vectorTileBmp = nb;
                        g_v.vtNormX = vt->normX; g_v.vtNormY = vt->normY;
                        g_v.vtNormW = vt->normW; g_v.vtNormH = vt->normH;
                        g_v.vtPageIndex = vt->pageIndex;
                        g_v.vectorRefining = false;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                }
                if (vt->hBitmap) DeleteObject(vt->hBitmap);
                delete vt;
            }
            return 0;
        }
        case WM_APP_FOLDER_TILE_DONE: {
            auto *upd = reinterpret_cast<FolderTileUpdate *>(lParam);
            if (!upd) return 0;
            if (upd->generation == g_v.generation && upd->index >= 0 && upd->index < static_cast<int>(g_v.folderItems.size())) {
                auto &it = g_v.folderItems[static_cast<size_t>(upd->index)];
                SafeRel(it.d2dBmp);
                if (it.hThumb) DeleteObject(it.hThumb);
                if (it.hIcon) DestroyIcon(it.hIcon);
                it.hThumb = upd->hThumb; it.thumbW = upd->thumbW; it.thumbH = upd->thumbH;
                it.hasAlpha = upd->hasAlpha; it.hIcon = upd->hIcon; it.loaded = true;
                if (!g_v.folderDirty) { g_v.folderDirty = true; SetTimer(hwnd, kTimerFolderFlushId, 45, nullptr); }
            } else {
                if (upd->hThumb) DeleteObject(upd->hThumb);
                if (upd->hIcon) DestroyIcon(upd->hIcon);
            }
            delete upd;
            return 0;
        }
        case WM_APP_PDF_PAGE_TILE: {
            auto *upd = reinterpret_cast<PdfPageTileUpdate *>(lParam);
            if (upd) {
                bool matched = false;
                if (upd->generation == g_v.pageDeckGen && !g_v.pdfCards.empty()) {
                    for (auto &c : g_v.pdfCards) {
                        if (c.cardUid == upd->cardUid) {
                            // Never downgrade an HD spread bitmap with a smaller sidebar thumbnail
                            if ((c.hThumb || c.d2dBmp) && upd->thumbW < c.thumbW && upd->thumbH < c.thumbH) {
                                matched = false;
                                break;
                            }
                            SafeRel(c.d2dBmp);
                            if (c.hThumb) DeleteObject(c.hThumb);
                            c.hThumb = upd->hThumb; c.thumbW = upd->thumbW; c.thumbH = upd->thumbH;
                            c.hasAlpha = upd->hasAlpha;
                            matched = true;
                            if (!g_v.folderDirty) { g_v.folderDirty = true; SetTimer(hwnd, kTimerFolderFlushId, 45, nullptr); }
                            break;
                        }
                    }
                }
                if (!matched && upd->hThumb) DeleteObject(upd->hThumb);
                delete upd;
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            float dx = g_v.Dip(pt.x), dy = g_v.Dip(pt.y);
            g_v.mouseDipX = dx;
            g_v.mouseDipY = dy;
            g_v.mouseInsideWnd = true;
            bool chevChanged = UpdateChevronVisibility(hwnd);

            if (g_v.cropDragging) {
                g_v.cropCurX = dx;
                g_v.cropCurY = dy;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_v.measureMode && g_v.measureHasA && !g_v.measureHasB) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (g_v.sidebarSliderDragging) {
                UpdateSidebarSliderFromX(hwnd, dx);
                return 0;
            }
            if (g_v.pdfDragIdx >= 0) {
                if (!g_v.pdfDraggingActive && (fabs(dx - g_v.pdfDragStartX) > 6.0f || fabs(dy - g_v.pdfDragStartY) > 6.0f)) {
                    g_v.pdfDraggingActive = true;
                }
                if (g_v.pdfDraggingActive) {
                    g_v.pdfDragCurX = dx;
                    g_v.pdfDragCurY = dy;
                    if (g_v.pdfDragInSidebar) {
                        float topEdge = g_v.rcSidebar.top + 38.0f + 36.0f;
                        float botEdge = g_v.rcSidebar.bottom - 48.0f;
                        if (dy < topEdge) g_v.sidebarScrollY = std::max(0.0f, g_v.sidebarScrollY - 18.0f);
                        else if (dy > botEdge) g_v.sidebarScrollY = std::min(g_v.sidebarMaxScrollY, g_v.sidebarScrollY + 18.0f);
                    } else {
                        D2D1_RECT_F st = GetCanvasRectDip(hwnd);
                        if (dy < st.top + 48.0f) g_v.pdfScrollY = std::max(0.0f, g_v.pdfScrollY - 22.0f);
                        else if (dy > st.bottom - 48.0f) g_v.pdfScrollY = std::min(g_v.pdfMaxScrollY, g_v.pdfScrollY + 22.0f);
                    }
                    g_v.pdfDropInsertIdx = ComputePdfDropInsertIndex(dx, dy, g_v.pdfDragInSidebar);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (g_v.pdfMarqueePending) {
                if (!g_v.pdfMarqueeActive && g_v.pdfCardsEditable &&
                    (fabs(dx - g_v.pdfMarqueeStartX) > 5.0f || fabs(dy - g_v.pdfMarqueeStartY) > 5.0f)) {
                    g_v.pdfMarqueeActive = true;
                }
                if (g_v.pdfMarqueeActive) {
                    g_v.pdfMarqueeCurX = dx;
                    g_v.pdfMarqueeCurY = dy;
                    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
                    float oldScrollY = g_v.pdfScrollY;
                    if (dy < st.top + 36.0f) g_v.pdfScrollY = std::max(0.0f, g_v.pdfScrollY - 18.0f);
                    else if (dy > st.bottom - 36.0f) g_v.pdfScrollY = std::min(g_v.pdfMaxScrollY, g_v.pdfScrollY + 18.0f);
                    float scrollDelta = g_v.pdfScrollY - oldScrollY;
                    if (scrollDelta != 0.0f) {
                        for (auto &c : g_v.pdfCards) {
                            c.rcCard.top -= scrollDelta;
                            c.rcCard.bottom -= scrollDelta;
                        }
                    }
                    float msY = g_v.pdfMarqueeStartY + (g_v.pdfMarqueeStartScrollY - g_v.pdfScrollY);
                    D2D1_RECT_F rcSel = D2D1::RectF(
                        std::min(g_v.pdfMarqueeStartX, g_v.pdfMarqueeCurX),
                        std::min(msY, g_v.pdfMarqueeCurY),
                        std::max(g_v.pdfMarqueeStartX, g_v.pdfMarqueeCurX),
                        std::max(msY, g_v.pdfMarqueeCurY));
                    g_v.pdfSelectedUids = g_v.pdfMarqueeBaseUids;
                    for (size_t k = 0; k < g_v.pdfCards.size(); ++k) {
                        const auto &c = g_v.pdfCards[k];
                        if (c.rcCard.left < rcSel.right && c.rcCard.right > rcSel.left &&
                            c.rcCard.top < rcSel.bottom && c.rcCard.bottom > rcSel.top) {
                            g_v.pdfSelectedUids.insert(c.cardUid);
                            g_v.pdfSelectedCard = static_cast<int>(k);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (g_v.isPanning) {
                g_v.panX = g_v.panStartX + g_v.Dip(pt.x - g_v.panStartPt.x);
                g_v.panY = g_v.panStartY + g_v.Dip(pt.y - g_v.panStartPt.y);
                ClampPanToStage(hwnd);
                ScheduleVectorRefineIfNeeded(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }

            int h = HitTestButtonsDip(dx, dy);
            int th = (h == 0) ? HitTestFolderTileDip(dx, dy) : -1;
            int act = 0; bool inSb = false;
            int pc = (h == 0) ? HitTestPdfCardDip(dx, dy, act, inSb) : -1;
            int sp = (h == 0 && th < 0 && pc < 0) ? HitTestSpreadPageDip(dx, dy) : -1;
            bool overSlider = (h == 0 && InRectF(g_v.rcSbSliderTrack, dx, dy));

            if (chevChanged || h != g_v.hoverBtn || th != g_v.hoverTileIdx || pc != g_v.pdfHoverCard || act != g_v.pdfHoverAction) {
                g_v.hoverBtn = h;
                g_v.hoverTileIdx = th;
                g_v.pdfHoverCard = pc;
                g_v.pdfHoverAction = act;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, (h != 0 || th >= 0 || pc >= 0 || sp >= 0 || overSlider) ? IDC_HAND : IDC_ARROW));
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE: {
            bool hadChev = (g_v.chevLeftVis || g_v.chevRightVis);
            g_v.mouseInsideWnd = false;
            g_v.chevLeftVis = false;
            g_v.chevRightVis = false;
            if (hadChev || g_v.hoverBtn != 0 || g_v.hoverTileIdx != -1 || g_v.pdfHoverCard != -1 || g_v.pdfHoverAction != 0) {
                g_v.hoverBtn = 0; g_v.hoverTileIdx = -1; g_v.pdfHoverCard = -1; g_v.pdfHoverAction = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ShowViewerContextMenu(hwnd, pt);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            float dx = g_v.Dip(pt.x), dy = g_v.Dip(pt.y);

            if (InRectF(g_v.rcSbSliderTrack, dx, dy)) {
                g_v.sidebarSliderDragging = true;
                UpdateSidebarSliderFromX(hwnd, dx);
                SetCapture(hwnd);
                return 0;
            }

            int btn = HitTestButtonsDip(dx, dy);
            if (btn == 0 && g_v.measureMode && g_v.current && g_v.current->kind == PreviewContentKind::Visual && dy >= 44.0f) {
                double aw = g_v.lastArtR - g_v.lastArtL;
                double ah = g_v.lastArtB - g_v.lastArtT;
                if (aw > 1.0 && ah > 1.0) {
                    double nx = (dx - g_v.lastArtL) / aw;
                    double ny = (dy - g_v.lastArtT) / ah;
                    if (!g_v.measureHasA || g_v.measureHasB) {
                        g_v.measureAxNorm = nx; g_v.measureAyNorm = ny;
                        g_v.measureHasA = true; g_v.measureHasB = false;
                        ShowViewerToast(hwnd, L"已设起点，点击终点查看距离（Esc 退出）");
                    } else {
                        g_v.measureBxNorm = nx; g_v.measureByNorm = ny;
                        g_v.measureHasB = true;
                        ShowViewerToast(hwnd, L"已固定测量，再次点击可重新测量（Esc 退出）");
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (btn == 0 && g_v.cropSelectMode && g_v.current && g_v.current->kind == PreviewContentKind::Visual && dy >= 44.0f) {
                g_v.cropDragging = true;
                g_v.cropStartX = g_v.cropCurX = dx;
                g_v.cropStartY = g_v.cropCurY = dy;
                SetCapture(hwnd);
                return 0;
            }
            if (btn == 9) {
                GoBackNav();
            } else if (btn == 11) {
                LaunchOrFocusSettingsWindow();
            } else if (btn == 15) {
                ToggleAllPagesOverviewMode();
            } else if (btn == 16 || btn == 26) {
                g_v.sidebarOpen = !g_v.sidebarOpen;
                g_v.sidebarUserClosed = !g_v.sidebarOpen;
                if (g_v.sidebarOpen) g_v.sidebarPendingScrollToSel = true;
                ClampPanToStage(hwnd);
                ScheduleVectorRefineIfNeeded(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 12 || btn == 22) {
                SavePdfOrganizer(hwnd, false);
            } else if (btn == 13 || btn == 23) {
                SavePdfOrganizer(hwnd, true);
            } else if (btn == 14 || btn == 24) {
                UndoPdfOrgAction(hwnd);
            } else if (btn == 27 || btn == 28) {
                RedoPdfOrgAction(hwnd);
            } else if (btn == 29) {
                ToggleSelectAllPdfCards(hwnd);
            } else if (btn == 30) {
                BatchRotateSelectedPdfCards(hwnd, +90);
            } else if (btn == 31) {
                BatchDeleteSelectedPdfCards(hwnd);
            } else if (btn == 32) {
                bool hasPhys = (g_v.current && g_v.current->visual.pageWidthMm > 0.5f && g_v.current->visual.pageHeightMm > 0.5f);
                int curUnit = (g_v.unitMode >= 0) ? g_v.unitMode : (hasPhys ? 0 : 3);
                g_v.unitMode = (curUnit + 1) % 4; // mm -> cm -> m -> px -> mm
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 33) {
                g_v.printDpiTarget = (g_v.printDpiTarget == 72) ? 150 : (g_v.printDpiTarget == 150 ? 300 : 72);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 34) {
                g_v.canvasBgMode = (g_v.canvasBgMode + 1) % 4; // 默认 -> 棋盘 -> 白底 -> 黑底
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 35) {
                g_v.spreadMode = (g_v.spreadMode % 3) + 1;
                g_v.fitMode = true;
                g_v.panX = g_v.panY = 0.0;
                g_v.spreadFocusVisible = false;
                g_v.spreadScrollY = 0.0f;
                g_v.spreadPendingScrollToSel = true;
                if (g_v.spreadMode > 1) EnsureSpreadPagesHighRes(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 25) {
                PickAndMergePdfsDialog(hwnd);
            } else if (btn == 36) {
                std::wstring aiPath = (!g_v.pdfOrgPath.empty() && LowerExt(g_v.pdfOrgPath) == L".ai")
                    ? g_v.pdfOrgPath
                    : (g_v.current ? g_v.current->filePath : L"");
                if (!aiPath.empty() && LowerExt(aiPath) == L".ai") {
                    ExportAiToPdfLossless(hwnd, aiPath);
                }
            } else if (btn == 37) {
                ExportCurrentImageToFile(hwnd);
            } else if (btn == 38) {
                g_v.cropSelectMode = !g_v.cropSelectMode;
                g_v.cropDragging = false;
                if (g_v.cropSelectMode) { g_v.measureMode = false; g_v.measureHasA = g_v.measureHasB = false; }
                ShowViewerToast(hwnd, g_v.cropSelectMode ? L"拖拽框选要导出的区域（Esc 取消）" : L"已取消框选模式");
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 39) {
                ShowDxfLayerPanelDialog(hwnd);
            } else if (btn == 40) {
                g_v.measureMode = !g_v.measureMode;
                g_v.measureHasA = g_v.measureHasB = false;
                if (g_v.measureMode) {
                    g_v.cropSelectMode = false; g_v.cropDragging = false;
                    EnsureDxfInfoLoaded(hwnd, nullptr);
                    ShowViewerToast(hwnd, L"点击起点再点击终点测量距离（Esc 退出）");
                } else {
                    ShowViewerToast(hwnd, L"已退出测量模式");
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 18) {
                g_v.viewRotateDeg = (g_v.viewRotateDeg + 270) % 360;
                g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 19) {
                g_v.viewRotateDeg = (g_v.viewRotateDeg + 90) % 360;
                g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 20) {
                g_v.viewFlipH = !g_v.viewFlipH; ClearVectorTile();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 21) {
                g_v.viewFlipV = !g_v.viewFlipV; ClearVectorTile();
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 1) {
                g_v.fitMode = !g_v.fitMode;
                g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                g_v.panX = 0.0; g_v.panY = 0.0;
                if (!g_v.fitMode) MaybeTriggerLazyFullPrecision();
                ScheduleVectorRefineIfNeeded(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 2) {
                if (g_v.current && !g_v.current->filePath.empty()) {
                    std::wstring ext = LowerExt(g_v.current->filePath);
                    if (g_v.current->kind != PreviewContentKind::FolderGrid && IsStandardRasterExt(ext)) {
                        std::wstring arg = L"/select,\"" + g_v.current->filePath + L"\"";
                        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
                    } else {
                        ShellExecuteW(nullptr, L"open", g_v.current->filePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        CloseViewer(hwnd);
                    }
                }
            } else if (btn == 10) {
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (btn == 3) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            } else if (btn == 4) {
                CloseViewer(hwnd);
            } else if (btn == 5) {
                SwitchPage(-1);
            } else if (btn == 6) {
                SwitchPage(+1);
            } else if (btn == 7) {
                NavigateSmartStep(hwnd, -1);
            } else if (btn == 8) {
                NavigateSmartStep(hwnd, +1);
            } else {
                int act = 0; bool inSb = false;
                int ci = HitTestPdfCardDip(dx, dy, act, inSb);
                if (ci >= 0) {
                    if (act == 4 && g_v.pdfCardsEditable) {
                        int uid = g_v.pdfCards[static_cast<size_t>(ci)].cardUid;
                        if (g_v.pdfSelectedUids.count(uid)) g_v.pdfSelectedUids.erase(uid);
                        else g_v.pdfSelectedUids.insert(uid);
                        g_v.pdfLastSelectAnchor = ci;
                        g_v.pdfSelectedCard = ci;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    } else if (act == 1) {
                        RotatePdfCardAt(hwnd, ci, +90);
                    } else if (act == 2) {
                        RotatePdfCardAt(hwnd, ci, -90);
                    } else if (act == 3) {
                        DeletePdfCardAt(hwnd, ci);
                    } else if (g_v.pdfCardsEditable) {
                        bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                        bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                        if (!inSb && ctrlDown) {
                            int uid = g_v.pdfCards[static_cast<size_t>(ci)].cardUid;
                            if (g_v.pdfSelectedUids.count(uid)) g_v.pdfSelectedUids.erase(uid);
                            else g_v.pdfSelectedUids.insert(uid);
                            g_v.pdfLastSelectAnchor = ci;
                            g_v.pdfSelectedCard = ci;
                            InvalidateRect(hwnd, nullptr, FALSE);
                            return 0;
                        }
                        if (!inSb && shiftDown && g_v.pdfLastSelectAnchor >= 0 &&
                            g_v.pdfLastSelectAnchor < static_cast<int>(g_v.pdfCards.size())) {
                            int lo = std::min(g_v.pdfLastSelectAnchor, ci);
                            int hi = std::max(g_v.pdfLastSelectAnchor, ci);
                            for (int k = lo; k <= hi; ++k) {
                                g_v.pdfSelectedUids.insert(g_v.pdfCards[static_cast<size_t>(k)].cardUid);
                            }
                            g_v.pdfSelectedCard = ci;
                            InvalidateRect(hwnd, nullptr, FALSE);
                            return 0;
                        }
                        if (!inSb) {
                            g_v.pdfSelectedCard = ci;
                            g_v.pdfLastSelectAnchor = ci;
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                        // Start potential drag-reorder (if released without moving, sidebar jumps to that page!)
                        g_v.pdfDragIdx = ci;
                        g_v.pdfDropInsertIdx = ci;
                        g_v.pdfDragStartX = g_v.pdfDragCurX = dx;
                        g_v.pdfDragStartY = g_v.pdfDragCurY = dy;
                        g_v.pdfDraggingActive = false;
                        g_v.pdfDragInSidebar = inSb;
                        SetCapture(hwnd);
                    } else if (inSb) {
                        // Non-PDF multi-page file (e.g. AI/CDR) in sidebar: click jumps directly to that page!
                        SelectDeckCardAndLoad(ci);
                    } else {
                        // Non-PDF Overview: single-click updates active selection highlight!
                        g_v.pdfSelectedCard = ci;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                } else {
                    int tileIdx = HitTestFolderTileDip(dx, dy);
                    if (tileIdx >= 0) {
                        OpenFolderTile(tileIdx);
                    } else if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && InRectF(GetCanvasRectDip(hwnd), dx, dy)) {
                        g_v.pdfMarqueePending = true;
                        g_v.pdfMarqueeActive = false;
                        g_v.pdfMarqueeAdditive = ((GetKeyState(VK_CONTROL) & 0x8000) != 0 || (GetKeyState(VK_SHIFT) & 0x8000) != 0);
                        g_v.pdfMarqueeStartX = g_v.pdfMarqueeCurX = dx;
                        g_v.pdfMarqueeStartY = g_v.pdfMarqueeCurY = dy;
                        g_v.pdfMarqueeStartScrollY = g_v.pdfScrollY;
                        g_v.pdfMarqueeBaseUids = g_v.pdfMarqueeAdditive ? g_v.pdfSelectedUids : std::unordered_set<int>{};
                        SetCapture(hwnd);
                    } else if (g_v.current && (g_v.current->kind == PreviewContentKind::Visual || (g_v.spreadMode > 1 && g_v.pdfCards.size() > 1)) && InRectF(GetCanvasRectDip(hwnd), dx, dy)) {
                        g_v.spreadClickedPage = (g_v.spreadMode > 1 && g_v.pdfCards.size() > 1) ? HitTestSpreadPageDip(dx, dy) : -1;
                        g_v.clickedBlankStage = (g_v.spreadMode > 1 && g_v.pdfCards.size() > 1)
                            ? (g_v.spreadClickedPage < 0)
                            : (g_v.lastArtRectDip.right > g_v.lastArtRectDip.left && !InRectF(g_v.lastArtRectDip, dx, dy));
                        g_v.isPanning = true;
                        g_v.panStartPt = pt;
                        g_v.panStartX = g_v.panX;
                        g_v.panStartY = g_v.panY;
                        SetCapture(hwnd);
                    }
                }
            }
            return 0;
        }
        case WM_CAPTURECHANGED: {
            g_v.isPanning = false;
            g_v.cropDragging = false;
            g_v.sidebarSliderDragging = false;
            g_v.pdfDragIdx = g_v.pdfDropInsertIdx = -1;
            g_v.pdfDraggingActive = false;
            g_v.pdfDragInSidebar = false;
            g_v.pdfMarqueePending = false;
            g_v.pdfMarqueeActive = false;
            g_v.pdfMarqueeAdditive = false;
            g_v.pdfMarqueeBaseUids.clear();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g_v.cropDragging) {
                g_v.cropDragging = false;
                ReleaseCapture();
                float x0 = std::min(g_v.cropStartX, g_v.cropCurX);
                float y0 = std::min(g_v.cropStartY, g_v.cropCurY);
                float x1 = std::max(g_v.cropStartX, g_v.cropCurX);
                float y1 = std::max(g_v.cropStartY, g_v.cropCurY);
                g_v.cropSelectMode = false;
                InvalidateRect(hwnd, nullptr, FALSE);
                D2D1_RECT_F visBox = g_v.lastArtRectDip;
                double aw = visBox.right - visBox.left;
                double ah = visBox.bottom - visBox.top;
                if (x1 - x0 > 12.0f && y1 - y0 > 12.0f && aw > 1.0 && ah > 1.0) {
                    // Screen-normalized crop inside the displayed (possibly rotated/flipped) artwork box
                    double u0 = std::max(0.0, std::min(1.0, (x0 - visBox.left) / aw));
                    double v0 = std::max(0.0, std::min(1.0, (y0 - visBox.top) / ah));
                    double u1 = std::max(0.0, std::min(1.0, (x1 - visBox.left) / aw));
                    double v1 = std::max(0.0, std::min(1.0, (y1 - visBox.top) / ah));
                    int effRot = GetEffectiveViewRotateDeg();
                    bool fh = g_v.viewFlipH;
                    bool fv = g_v.viewFlipV;
                    auto invMap = [&](double u, double v, double &ox, double &oy) {
                        // Inverse of Scale(fh, fv) * Rotation(effRot): un-rotate first, then un-flip
                        double rx = u, ry = v;
                        if (effRot == 90)       { rx = v;       ry = 1.0 - u; }
                        else if (effRot == 180) { rx = 1.0 - u; ry = 1.0 - v; }
                        else if (effRot == 270) { rx = 1.0 - v; ry = u; }
                        ox = fh ? (1.0 - rx) : rx;
                        oy = fv ? (1.0 - ry) : ry;
                    };
                    double ox0, oy0, ox1, oy1;
                    invMap(u0, v0, ox0, oy0);
                    invMap(u1, v1, ox1, oy1);
                    double sxMin = std::max(0.0, std::min(0.99999, std::min(ox0, ox1)));
                    double syMin = std::max(0.0, std::min(0.99999, std::min(oy0, oy1)));
                    double sxMax = std::max(0.00001, std::min(1.0, std::max(ox0, ox1)));
                    double syMax = std::max(0.00001, std::min(1.0, std::max(oy0, oy1)));
                    if (sxMax - sxMin > 0.00001 && syMax - syMin > 0.00001) {
                        ExportCropRect cr;
                        cr.nx = static_cast<float>(sxMin);
                        cr.ny = static_cast<float>(syMin);
                        cr.nw = static_cast<float>(sxMax - sxMin);
                        cr.nh = static_cast<float>(syMax - syMin);
                        ExportCurrentImageToFile(hwnd, &cr);
                    }
                }
                return 0;
            }
            if (g_v.sidebarSliderDragging) {
                g_v.sidebarSliderDragging = false;
                ReleaseCapture();
                return 0;
            }
            if (g_v.pdfDragIdx >= 0) {
                ReleaseCapture();
                int from = g_v.pdfDragIdx;
                bool wasDrag = g_v.pdfDraggingActive;
                bool inSb = g_v.pdfDragInSidebar;
                if (wasDrag && g_v.pdfDropInsertIdx >= 0 && from >= 0 && from < static_cast<int>(g_v.pdfCards.size())) {
                    int rawInsert = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()), g_v.pdfDropInsertIdx));
                    int fromUid = g_v.pdfCards[static_cast<size_t>(from)].cardUid;
                    if (!inSb && g_v.pdfSelectedUids.size() > 1 && g_v.pdfSelectedUids.count(fromUid) != 0) {
                        // Multi-select group drag-reorder preserving relative order!
                        std::vector<PdfPageCard> movedGroup;
                        std::vector<PdfPageCard> remaining;
                        movedGroup.reserve(g_v.pdfSelectedUids.size());
                        remaining.reserve(g_v.pdfCards.size());
                        int insertPos = 0;
                        for (int k = 0; k < static_cast<int>(g_v.pdfCards.size()); ++k) {
                            const auto &card = g_v.pdfCards[static_cast<size_t>(k)];
                            if (g_v.pdfSelectedUids.count(card.cardUid) != 0) {
                                movedGroup.push_back(card);
                            } else {
                                if (k < rawInsert) ++insertPos;
                                remaining.push_back(card);
                            }
                        }
                        PushPdfUndoSnapshot();
                        remaining.insert(remaining.begin() + insertPos, movedGroup.begin(), movedGroup.end());
                        g_v.pdfCards = std::move(remaining);
                        g_v.pdfSelectedCard = insertPos;
                        g_v.pdfDirty = true;
                    } else {
                        int to = rawInsert;
                        if (to > from) --to;
                        to = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, to));
                        if (from != to) {
                            PushPdfUndoSnapshot();
                            PdfPageCard moved = g_v.pdfCards[static_cast<size_t>(from)];
                            g_v.pdfCards.erase(g_v.pdfCards.begin() + from);
                            g_v.pdfCards.insert(g_v.pdfCards.begin() + to, moved);
                            g_v.pdfSelectedCard = to;
                            g_v.pdfDirty = true;
                        }
                    }
                } else if (!wasDrag && inSb && from >= 0 && from < static_cast<int>(g_v.pdfCards.size())) {
                    // Clean click (no drag) on sidebar page card -> jump main canvas to that page!
                    SelectDeckCardAndLoad(from);
                }
                g_v.pdfDragIdx = g_v.pdfDropInsertIdx = -1;
                g_v.pdfDraggingActive = false;
                g_v.pdfDragInSidebar = false;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_v.pdfMarqueePending) {
                bool wasMarquee = g_v.pdfMarqueeActive;
                bool additive = g_v.pdfMarqueeAdditive;
                g_v.pdfMarqueePending = false;
                g_v.pdfMarqueeActive = false;
                g_v.pdfMarqueeAdditive = false;
                g_v.pdfMarqueeBaseUids.clear();
                ReleaseCapture();
                if (!wasMarquee) {
                    if (g_v.pdfCardsEditable && !g_v.pdfSelectedUids.empty() && !additive) {
                        g_v.pdfSelectedUids.clear();
                    } else {
                        ToggleAllPagesOverviewMode();
                    }
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_v.isPanning) {
                g_v.isPanning = false;
                ReleaseCapture();
                POINT upPt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                bool pureClick = (abs(upPt.x - g_v.panStartPt.x) < 5 && abs(upPt.y - g_v.panStartPt.y) < 5);
                bool wasBlank = g_v.clickedBlankStage;
                int spClicked = g_v.spreadClickedPage;
                g_v.clickedBlankStage = false;
                g_v.spreadClickedPage = -1;
                if (pureClick && g_v.spreadMode > 1 && g_v.pdfCards.size() > 1) {
                    if (spClicked >= 0 && spClicked < static_cast<int>(g_v.pdfCards.size())) {
                        g_v.spreadFocusVisible = true;
                        if (spClicked != g_v.pdfSelectedCard) {
                            SelectDeckCardAndLoad(spClicked);
                        } else {
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    } else if (wasBlank) {
                        if (g_v.spreadFocusVisible) {
                            g_v.spreadFocusVisible = false;
                            InvalidateRect(hwnd, nullptr, FALSE);
                        } else {
                            ToggleAllPagesOverviewMode();
                            EnsureSelectedOverviewCardVisible(hwnd);
                        }
                    }
                } else if (wasBlank && pureClick && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                    std::wstring ext = LowerExt(g_v.current->filePath);
                    int knownPages = std::max(static_cast<int>(g_v.pdfCards.size()),
                                              std::max(g_v.current->visual.pageCount, (ext == L".ai") ? g_v.aiKnownPageCount : 1));
                    if (knownPages > 1) {
                        ToggleAllPagesOverviewMode();
                        EnsureSelectedOverviewCardVisible(hwnd);
                    }
                }
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            float dx = g_v.Dip(pt.x), dy = g_v.Dip(pt.y);
            if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer) {
                int act = 0; bool inSb = false;
                int ci = HitTestPdfCardDip(dx, dy, act, inSb);
                if (ci >= 0 && act == 0) {
                    SelectDeckCardAndLoad(ci);
                }
                return 0;
            }
            if (g_v.spreadMode > 1 && g_v.pdfCards.size() > 1 && InRectF(GetCanvasRectDip(hwnd), dx, dy)) {
                int spIdx = HitTestSpreadPageDip(dx, dy);
                if (spIdx >= 0 && spIdx < static_cast<int>(g_v.pdfCards.size())) {
                    g_v.spreadMode = 1;
                    g_v.spreadFocusVisible = false;
                    g_v.fitMode = true;
                    g_v.panX = g_v.panY = 0.0;
                    SelectDeckCardAndLoad(spIdx);
                    return 0;
                }
            }
            if (dy >= 44.0f && g_v.current && g_v.current->kind == PreviewContentKind::Visual && InRectF(GetCanvasRectDip(hwnd), dx, dy)) {
                g_v.fitMode = !g_v.fitMode;
                g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                g_v.panX = 0.0; g_v.panY = 0.0;
                if (!g_v.fitMode) MaybeTriggerLazyFullPrecision();
                ScheduleVectorRefineIfNeeded(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);
            float dx = g_v.Dip(pt.x), dy = g_v.Dip(pt.y);
            bool ctrlDown = ((GetKeyState(VK_CONTROL) & 0x8000) != 0);

            if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer) {
                if (ctrlDown) {
                    g_v.sidebarThumbScale = std::max(0.0f, std::min(1.0f, g_v.sidebarThumbScale + (delta > 0 ? 0.12f : -0.12f)));
                } else {
                    g_v.pdfScrollY = std::max(0.0f, std::min(g_v.pdfMaxScrollY, g_v.pdfScrollY - (delta > 0 ? 110.0f : -110.0f)));
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (HasMultiPageSidebar() && InRectF(g_v.rcSidebar, dx, dy)) {
                if (ctrlDown) {
                    g_v.sidebarThumbScale = std::max(0.0f, std::min(1.0f, g_v.sidebarThumbScale + (delta > 0 ? 0.10f : -0.10f)));
                    ClampPanToStage(hwnd);
                } else {
                    g_v.sidebarScrollY = std::max(0.0f, std::min(g_v.sidebarMaxScrollY, g_v.sidebarScrollY - (delta > 0 ? 96.0f : -96.0f)));
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) {
                g_v.folderScrollY = std::max(0.0f, std::min(g_v.folderMaxScrollY, g_v.folderScrollY - (delta > 0 ? 96.0f : -96.0f)));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_v.current && g_v.current->kind == PreviewContentKind::Text) {
                g_v.textScrollY = std::max(0.0f, g_v.textScrollY - (delta > 0 ? 64.0f : -64.0f));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                bool modPageFlip = ((GetKeyState(VK_SHIFT) & 0x8000) != 0) || ((GetKeyState(VK_MENU) & 0x8000) != 0);
                if (modPageFlip && (g_v.pdfCards.size() > 1 || g_v.current->visual.pageCount > 1)) {
                    SwitchPage(delta < 0 ? +1 : -1);
                } else if (g_v.spreadMode == 3 && g_v.spreadMaxScrollY > 0.5f && g_v.fitMode && !ctrlDown) {
                    g_v.spreadScrollY = std::max(0.0f, std::min(g_v.spreadMaxScrollY, g_v.spreadScrollY - (delta > 0 ? 110.0f : -110.0f)));
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else {
                    ZoomAroundPoint(hwnd, (delta > 0) ? 1.18 : (1.0 / 1.18), dx, dy);
                }
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                CopyCurrentBitmapToClipboard(hwnd);
                return 0;
            }
            if (wParam == 'E' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                ExportCurrentImageToFile(hwnd);
                return 0;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000)) {
                bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (wParam == 'Z' && !shiftDown && !g_v.pdfUndoStack.empty()) {
                    UndoPdfOrgAction(hwnd);
                    return 0;
                }
                if (((wParam == 'Z' && shiftDown) || wParam == 'Y') && !g_v.pdfRedoStack.empty()) {
                    RedoPdfOrgAction(hwnd);
                    return 0;
                }
                if (wParam == 'A' && g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && g_v.pdfCardsEditable) {
                    ToggleSelectAllPdfCards(hwnd);
                    return 0;
                }
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                if (wParam == VK_LEFT) {
                    g_v.viewRotateDeg = (g_v.viewRotateDeg + 270) % 360;
                    g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (wParam == VK_RIGHT) {
                    g_v.viewRotateDeg = (g_v.viewRotateDeg + 90) % 360;
                    g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            switch (wParam) {
                case 'L':
                    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.viewRotateDeg = (g_v.viewRotateDeg + 270) % 360;
                        g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    return 0;
                case 'R':
                    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.viewRotateDeg = (g_v.viewRotateDeg + 90) % 360;
                        g_v.fitMode = true; g_v.panX = g_v.panY = 0.0; ClearVectorTile();
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    return 0;
                case 'H':
                    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.viewFlipH = !g_v.viewFlipH; ClearVectorTile();
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    return 0;
                case 'V':
                    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.viewFlipV = !g_v.viewFlipV; ClearVectorTile();
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    return 0;
                case 'G':
                    ToggleAllPagesOverviewMode();
                    return 0;
                case VK_ESCAPE:
                    if (g_v.measureMode) {
                        g_v.measureMode = false;
                        g_v.measureHasA = g_v.measureHasB = false;
                        ShowViewerToast(hwnd, L"已退出测量模式");
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                    if (g_v.cropSelectMode || g_v.cropDragging) {
                        g_v.cropSelectMode = false;
                        g_v.cropDragging = false;
                        ReleaseCapture();
                        ShowViewerToast(hwnd, L"已取消框选模式");
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer) GoBackNav();
                    else CloseViewer(hwnd);
                    return 0;
                case VK_SPACE:
                    if (g_v.fullPrecisionMode && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.fitMode = !g_v.fitMode;
                        g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                        g_v.panX = 0.0; g_v.panY = 0.0;
                        if (!g_v.fitMode) MaybeTriggerLazyFullPrecision();
                        ScheduleVectorRefineIfNeeded(hwnd);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    } else {
                        CloseViewer(hwnd);
                    }
                    return 0;
                case VK_BACK:
                    if (!g_v.backStack.empty() || (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer)) GoBackNav();
                    return 0;
                case VK_LEFT:
                case VK_NUMPAD4:
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfCards.empty()) {
                        if (g_v.pdfSelectedCard > 0) {
                            g_v.pdfSelectedCard--;
                            EnsureSelectedOverviewCardVisible(hwnd);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        } else {
                            SwitchSibling(hwnd, -1);
                        }
                    } else {
                        NavigateSmartStep(hwnd, -1);
                    }
                    return 0;
                case VK_RIGHT:
                case VK_NUMPAD6:
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfCards.empty()) {
                        int total = static_cast<int>(g_v.pdfCards.size());
                        if (g_v.pdfSelectedCard + 1 < total) {
                            g_v.pdfSelectedCard++;
                            EnsureSelectedOverviewCardVisible(hwnd);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        } else {
                            SwitchSibling(hwnd, +1);
                        }
                    } else {
                        NavigateSmartStep(hwnd, +1);
                    }
                    return 0;
                case VK_UP:
                case VK_NUMPAD8:
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfCards.empty()) {
                        int next = g_v.pdfSelectedCard - std::max(1, g_v.pdfOrgCols);
                        if (next >= 0) {
                            g_v.pdfSelectedCard = next;
                            EnsureSelectedOverviewCardVisible(hwnd);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    } else {
                        NavigateSmartStep(hwnd, -1);
                    }
                    return 0;
                case VK_DOWN:
                case VK_NUMPAD2:
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfCards.empty()) {
                        int total = static_cast<int>(g_v.pdfCards.size());
                        int cols = std::max(1, g_v.pdfOrgCols);
                        int curRow = g_v.pdfSelectedCard / cols;
                        int lastRow = (total - 1) / cols;
                        if (curRow < lastRow) {
                            g_v.pdfSelectedCard = std::min(total - 1, g_v.pdfSelectedCard + cols);
                            EnsureSelectedOverviewCardVisible(hwnd);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    } else {
                        NavigateSmartStep(hwnd, +1);
                    }
                    return 0;
                case VK_PRIOR:
                case VK_OEM_4:
                    SwitchPage(-1);
                    return 0;
                case VK_NEXT:
                case VK_OEM_6:
                    SwitchPage(+1);
                    return 0;
                case VK_RETURN:
                    if (g_v.current && g_v.current->kind == PreviewContentKind::PdfOrganizer && !g_v.pdfCards.empty()) {
                        int sel = std::max(0, std::min(static_cast<int>(g_v.pdfCards.size()) - 1, g_v.pdfSelectedCard));
                        SelectDeckCardAndLoad(sel);
                    } else if (g_v.current && !g_v.current->filePath.empty()) {
                        ShellExecuteW(nullptr, L"open", g_v.current->filePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        CloseViewer(hwnd);
                    }
                    return 0;
                case '0':
                    g_v.fitMode = true; g_v.panX = 0; g_v.panY = 0;
                    ClearVectorTile();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case '1':
                    g_v.fitMode = false; g_v.zoom = 1.0; g_v.panX = 0; g_v.panY = 0;
                    MaybeTriggerLazyFullPrecision();
                    ScheduleVectorRefineIfNeeded(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case VK_OEM_PLUS:
                case VK_ADD: {
                    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
                    ZoomAroundPoint(hwnd, 1.25, (st.left + st.right) * 0.5f, (st.top + st.bottom) * 0.5f);
                    return 0;
                }
                case VK_OEM_MINUS:
                case VK_SUBTRACT: {
                    D2D1_RECT_F st = GetCanvasRectDip(hwnd);
                    ZoomAroundPoint(hwnd, 0.8, (st.left + st.right) * 0.5f, (st.top + st.bottom) * 0.5f);
                    return 0;
                }
                case 'F':
                case VK_F11:
                    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
                    return 0;
            }
            break;
        }
        case WM_SIZE:
            if (g_v.rt) g_v.rt->Resize(D2D1::SizeU(LOWORD(lParam), HIWORD(lParam)));
            ScheduleVectorRefineIfNeeded(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_CLOSE:
            CloseViewer(hwnd);
            return 0;
        case WM_DESTROY:
            InterlockedExchange(&g_hookViewerVisible, 0);
            g_hookViewerHwnd = nullptr;
            KillTimer(hwnd, kTimerShimmerId);
            KillTimer(hwnd, kTimerFolderFlushId);
            KillTimer(hwnd, kTimerVectorRefineId);
            KillTimer(hwnd, kTimerViewerToastId);
            FreeRenderResult(g_v.current);
            FreeFolderItems();
            FreePdfOrganizer();
            DiscardViewerGpuResources();
            SafeRel(g_v.tfBold); SafeRel(g_v.tfBody); SafeRel(g_v.tfSmall); SafeRel(g_v.tfMono); SafeRel(g_v.tfLarge); SafeRel(g_v.tfChevron);
            SafeRel(g_v.dwFac); SafeRel(g_v.d2dFac);
            g_v.hwnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static HWND CreateViewerWindowInProcess(HINSTANCE hInst, bool standalone, bool fullPrecision) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = ViewerWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    wc.lpszClassName = kViewerWndClass;
    RegisterClassExW(&wc);

    auto *st = new ViewerState();
    st->standaloneMode = standalone;
    st->fullPrecisionMode = fullPrecision;
    DWORD style = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, kViewerWndClass, fullPrecision ? L"FlyLook" : L"FlyLook 预览",
                                style, 100, 100, 960, 680, nullptr, nullptr, hInst, st);
    if (!hwnd) {
        delete st;
        return nullptr;
    }
    g_allViewers.push_back(st);
    return hwnd;
}

static HWND EnsureViewerWindow(HINSTANCE hInst, bool standalone, bool fullPrecision) {
    // Reuse a hidden idle viewer window from the pool when available (< 1 ms!)
    for (ViewerState *st : g_allViewers) {
        if (st && st->hwnd && IsWindow(st->hwnd) && !IsWindowVisible(st->hwnd)) {
            ScopedViewerBind bind(st);
            g_v.standaloneMode = standalone;
            g_v.fullPrecisionMode = fullPrecision;
            SyncViewerTheme(st->hwnd);
            return st->hwnd;
        }
    }
    return CreateViewerWindowInProcess(hInst, standalone, fullPrecision);
}

static void ForceFocusViewerWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    HWND fg = GetForegroundWindow();
    DWORD curTid = GetCurrentThreadId();
    DWORD fgTid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    bool attached = false;
    if (fg && fg != hwnd && fgTid != 0 && fgTid != curTid) {
        attached = (AttachThreadInput(curTid, fgTid, TRUE) != FALSE);
    }
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    if (attached) {
        AttachThreadInput(curTid, fgTid, FALSE);
    }
}

static void OpenViewerForContext(HINSTANCE hInst, const ExplorerContext &ctx) {
    HWND hwnd = EnsureViewerWindow(hInst, false, false);
    if (!hwnd) return;
    ViewerState *st = GetViewerState(hwnd);
    if (!st) return;
    ScopedViewerBind bind(st);

    g_v.backStack.clear();
    g_v.ctx = ctx;

    DWORD attr = GetFileAttributesW(ctx.selectedPath.c_str());
    bool isDir = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
    if (!IsWindowVisible(hwnd)) {
        g_v.windowSizedOnce = false;
        PositionWindowSmart(hwnd, ctx.sourceHwnd, 0, 0, isDir);
    }
    ShowWindow(hwnd, SW_SHOW);
    ForceFocusViewerWindow(hwnd);
    InterlockedExchange(&g_hookViewerVisible, 1);

    StartLoadFile(ctx.selectedPath, 0);
    if (!isDir) StartAsyncSiblingScan(ctx.selectedPath, g_v.generation);
}

// ============================================================================
// Decoupled Zero-UI Keyboard Hook Micro-Thread (< 0.05 ms latency)
// ============================================================================

static HHOOK  g_kbHook = nullptr;
static HANDLE g_hookThread = nullptr;
static DWORD  g_hookThreadId = 0;
static HWND   g_trayHwnd = nullptr;
static bool   g_spaceIsDown = false;
static NOTIFYICONDATAW g_nid = {};

static bool IsExplorerFileListFocused(HWND fgHwnd) {
    if (!fgHwnd) return false;
    wchar_t fgCls[64] = {};
    GetClassNameW(fgHwnd, fgCls, ARRAYSIZE(fgCls));
    bool isExplorer = (_wcsicmp(fgCls, L"CabinetWClass") == 0 || _wcsicmp(fgCls, L"ExploreWClass") == 0);
    bool isDesktop  = (_wcsicmp(fgCls, L"Progman") == 0 || _wcsicmp(fgCls, L"WorkerW") == 0);
    if (!isExplorer && !isDesktop) return false;

    DWORD tid = GetWindowThreadProcessId(fgHwnd, nullptr);
    GUITHREADINFO gti = {};
    gti.cbSize = sizeof(gti);
    if (!GetGUIThreadInfo(tid, &gti) || !gti.hwndFocus) return false;

    wchar_t focCls[64] = {};
    GetClassNameW(gti.hwndFocus, focCls, ARRAYSIZE(focCls));
    return (_wcsicmp(focCls, L"DirectUIHWND") == 0 ||
            _wcsicmp(focCls, L"SysListView32") == 0 ||
            _wcsicmp(focCls, L"SHELLDLL_DefView") == 0);
}

static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && InterlockedCompareExchange(&g_trayPausedAtomic, 0, 0) == 0 && lParam) {
        const auto *kb = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lParam);
        if (kb->vkCode == VK_SPACE) {
            if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                g_spaceIsDown = false;
            } else if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                if (g_spaceIsDown) return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || (GetAsyncKeyState(VK_MENU) & 0x8000) ||
                    (GetAsyncKeyState(VK_SHIFT)   & 0x8000) || (GetAsyncKeyState(VK_LWIN) & 0x8000) ||
                    (GetAsyncKeyState(VK_RWIN)    & 0x8000)) {
                    return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                }

                HWND fg = GetForegroundWindow();
                if (fg) {
                    DWORD fgPid = 0;
                    GetWindowThreadProcessId(fg, &fgPid);
                    if (fgPid == GetCurrentProcessId()) {
                        wchar_t cls[64] = {};
                        if (GetClassNameW(fg, cls, ARRAYSIZE(cls)) > 0 && _wcsicmp(cls, kViewerWndClass) == 0) {
                            g_spaceIsDown = true;
                            PostMessageW(g_trayHwnd, WM_APP_TRIGGER_SPACE, 1, reinterpret_cast<LPARAM>(fg));
                            return 1;
                        }
                    }
                }
                if (IsExplorerFileListFocused(fg)) {
                    g_spaceIsDown = true;
                    PostMessageW(g_trayHwnd, WM_APP_TRIGGER_SPACE, 0, reinterpret_cast<LPARAM>(fg));
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
}

static DWORD WINAPI KeyboardHookThreadProc(LPVOID param) {
    HINSTANCE hInst = static_cast<HINSTANCE>(param);
    MSG msg = {};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInst, 0);
    UINT_PTR wdTimer = SetTimer(nullptr, 0, 60000, nullptr);
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_TIMER && msg.wParam == wdTimer && !g_kbHook) {
            g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInst, 0);
        }
    }
    if (wdTimer) KillTimer(nullptr, wdTimer);
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
    return 0;
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static UINT wmTaskbarCreated = 0;
    if (msg == WM_CREATE) { wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated"); return 0; }
    if (wmTaskbarCreated && msg == wmTaskbarCreated) { Shell_NotifyIconW(NIM_ADD, &g_nid); return 0; }

    switch (msg) {
        case WM_APP_THEME_CHANGED:
            for (ViewerState *st : g_allViewers) {
                if (st && st->hwnd && IsWindow(st->hwnd)) PostMessageW(st->hwnd, WM_APP_THEME_CHANGED, 0, 0);
            }
            return 0;
        case WM_APP_TRIGGER_SPACE: {
            if (wParam == 1) {
                HWND target = reinterpret_cast<HWND>(lParam);
                if (target && IsWindow(target) && IsWindowVisible(target)) {
                    if (ViewerState *st = GetViewerState(target)) {
                        ScopedViewerBind bind(st);
                        CloseViewer(target);
                    }
                }
                return 0;
            }
            HWND fg = reinterpret_cast<HWND>(lParam);
            ExplorerContext ctx;
            if (QueryExplorerSelectionFast(fg, ctx) && !ctx.selectedPath.empty()) {
                // Check if any currently open preview window in this process is already showing this exact file
                ViewerState *existingSame = nullptr;
                for (ViewerState *st : g_allViewers) {
                    if (st && st->hwnd && IsWindow(st->hwnd) && IsWindowVisible(st->hwnd) &&
                        st->backStack.empty() &&
                        _wcsicmp(st->ctx.selectedPath.c_str(), ctx.selectedPath.c_str()) == 0) {
                        existingSame = st;
                        break;
                    }
                }
                if (existingSame) {
                    ScopedViewerBind bind(existingSame);
                    if (IsIconic(existingSame->hwnd)) {
                        ShowWindow(existingSame->hwnd, SW_RESTORE);
                        ForceFocusViewerWindow(existingSame->hwnd);
                    } else {
                        CloseViewer(existingSame->hwnd);
                    }
                } else {
                    // Instant in-process multi-window preview (< 3 ms, shares FlyLook.dll, PDFium cache & D2D!)
                    OpenViewerForContext(GetModuleHandleW(nullptr), ctx);
                }
            }
            return 0;
        }
        case WM_APP_TRAY_ICON: {
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                POINT pt = {}; GetCursorPos(&pt);
                bool paused = (InterlockedCompareExchange(&g_trayPausedAtomic, 0, 0) != 0);
                HMENU hMenu = CreatePopupMenu();
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_OPEN_SETTINGS, L"打开 FlyLook 偏好设置");
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_REFRESH_CACHE, L"无感刷新缩略图缓存");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(hMenu, MF_STRING | (paused ? MF_CHECKED : 0), IDM_TRAY_TOGGLE_PAUSE, L"暂停按空格高清预览");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_EXIT, L"退出 FlyLook 托盘");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(hMenu);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                LaunchOrFocusSettingsWindow();
            }
            return 0;
        }
        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case IDM_TRAY_OPEN_SETTINGS: LaunchOrFocusSettingsWindow(); break;
                case IDM_TRAY_REFRESH_CACHE: RefreshSystemThumbCache(); break;
                case IDM_TRAY_TOGGLE_PAUSE: {
                    bool nowPaused = (InterlockedCompareExchange(&g_trayPausedAtomic, 0, 0) == 0);
                    InterlockedExchange(&g_trayPausedAtomic, nowPaused ? 1 : 0);
                    wcscpy(g_nid.szTip, nowPaused ? L"FlyLook（空格预览已暂停）" : L"FlyLook — 按空格高清快看已就绪");
                    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
                    break;
                }
                case IDM_TRAY_EXIT: DestroyWindow(hwnd); break;
            }
            return 0;
        }
        case WM_APP_QUIT_TRAY:
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_hookThreadId) {
                PostThreadMessageW(g_hookThreadId, WM_QUIT, 0, 0);
                if (g_hookThread) { WaitForSingleObject(g_hookThread, 1000); CloseHandle(g_hookThread); g_hookThread = nullptr; }
                g_hookThreadId = 0;
            }
            for (ViewerState *st : g_allViewers) {
                if (st && st->hwnd && IsWindow(st->hwnd)) DestroyWindow(st->hwnd);
            }
            g_allViewers.clear();
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_nid.hIcon) { DestroyIcon(g_nid.hIcon); g_nid.hIcon = nullptr; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool IsTrayDaemonRunning() { return FindWindowW(kTrayWndClass, nullptr) != nullptr; }
static void NotifyTrayThemeChanged() {
    HWND h = FindWindowW(kTrayWndClass, nullptr);
    if (h) PostMessageW(h, WM_APP_THEME_CHANGED, 0, 0);
    // Sync theme across ALL open multi-window preview instances!
    EnumWindows([](HWND w, LPARAM) -> BOOL {
        wchar_t cls[64] = {};
        if (GetClassNameW(w, cls, ARRAYSIZE(cls)) > 0 && _wcsicmp(cls, kViewerWndClass) == 0) {
            PostMessageW(w, WM_APP_THEME_CHANGED, 0, 0);
        }
        return TRUE;
    }, 0);
}

static void StopTrayDaemon() {
    const wchar_t *classes[] = {kTrayWndClass, L"FlyPictureTrayHostWindow"};
    for (const wchar_t *cls : classes) {
        HWND h = FindWindowW(cls, nullptr);
        if (h) {
            PostMessageW(h, WM_APP_QUIT_TRAY, 0, 0);
            for (int i = 0; i < 20; ++i) { Sleep(40); if (!FindWindowW(cls, nullptr)) break; }
        }
    }
}

static void StartTrayDaemon(const std::wstring &exePath) {
    if (IsTrayDaemonRunning()) return;
    std::wstring cmd = L"\"" + exePath + L"\" --tray";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end()); cmdBuf.push_back(L'\0');
    STARTUPINFOW si = {}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exePath.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                       DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
}

static void SetAutoStartTray(bool enable, const std::wstring &exePath) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunRegKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        if (enable) {
            std::wstring val = L"\"" + exePath + L"\" --tray";
            RegSetValueExW(hk, kRunValueName, 0, REG_SZ, reinterpret_cast<const BYTE *>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(hk, kRunValueName);
        }
        RegCloseKey(hk);
    }
}

static int RunTrayDaemon(HINSTANCE hInstance) {
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, kTrayMutexName);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) { if (hMutex) CloseHandle(hMutex); return 0; }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc); wc.lpfnWndProc = TrayWndProc; wc.hInstance = hInstance; wc.lpszClassName = kTrayWndClass;
    RegisterClassExW(&wc);
    g_trayHwnd = CreateWindowExW(0, kTrayWndClass, L"FlyLookTray", 0, 0, 0, 0, 0, nullptr, nullptr, hInstance, nullptr);
    if (!g_trayHwnd) { CloseHandle(hMutex); return 1; }

    g_nid.cbSize = sizeof(g_nid); g_nid.hWnd = g_trayHwnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; g_nid.uCallbackMessage = WM_APP_TRAY_ICON;
    g_nid.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    wcscpy(g_nid.szTip, L"FlyLook — 按空格高清快看已就绪");
    Shell_NotifyIconW(NIM_ADD, &g_nid);

    g_hookThread = CreateThread(nullptr, 0, KeyboardHookThreadProc, hInstance, 0, &g_hookThreadId);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    CloseHandle(hMutex);
    return 0;
}

static int RunStandaloneViewer(HINSTANCE hInstance, const std::wstring &targetPath, bool fullPrecision, bool openPdfOrg = false) {
    HWND hwnd = EnsureViewerWindow(hInstance, true, fullPrecision);
    if (!hwnd) return 1;
    ViewerState *st = GetViewerState(hwnd);
    if (!st) return 1;
    ScopedViewerBind bind(st);

    ExplorerContext ctx;
    ctx.selectedPath = targetPath;
    ctx.siblings.push_back(targetPath);
    ctx.selectedIndex = 0;
    DWORD attr = GetFileAttributesW(targetPath.c_str());
    bool isDir = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
    g_v.ctx = ctx;

    PositionWindowSmart(hwnd, nullptr, 0, 0, isDir || openPdfOrg);
    ShowWindow(hwnd, SW_SHOW);
    ForceFocusViewerWindow(hwnd);
    if (openPdfOrg && LowerExt(targetPath) == L".pdf" && EnsureRenderDllLoaded() && g_pfnRenderPreview) {
        FlyPreviewResult r = {};
        if (SUCCEEDED(g_pfnRenderPreview(targetPath.c_str(), 128, 0, &r))) {
            if (r.hBitmap) DeleteObject(r.hBitmap);
            EnterPdfOrganizer(targetPath, std::max(1, r.pageCount));
        } else {
            StartLoadFile(targetPath, 0);
        }
    } else {
        StartLoadFile(targetPath, 0);
        if (!isDir) StartAsyncSiblingScan(targetPath, g_v.generation);
    }

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}

#undef g_v
} // namespace FlyPreview
