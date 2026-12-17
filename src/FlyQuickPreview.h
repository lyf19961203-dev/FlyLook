#pragma once
// FlyQuickPreview.h — FlyLook v1.3.0 Native Spacebar Quick Preview, Folder Grid Gallery,
// Double-Click Full-Precision Image Viewer & Ultra-Light System Tray Daemon (~2 MB RAM)
// Zero external dependencies (pure Win32 + COM IShellWindows + DWM + msimg32 AlphaBlend)

#include "FlyLookApi.h"

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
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
#include <vector>

static std::wstring GetInstallDir();
static std::wstring GetExePath();
static std::wstring GetExeDir();
static bool FileExists(const std::wstring &path);
static void RefreshSystemThumbCache();

namespace FlyPreview {

static const wchar_t *kTrayMutexName  = L"Local\\FlyLookQuickPreviewTrayMutex";
static const wchar_t *kTrayWndClass   = L"FlyLookTrayHostWindow";
static const wchar_t *kViewerWndClass = L"FlyLookQuickPreviewWindow";
static const wchar_t *kRunRegKey      = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t *kRunValueName   = L"FlyLookTray";

enum TrayMsg : UINT {
    WM_APP_TRAY_ICON        = WM_APP + 10,
    WM_APP_TRIGGER_SPACE    = WM_APP + 11,
    WM_APP_RENDER_DONE      = WM_APP + 12,
    WM_APP_RENDER_FAST      = WM_APP + 13,
    WM_APP_FOLDER_TILE_DONE = WM_APP + 14,
    WM_APP_QUIT_TRAY        = WM_APP + 15
};

enum TrayMenuCmd : UINT {
    IDM_TRAY_OPEN_SETTINGS = 4001,
    IDM_TRAY_REFRESH_CACHE = 4002,
    IDM_TRAY_TOGGLE_PAUSE  = 4003,
    IDM_TRAY_EXIT          = 4004
};

static constexpr UINT_PTR kTimerShimmerId = 901;

// ============================================================================
// Extension Classification & Format Badge Colors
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
        L".jpg", L".jpeg", L".jfif", L".png", L".webp", L".gif", L".bmp",
        L".tif", L".tiff", L".ico", L".heic", L".avif", L".wdp", L".jxr"
    };
    for (const wchar_t *k : kExts) if (ext == k) return true;
    return false;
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

static COLORREF BadgeColorForLabel(const std::wstring &lbl) {
    if (lbl == L"AI")                                      return RGB(245, 130, 16);
    if (lbl == L"PDF")                                     return RGB(220, 46, 46);
    if (lbl == L"PSD" || lbl == L"PSB")                    return RGB(0, 132, 232);
    if (lbl == L"CDR" || lbl == L"SVG")                    return RGB(16, 163, 74);
    if (lbl == L"EPS")                                     return RGB(139, 68, 214);
    if (lbl == L"SKETCH")                                  return RGB(230, 165, 12);
    if (lbl == L"FIG")                                     return RGB(162, 89, 255);
    if (lbl == L"AFDESIGN" || lbl == L"AFPHOTO" || lbl == L"AFPUB") return RGB(42, 134, 210);
    if (lbl == L"TGA" || lbl == L"HDR" || lbl == L"DDS")   return RGB(94, 108, 132);
    if (lbl == L"TEXT")                                    return RGB(71, 85, 105);
    if (lbl == L"FOLDER")                                  return RGB(217, 155, 38);
    if (lbl == L"WEBP" || lbl == L"GIF")                   return RGB(16, 163, 148);
    return RGB(14, 150, 178);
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

// ============================================================================
// Dynamic Loader for FlyLook.dll Exports
// ============================================================================

static HMODULE g_hRenderDll = nullptr;
static PFN_FlyLookRenderPreviewW     g_pfnRenderPreview     = nullptr;
static PFN_FlyLookRenderFastPreviewW g_pfnRenderFastPreview = nullptr;
static PFN_FlyLookRenderFolderThumbW g_pfnRenderFolderThumb = nullptr;

static bool EnsureRenderDllLoaded() {
    if (g_pfnRenderPreview) return true;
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
                    g_pfnRenderPreview     = p1;
                    g_pfnRenderFastPreview = reinterpret_cast<PFN_FlyLookRenderFastPreviewW>(GetProcAddress(hm, "FlyLookRenderFastPreviewW"));
                    g_pfnRenderFolderThumb = reinterpret_cast<PFN_FlyLookRenderFolderThumbW>(GetProcAddress(hm, "FlyLookRenderFolderThumbW"));
                    return true;
                }
                FreeLibrary(hm);
            }
        }
    }
    return false;
}

// ============================================================================
// Explorer / Desktop Selected File & Sorted Sibling Discovery (Win10 & Win11 Tabs)
// ============================================================================

struct ExplorerContext {
    std::wstring selectedPath;
    std::vector<std::wstring> siblings;
    int selectedIndex = -1;
    HWND sourceHwnd = nullptr;
};

static bool ExtractSelectionFromShellView(IShellView *pView, ExplorerContext &out) {
    if (!pView) return false;
    IFolderView *pFv = nullptr;
    if (FAILED(pView->QueryInterface(IID_IFolderView, reinterpret_cast<void **>(&pFv))) || !pFv) return false;

    IShellFolder *pFolder = nullptr;
    if (FAILED(pFv->GetFolder(IID_IShellFolder, reinterpret_cast<void **>(&pFolder))) || !pFolder) {
        pFv->Release();
        return false;
    }

    auto pidlToPath = [&](PCUITEMID_CHILD pidl) -> std::wstring {
        if (!pidl) return L"";
        STRRET sr = {};
        sr.uType = STRRET_WSTR;
        if (SUCCEEDED(pFolder->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &sr))) {
            wchar_t pathBuf[MAX_PATH * 4] = {};
            if (SUCCEEDED(StrRetToBufW(&sr, pidl, pathBuf, ARRAYSIZE(pathBuf)))) return pathBuf;
        }
        return L"";
    };

    IEnumIDList *pSelEnum = nullptr;
    if (SUCCEEDED(pFv->Items(SVGIO_SELECTION, IID_IEnumIDList, reinterpret_cast<void **>(&pSelEnum))) && pSelEnum) {
        PITEMID_CHILD pidl = nullptr;
        ULONG fetched = 0;
        if (pSelEnum->Next(1, &pidl, &fetched) == S_OK && fetched == 1 && pidl) {
            out.selectedPath = pidlToPath(pidl);
            CoTaskMemFree(pidl);
        }
        pSelEnum->Release();
    }

    if (out.selectedPath.empty()) {
        pFolder->Release();
        pFv->Release();
        return false;
    }

    int totalItems = 0;
    if (SUCCEEDED(pFv->ItemCount(SVGIO_ALLVIEW, &totalItems)) && totalItems > 0 && totalItems <= 10000) {
        out.siblings.reserve(static_cast<size_t>(totalItems));
        for (int i = 0; i < totalItems; ++i) {
            PITEMID_CHILD pidl = nullptr;
            if (SUCCEEDED(pFv->Item(i, &pidl)) && pidl) {
                std::wstring p = pidlToPath(pidl);
                CoTaskMemFree(pidl);
                if (!p.empty()) {
                    DWORD attr = GetFileAttributesW(p.c_str());
                    bool isDir = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
                    bool isSelected = (_wcsicmp(p.c_str(), out.selectedPath.c_str()) == 0);
                    if (isSelected || (!isDir && (IsVisualPreviewExt(LowerExt(p)) || IsTextPreviewExt(LowerExt(p))))) {
                        if (isSelected) out.selectedIndex = static_cast<int>(out.siblings.size());
                        out.siblings.push_back(p);
                    }
                }
            }
        }
    }

    if (out.selectedIndex < 0) {
        out.siblings.clear();
        out.siblings.push_back(out.selectedPath);
        out.selectedIndex = 0;
    }

    pFolder->Release();
    pFv->Release();
    return true;
}

static void PopulateDirectorySiblingsFallback(ExplorerContext &ctx) {
    ctx.siblings.clear();
    ctx.selectedIndex = -1;
    size_t slash = ctx.selectedPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        ctx.siblings.push_back(ctx.selectedPath);
        ctx.selectedIndex = 0;
        return;
    }
    std::wstring dir = ctx.selectedPath.substr(0, slash);
    WIN32_FIND_DATAW fd = {};
    HANDLE hf = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            bool isSel = (_wcsicmp(full.c_str(), ctx.selectedPath.c_str()) == 0);
            if (isSel || (!isDir && (IsVisualPreviewExt(LowerExt(full)) || IsTextPreviewExt(LowerExt(full))))) {
                ctx.siblings.push_back(full);
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    std::sort(ctx.siblings.begin(), ctx.siblings.end(), [](const std::wstring &a, const std::wstring &b) {
        return StrCmpLogicalW(a.c_str(), b.c_str()) < 0;
    });
    for (size_t i = 0; i < ctx.siblings.size(); ++i) {
        if (_wcsicmp(ctx.siblings[i].c_str(), ctx.selectedPath.c_str()) == 0) {
            ctx.selectedIndex = static_cast<int>(i);
            break;
        }
    }
    if (ctx.selectedIndex < 0) {
        ctx.siblings.push_back(ctx.selectedPath);
        ctx.selectedIndex = static_cast<int>(ctx.siblings.size()) - 1;
    }
}

static bool QueryExplorerSelection(HWND fgHwnd, ExplorerContext &out) {
    out = ExplorerContext{};
    out.sourceHwnd = fgHwnd;
    if (!fgHwnd) return false;

    wchar_t cls[64] = {};
    GetClassNameW(fgHwnd, cls, ARRAYSIZE(cls));
    bool isDesktop = (_wcsicmp(cls, L"Progman") == 0 || _wcsicmp(cls, L"WorkerW") == 0);

    IShellWindows *pSw = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows,
                                reinterpret_cast<void **>(&pSw))) || !pSw) {
        return false;
    }

    bool ok = false;
    if (isDesktop) {
        VARIANT vtEmpty = {};
        VariantInit(&vtEmpty);
        long lHwnd = 0;
        IDispatch *pDisp = nullptr;
        if (SUCCEEDED(pSw->FindWindowSW(&vtEmpty, &vtEmpty, SWC_DESKTOP, &lHwnd, SWFO_NEEDDISPATCH, &pDisp)) && pDisp) {
            IServiceProvider *pSp = nullptr;
            if (SUCCEEDED(pDisp->QueryInterface(IID_IServiceProvider, reinterpret_cast<void **>(&pSp))) && pSp) {
                IShellBrowser *pSb = nullptr;
                if (SUCCEEDED(pSp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, reinterpret_cast<void **>(&pSb))) && pSb) {
                    IShellView *pView = nullptr;
                    if (SUCCEEDED(pSb->QueryActiveShellView(&pView)) && pView) {
                        ok = ExtractSelectionFromShellView(pView, out);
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
            VARIANT vi;
            VariantInit(&vi);
            vi.vt = VT_I4;
            vi.lVal = i;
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
                                        ok = ExtractSelectionFromShellView(pView, out);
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
// Folder Gallery Items + Progressive Async Render Workers
// ============================================================================

enum class PreviewContentKind {
    Loading,
    Visual,
    Text,
    FolderGrid,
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
    int thumbW = 0;
    int thumbH = 0;
    BOOL hasAlpha = FALSE;
    HICON hIcon = nullptr;
    bool loaded = false;
    RECT rcHit = {};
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

struct RenderWorkerResult {
    LONG generation = 0;
    std::wstring filePath;
    PreviewContentKind kind = PreviewContentKind::InfoCard;
    FlyPreviewResult visual = {};
    std::wstring textContent;
    std::wstring typeDesc;
    std::wstring modifiedTime;
    uint64_t fileSizeBytes = 0;
    bool isDirectory = false;
    bool isStage1Fast = false;
    HICON hShellIcon = nullptr;
    std::wstring errText;
};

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
    int maxEdgePx = 2200; // 0 = Full Precision Double-Click Mode
    int pageIndex = 0;
};

static DWORD WINAPI PreviewRenderThreadProc(LPVOID param) {
    auto *args = static_cast<RenderTaskArgs *>(param);
    if (!args) return 0;

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    auto isStale = [&]() -> bool {
        return !args->targetWnd || !IsWindow(args->targetWnd) ||
               (args->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(args->pLiveGen), 0, 0) != args->generation);
    };

    std::wstring ext = LowerExt(args->filePath);
    bool isVisual = IsVisualPreviewExt(ext);
    bool dllOk = EnsureRenderDllLoaded();

    // STAGE 1: Instant Progressive Fast Preview (< 10 ms!) for AI/PDF/PSD/PSB on page 0
    // Ensures user NEVER stares at a blank black screen while a 700 MB AI or 888 MB PSD renders HD!
    if (isVisual && args->pageIndex == 0 && dllOk && g_pfnRenderFastPreview && !isStale()) {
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

    if (isStale()) {
        delete args;
        CoUninitialize();
        return 0;
    }

    // STAGE 2: True HD / Full-Precision Render (with ICC color management!)
    auto *res = new RenderWorkerResult();
    res->generation = args->generation;
    res->filePath = args->filePath;
    FillCommonFileMeta(args->filePath, *res);

    if (isVisual) {
        if (dllOk && g_pfnRenderPreview) {
            HRESULT hr = g_pfnRenderPreview(args->filePath.c_str(), args->maxEdgePx, args->pageIndex, &res->visual);
            if (SUCCEEDED(hr) && res->visual.hBitmap) {
                res->kind = PreviewContentKind::Visual;
            } else {
                res->kind = PreviewContentKind::Error;
                res->errText = L"未能解码该文件的高清预览（可能是尚未下载到本地的纯云端文件或损坏文件）。";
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
    CoUninitialize();

    if (!target || !IsWindow(target) || !PostMessageW(target, WM_APP_RENDER_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        if (res->visual.hBitmap) DeleteObject(res->visual.hBitmap);
        if (res->hShellIcon) DestroyIcon(res->hShellIcon);
        delete res;
    }
    return 0;
}

struct FolderThumbTaskArgs {
    HWND targetWnd = nullptr;
    volatile LONG *pLiveGen = nullptr;
    LONG generation = 0;
    std::vector<std::pair<std::wstring, bool>> items; // (fullPath, isDir)
};

static DWORD WINAPI FolderThumbsThreadProc(LPVOID param) {
    auto *args = static_cast<FolderThumbTaskArgs *>(param);
    if (!args) return 0;

    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool dllOk = EnsureRenderDllLoaded();

    for (size_t i = 0; i < args->items.size(); ++i) {
        if (!args->targetWnd || !IsWindow(args->targetWnd)) break;
        if (args->pLiveGen && InterlockedCompareExchange(const_cast<LONG *>(args->pLiveGen), 0, 0) != args->generation) break;

        const std::wstring &p = args->items[i].first;
        bool isDir = args->items[i].second;

        auto *upd = new FolderTileUpdate();
        upd->generation = args->generation;
        upd->index = static_cast<int>(i);

        if (!isDir && dllOk && g_pfnRenderFolderThumb && IsVisualPreviewExt(LowerExt(p))) {
            HBITMAP hb = nullptr;
            BOOL hasAlpha = FALSE;
            if (SUCCEEDED(g_pfnRenderFolderThumb(p.c_str(), 220, &hb, &hasAlpha)) && hb) {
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

        if (!upd->hThumb) {
            SHFILEINFOW sfi = {};
            if (SHGetFileInfoW(p.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON)) {
                upd->hIcon = sfi.hIcon;
            }
        }

        if (!PostMessageW(args->targetWnd, WM_APP_FOLDER_TILE_DONE, 0, reinterpret_cast<LPARAM>(upd))) {
            if (upd->hThumb) DeleteObject(upd->hThumb);
            if (upd->hIcon) DestroyIcon(upd->hIcon);
            delete upd;
            break;
        }
    }

    delete args;
    CoUninitialize();
    return 0;
}

// ============================================================================
// Dark Apple-Graphite Viewer + Folder Grid Gallery Window
// ============================================================================

struct NavHistoryEntry {
    ExplorerContext ctx;
    std::wstring folderPath;
};

struct ViewerState {
    HWND hwnd = nullptr;
    UINT dpi = 96;
    bool standaloneMode = false;    // true when launched via double-click / --preview / --view
    bool fullPrecisionMode = false; // true when double-clicked as official viewer (maxEdgePx = 0)

    ExplorerContext ctx;
    std::vector<NavHistoryEntry> backStack; // Breadcrumb stack for drilling into subfolders!

    volatile LONG generation = 0;
    int currentPage = 0;
    RenderWorkerResult *current = nullptr;
    bool upgradingToHd = false;
    int shimmerPhase = 0;

    // Folder Grid Gallery state
    std::wstring folderPath;
    std::vector<FolderTileItem> folderItems;
    int folderScrollY = 0;
    int folderMaxScrollY = 0;
    int hoverTileIdx = -1;

    // Fonts
    HFONT fBold = nullptr;
    HFONT fBody = nullptr;
    HFONT fSmall = nullptr;
    HFONT fMono = nullptr;
    HFONT fLarge = nullptr;

    // Zoom & Pan state
    bool fitMode = true;
    double zoom = 1.0;
    double panX = 0.0;
    double panY = 0.0;
    bool isPanning = false;
    POINT panStartPt = {};
    double panStartX = 0.0;
    double panStartY = 0.0;

    int textScrollY = 0;

    // Interactive button hit rects
    RECT rcBtnBack = {};
    RECT rcBtnFit = {};
    RECT rcBtnOpen = {};
    RECT rcBtnMin = {};
    RECT rcBtnMax = {};
    RECT rcBtnClose = {};
    RECT rcBtnPrevPage = {};
    RECT rcBtnNextPage = {};
    RECT rcBtnPrevFile = {};
    RECT rcBtnNextFile = {};
    int hoverBtn = 0; // 1=fit, 2=open, 3=max, 4=close, 5=prevPage, 6=nextPage, 7=prevFile, 8=nextFile, 9=back, 10=min

    int S(int dip) const { return MulDiv(dip, static_cast<int>(dpi), 96); }
};

static ViewerState g_v;

static void FreeRenderResult(RenderWorkerResult *&r) {
    if (!r) return;
    if (r->visual.hBitmap) DeleteObject(r->visual.hBitmap);
    if (r->hShellIcon) DestroyIcon(r->hShellIcon);
    delete r;
    r = nullptr;
}

static void FreeFolderItems() {
    for (auto &it : g_v.folderItems) {
        if (it.hThumb) DeleteObject(it.hThumb);
        if (it.hIcon) DestroyIcon(it.hIcon);
    }
    g_v.folderItems.clear();
    g_v.folderScrollY = 0;
    g_v.folderMaxScrollY = 0;
    g_v.hoverTileIdx = -1;
}

static void EnsureViewerFonts() {
    auto mk = [&](int pt, int weight, const wchar_t *face) -> HFONT {
        return CreateFontW(-MulDiv(pt, static_cast<int>(g_v.dpi), 72), 0, 0, 0, weight,
                           FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    };
    if (g_v.fBold)  DeleteObject(g_v.fBold);
    if (g_v.fBody)  DeleteObject(g_v.fBody);
    if (g_v.fSmall) DeleteObject(g_v.fSmall);
    if (g_v.fMono)  DeleteObject(g_v.fMono);
    if (g_v.fLarge) DeleteObject(g_v.fLarge);

    g_v.fBold  = mk(10, FW_SEMIBOLD, L"Microsoft YaHei UI");
    g_v.fBody  = mk(9,  FW_NORMAL,   L"Microsoft YaHei UI");
    g_v.fSmall = mk(8,  FW_NORMAL,   L"Microsoft YaHei UI");
    g_v.fMono  = mk(10, FW_NORMAL,   L"Consolas");
    g_v.fLarge = mk(13, FW_SEMIBOLD, L"Microsoft YaHei UI");
}

static RECT GetCanvasRect(HWND hwnd) {
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    rc.top += g_v.S(42);
    rc.bottom -= g_v.S(36);
    if (rc.bottom < rc.top) rc.bottom = rc.top;
    return rc;
}

static double ComputeFitZoom(HWND hwnd) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual ||
        g_v.current->visual.renderedWidth <= 0 || g_v.current->visual.renderedHeight <= 0) {
        return 1.0;
    }
    RECT rc = GetCanvasRect(hwnd);
    int pad = g_v.S(24);
    double aw = static_cast<double>(std::max(64, static_cast<int>((rc.right - rc.left) - pad * 2)));
    double ah = static_cast<double>(std::max(64, static_cast<int>((rc.bottom - rc.top) - pad * 2)));
    double sx = aw / g_v.current->visual.renderedWidth;
    double sy = ah / g_v.current->visual.renderedHeight;
    // Allow Stage-1 small fast preview to scale nicely up to fit window while HD is loading!
    if (g_v.current->isStage1Fast) return std::min(sx, sy);
    return std::min(1.0, std::min(sx, sy));
}

static void PositionWindowSmart(HWND hwnd, HWND refHwnd, int artW = 0, int artH = 0, bool isFolderGrid = false) {
    HMONITOR hMon = MonitorFromWindow(refHwnd ? refHwnd : hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(hMon, &mi);
    int monW = mi.rcWork.right - mi.rcWork.left;
    int monH = mi.rcWork.bottom - mi.rcWork.top;

    double fracW = g_v.fullPrecisionMode ? 0.84 : 0.78;
    double fracH = g_v.fullPrecisionMode ? 0.86 : 0.82;
    int maxW = static_cast<int>(monW * fracW);
    int maxH = static_cast<int>(monH * fracH);
    int minW = std::min(maxW, g_v.S(700));
    int minH = std::min(maxH, g_v.S(500));

    int w = std::min(maxW, std::max(minW, static_cast<int>(monW * (isFolderGrid ? 0.68 : 0.62))));
    int h = std::min(maxH, std::max(minH, static_cast<int>(monH * (isFolderGrid ? 0.74 : 0.72))));

    if (!isFolderGrid && artW > 0 && artH > 0) {
        int chromeW = g_v.S(48);
        int chromeH = g_v.S(42 + 36 + 48);
        double scale = std::min(1.0, std::min(static_cast<double>(maxW - chromeW) / artW,
                                              static_cast<double>(maxH - chromeH) / artH));
        w = std::max(minW, std::min(maxW, static_cast<int>(artW * scale) + chromeW));
        h = std::max(minH, std::min(maxH, static_cast<int>(artH * scale) + chromeH));
    }

    int x = mi.rcWork.left + (monW - w) / 2;
    int y = mi.rcWork.top + (monH - h) / 2;
    SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void StartLoadFolderGrid(const std::wstring &dirPath) {
    LONG gen = InterlockedIncrement(&g_v.generation);
    KillTimer(g_v.hwnd, kTimerShimmerId);
    g_v.upgradingToHd = false;
    FreeRenderResult(g_v.current);
    FreeFolderItems();

    g_v.folderPath = dirPath;
    g_v.current = new RenderWorkerResult();
    g_v.current->generation = gen;
    g_v.current->filePath = dirPath;
    g_v.current->isDirectory = true;
    g_v.current->kind = PreviewContentKind::FolderGrid;
    wcscpy(g_v.current->visual.formatLabel, L"FOLDER");
    FillCommonFileMeta(dirPath, *g_v.current);

    WIN32_FIND_DATAW fd = {};
    HANDLE hf = FindFirstFileW((dirPath + L"\\*").c_str(), &fd);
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

    // Sort: visual design files & images first or natural order with folders cleanly sorted
    std::sort(g_v.folderItems.begin(), g_v.folderItems.end(), [](const FolderTileItem &a, const FolderTileItem &b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory > b.isDirectory;
        return StrCmpLogicalW(a.name.c_str(), b.name.c_str()) < 0;
    });

    if (!IsZoomed(g_v.hwnd)) {
        // Smart compact height for small folders (e.g. 4-10 files), tall scrollable gallery for large folders
        HMONITOR hMon = MonitorFromWindow(g_v.ctx.sourceHwnd ? g_v.ctx.sourceHwnd : g_v.hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(hMon, &mi);
        int monW = mi.rcWork.right - mi.rcWork.left;
        int monH = mi.rcWork.bottom - mi.rcWork.top;
        int maxW = static_cast<int>(monW * 0.72);
        int maxH = static_cast<int>(monH * 0.78);
        int n = static_cast<int>(g_v.folderItems.size());
        int cols = std::max(3, std::min(5, n));
        int w = std::min(maxW, std::max(g_v.S(680), g_v.S(32 + cols * 164 + (cols - 1) * 12)));
        int actualCols = std::max(2, (w - g_v.S(32) + g_v.S(12)) / g_v.S(154));
        int rows = std::max(1, (n + actualCols - 1) / actualCols);
        int idealH = g_v.S(42 + 36 + 32) + rows * g_v.S(162) + std::max(0, rows - 1) * g_v.S(12);
        int h = std::min(maxH, std::max(g_v.S(320), idealH));
        int x = mi.rcWork.left + (monW - w) / 2;
        int y = mi.rcWork.top + (monH - h) / 2;
        SetWindowPos(g_v.hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
        SetWindowPos(g_v.hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    if (!g_v.folderItems.empty()) {
        auto *args = new FolderThumbTaskArgs();
        args->targetWnd = g_v.hwnd;
        args->pLiveGen = &g_v.generation;
        args->generation = gen;
        args->items.reserve(g_v.folderItems.size());
        for (const auto &it : g_v.folderItems) args->items.emplace_back(it.path, it.isDirectory);
        HANDLE ht = CreateThread(nullptr, 0, FolderThumbsThreadProc, args, 0, nullptr);
        if (ht) CloseHandle(ht);
        else delete args;
    }

    InvalidateRect(g_v.hwnd, nullptr, FALSE);
}

static void StartLoadFile(const std::wstring &path, int pageIndex) {
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        StartLoadFolderGrid(path);
        return;
    }

    LONG gen = InterlockedIncrement(&g_v.generation);
    FreeFolderItems();
    g_v.folderPath.clear();
    g_v.currentPage = pageIndex;
    g_v.fitMode = true;
    g_v.panX = 0.0;
    g_v.panY = 0.0;
    g_v.textScrollY = 0;
    g_v.upgradingToHd = true;
    g_v.shimmerPhase = 0;
    SetTimer(g_v.hwnd, kTimerShimmerId, 32, nullptr);

    FreeRenderResult(g_v.current);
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

    auto *args = new RenderTaskArgs();
    args->targetWnd = g_v.hwnd;
    args->pLiveGen = &g_v.generation;
    args->generation = gen;
    args->filePath = path;
    args->maxEdgePx = g_v.fullPrecisionMode ? 0 : 2200;
    args->pageIndex = pageIndex;

    HANDLE ht = CreateThread(nullptr, 0, PreviewRenderThreadProc, args, 0, nullptr);
    if (ht) CloseHandle(ht);
    else delete args;

    InvalidateRect(g_v.hwnd, nullptr, FALSE);
}

static void DrawPillRect(HDC hdc, RECT rc, int radius, COLORREF fill, COLORREF border) {
    HBRUSH hbr = CreateSolidBrush(fill);
    HPEN hpen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, hbr);
    HGDIOBJ op = SelectObject(hdc, hpen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(hbr);
    DeleteObject(hpen);
}

static void DrawCheckerboard(HDC hdc, RECT rc, int tileSz) {
    HBRUSH brA = CreateSolidBrush(RGB(38, 40, 46));
    HBRUSH brB = CreateSolidBrush(RGB(50, 53, 60));
    FillRect(hdc, &rc, brA);
    for (int y = rc.top; y < rc.bottom; y += tileSz) {
        int row = (y - rc.top) / tileSz;
        for (int x = rc.left; x < rc.right; x += tileSz) {
            int col = (x - rc.left) / tileSz;
            if (((row + col) & 1) != 0) {
                RECT tr = {x, y, std::min<LONG>(rc.right, x + tileSz), std::min<LONG>(rc.bottom, y + tileSz)};
                FillRect(hdc, &tr, brB);
            }
        }
    }
    DeleteObject(brA);
    DeleteObject(brB);
}

static void PaintFolderGrid(HDC hdc, RECT rcStage) {
    const int pad = g_v.S(16);
    const int gap = g_v.S(12);
    const int stageW = rcStage.right - rcStage.left;
    const int stageH = rcStage.bottom - rcStage.top;
    const int minTileW = g_v.S(142);
    int cols = std::max(2, (stageW - pad * 2 + gap) / (minTileW + gap));
    int tileW = (stageW - pad * 2 - gap * (cols - 1)) / cols;
    int tileH = g_v.S(162);

    int totalItems = static_cast<int>(g_v.folderItems.size());
    if (totalItems == 0) {
        SelectObject(hdc, g_v.fBody);
        SetTextColor(hdc, RGB(142, 142, 147));
        DrawTextW(hdc, L"（此文件夹为空）", -1, &rcStage, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        g_v.folderMaxScrollY = 0;
        return;
    }

    int rows = (totalItems + cols - 1) / cols;
    int contentH = pad * 2 + rows * tileH + std::max(0, rows - 1) * gap;
    g_v.folderMaxScrollY = std::max(0, contentH - stageH);
    g_v.folderScrollY = std::max(0, std::min(g_v.folderScrollY, g_v.folderMaxScrollY));

    int saveDc = SaveDC(hdc);
    IntersectClipRect(hdc, rcStage.left, rcStage.top, rcStage.right, rcStage.bottom);

    for (int i = 0; i < totalItems; ++i) {
        auto &it = g_v.folderItems[static_cast<size_t>(i)];
        int r = i / cols, c = i % cols;
        int x = rcStage.left + pad + c * (tileW + gap);
        int y = rcStage.top + pad + r * (tileH + gap) - g_v.folderScrollY;
        RECT rcTile = {x, y, x + tileW, y + tileH};
        it.rcHit = rcTile;

        if (rcTile.bottom < rcStage.top || rcTile.top > rcStage.bottom) continue;

        bool hov = (i == g_v.hoverTileIdx);
        DrawPillRect(hdc, rcTile, g_v.S(10),
                     hov ? RGB(44, 46, 54) : RGB(30, 31, 36),
                     hov ? RGB(0, 122, 255) : RGB(46, 48, 56));

        RECT rcImgBox = {x + g_v.S(8), y + g_v.S(8), x + tileW - g_v.S(8), y + tileH - g_v.S(32)};
        int bw = rcImgBox.right - rcImgBox.left;
        int bh = rcImgBox.bottom - rcImgBox.top;

        if (it.hThumb && it.thumbW > 0 && it.thumbH > 0) {
            double sc = std::min(static_cast<double>(bw) / it.thumbW, static_cast<double>(bh) / it.thumbH);
            int dw = std::max(1, static_cast<int>(round(it.thumbW * sc)));
            int dh = std::max(1, static_cast<int>(round(it.thumbH * sc)));
            int dx = rcImgBox.left + (bw - dw) / 2;
            int dy = rcImgBox.top + (bh - dh) / 2;

            if (it.hasAlpha) {
                RECT ra = {dx, dy, dx + dw, dy + dh};
                DrawCheckerboard(hdc, ra, std::max(6, g_v.S(8)));
            }
            HDC srcDc = CreateCompatibleDC(hdc);
            HGDIOBJ oldS = SelectObject(srcDc, it.hThumb);
            BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, static_cast<BYTE>(it.hasAlpha ? AC_SRC_ALPHA : 0)};
            AlphaBlend(hdc, dx, dy, dw, dh, srcDc, 0, 0, it.thumbW, it.thumbH, bf);
            SelectObject(srcDc, oldS);
            DeleteDC(srcDc);
        } else if (it.hIcon) {
            int icoSz = g_v.S(48);
            DrawIconEx(hdc, rcImgBox.left + (bw - icoSz) / 2, rcImgBox.top + (bh - icoSz) / 2,
                       it.hIcon, icoSz, icoSz, 0, nullptr, DI_NORMAL);
        } else {
            // Subtle shimmer placeholder while tile loads
            RECT rcPh = {rcImgBox.left + g_v.S(14), rcImgBox.top + g_v.S(14), rcImgBox.right - g_v.S(14), rcImgBox.bottom - g_v.S(14)};
            DrawPillRect(hdc, rcPh, g_v.S(6), RGB(38, 40, 46), RGB(44, 46, 54));
        }

        // Tiny crisp format badge pill at top-left of tile (for designer source files)
        if (!it.isDirectory && !it.extLabel.empty() && it.hThumb) {
            COLORREF bc = BadgeColorForLabel(it.extLabel);
            RECT rcTag = {x + g_v.S(10), y + g_v.S(10), x + g_v.S(44), y + g_v.S(24)};
            DrawPillRect(hdc, rcTag, g_v.S(4), bc, bc);
            SelectObject(hdc, g_v.fSmall);
            SetTextColor(hdc, RGB(255, 255, 255));
            DrawTextW(hdc, it.extLabel.c_str(), -1, &rcTag, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        }

        // Filename footer inside tile
        SelectObject(hdc, g_v.fSmall);
        SetTextColor(hdc, hov ? RGB(255, 255, 255) : RGB(214, 214, 222));
        RECT rcNm = {x + g_v.S(8), y + tileH - g_v.S(27), x + tileW - g_v.S(8), y + tileH - g_v.S(6)};
        DrawTextW(hdc, it.name.c_str(), -1, &rcNm, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    // Sleek Apple overlay scrollbar if scrollable
    if (g_v.folderMaxScrollY > 0) {
        int barH = std::max(g_v.S(32), static_cast<int>(static_cast<double>(stageH) * stageH / contentH));
        int trackH = stageH - g_v.S(12);
        int barY = rcStage.top + g_v.S(6) + static_cast<int>(static_cast<double>(g_v.folderScrollY) / g_v.folderMaxScrollY * (trackH - barH));
        RECT rcBar = {rcStage.right - g_v.S(8), barY, rcStage.right - g_v.S(3), barY + barH};
        DrawPillRect(hdc, rcBar, g_v.S(3), RGB(110, 110, 118), RGB(110, 110, 118));
    }

    RestoreDC(hdc, saveDc);
}

static void PaintViewerWindow(HWND hwnd, HDC screenDc) {
    RECT rcClient = {};
    GetClientRect(hwnd, &rcClient);
    int W = rcClient.right;
    int H = rcClient.bottom;
    if (W <= 0 || H <= 0) return;

    HDC hdc = CreateCompatibleDC(screenDc);
    HBITMAP hBack = CreateCompatibleBitmap(screenDc, W, H);
    HGDIOBJ oldBack = SelectObject(hdc, hBack);

    const int hdrH = g_v.S(42);
    const int hudH = g_v.S(36);
    RECT rcStage = {0, hdrH, W, H - hudH};

    HBRUSH brStage = CreateSolidBrush(RGB(22, 22, 24));
    FillRect(hdc, &rcClient, brStage);
    DeleteObject(brStage);

    SetBkMode(hdc, TRANSPARENT);
    if (g_v.current) {
        if (g_v.current->kind == PreviewContentKind::FolderGrid) {
            PaintFolderGrid(hdc, rcStage);
        } else if (g_v.current->kind == PreviewContentKind::Visual && g_v.current->visual.hBitmap) {
            double z = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
            g_v.zoom = z;
            int drawW = std::max(1, static_cast<int>(round(g_v.current->visual.renderedWidth * z)));
            int drawH = std::max(1, static_cast<int>(round(g_v.current->visual.renderedHeight * z)));
            int cx = (rcStage.left + rcStage.right) / 2 + static_cast<int>(round(g_v.panX));
            int cy = (rcStage.top + rcStage.bottom) / 2 + static_cast<int>(round(g_v.panY));
            int dx = cx - drawW / 2;
            int dy = cy - drawH / 2;

            int saveDc = SaveDC(hdc);
            IntersectClipRect(hdc, rcStage.left, rcStage.top, rcStage.right, rcStage.bottom);

            RECT rcArt = {dx, dy, dx + drawW, dy + drawH};
            if (g_v.current->visual.hasTransparency) {
                DrawCheckerboard(hdc, rcArt, std::max(8, g_v.S(10)));
            } else {
                RECT rcFrame = {dx - 1, dy - 1, dx + drawW + 1, dy + drawH + 1};
                HBRUSH brBd = CreateSolidBrush(RGB(52, 52, 58));
                FrameRect(hdc, &rcFrame, brBd);
                DeleteObject(brBd);
            }

            HDC srcDc = CreateCompatibleDC(hdc);
            HGDIOBJ oldSrc = SelectObject(srcDc, g_v.current->visual.hBitmap);
            BLENDFUNCTION bf = {};
            bf.BlendOp = AC_SRC_OVER;
            bf.SourceConstantAlpha = 255;
            bf.AlphaFormat = g_v.current->visual.hasTransparency ? AC_SRC_ALPHA : 0;
            AlphaBlend(hdc, dx, dy, drawW, drawH, srcDc, 0, 0,
                       g_v.current->visual.renderedWidth, g_v.current->visual.renderedHeight, bf);
            SelectObject(srcDc, oldSrc);
            DeleteDC(srcDc);
            RestoreDC(hdc, saveDc);
        } else if (g_v.current->kind == PreviewContentKind::Text) {
            int saveDc = SaveDC(hdc);
            IntersectClipRect(hdc, rcStage.left, rcStage.top, rcStage.right, rcStage.bottom);
            RECT rcTxt = {rcStage.left + g_v.S(24), rcStage.top + g_v.S(16) - g_v.textScrollY,
                          rcStage.right - g_v.S(24), rcStage.bottom + g_v.S(8000)};
            SelectObject(hdc, g_v.fMono);
            SetTextColor(hdc, RGB(226, 232, 240));
            DrawTextW(hdc, g_v.current->textContent.c_str(), -1, &rcTxt, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS);
            RestoreDC(hdc, saveDc);
        } else if (g_v.current->kind == PreviewContentKind::InfoCard) {
            int cardW = std::min(W - g_v.S(80), g_v.S(460));
            int cardH = g_v.S(210);
            RECT rcCard = {(W - cardW) / 2, rcStage.top + ((rcStage.bottom - rcStage.top) - cardH) / 2,
                           (W + cardW) / 2, rcStage.top + ((rcStage.bottom - rcStage.top) + cardH) / 2};
            DrawPillRect(hdc, rcCard, g_v.S(14), RGB(32, 32, 36), RGB(56, 56, 62));

            int icoSz = g_v.S(56);
            if (g_v.current->hShellIcon) {
                DrawIconEx(hdc, (W - icoSz) / 2, rcCard.top + g_v.S(22), g_v.current->hShellIcon, icoSz, icoSz, 0, nullptr, DI_NORMAL);
            }
            SelectObject(hdc, g_v.fLarge);
            SetTextColor(hdc, RGB(248, 250, 252));
            RECT rcN = {rcCard.left + g_v.S(20), rcCard.top + g_v.S(88), rcCard.right - g_v.S(20), rcCard.top + g_v.S(116)};
            std::wstring fn = FileNameOf(g_v.current->filePath);
            DrawTextW(hdc, fn.c_str(), -1, &rcN, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

            SelectObject(hdc, g_v.fBody);
            SetTextColor(hdc, RGB(158, 158, 166));
            wchar_t meta[256] = {};
            _snwprintf(meta, 255, L"%ls  ·  %ls  ·  %ls",
                       g_v.current->typeDesc.empty() ? L"文件" : g_v.current->typeDesc.c_str(),
                       FormatFileSizeW(g_v.current->fileSizeBytes).c_str(),
                       g_v.current->modifiedTime.c_str());
            RECT rcM = {rcCard.left + g_v.S(20), rcCard.top + g_v.S(122), rcCard.right - g_v.S(20), rcCard.top + g_v.S(146)};
            DrawTextW(hdc, meta, -1, &rcM, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

            SelectObject(hdc, g_v.fSmall);
            SetTextColor(hdc, RGB(10, 132, 255));
            RECT rcH = {rcCard.left + g_v.S(20), rcCard.top + g_v.S(160), rcCard.right - g_v.S(20), rcCard.top + g_v.S(186)};
            DrawTextW(hdc, L"按 Enter 用默认程序打开   ·   按 Space / Esc 关闭", -1, &rcH, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        } else if (g_v.current->kind == PreviewContentKind::Loading) {
            SelectObject(hdc, g_v.fBody);
            SetTextColor(hdc, RGB(152, 152, 160));
            DrawTextW(hdc, L"正在加载高清原图…", -1, &rcStage, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        } else {
            SelectObject(hdc, g_v.fBody);
            SetTextColor(hdc, RGB(255, 92, 92));
            DrawTextW(hdc, g_v.current->errText.c_str(), -1, &rcStage, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        }
    }

    // Floating Left/Right file-switch chevrons (only in file view when siblings > 1)
    g_v.rcBtnPrevFile = {};
    g_v.rcBtnNextFile = {};
    if (g_v.current && g_v.current->kind != PreviewContentKind::FolderGrid && g_v.ctx.siblings.size() > 1) {
        int btnSz = g_v.S(36);
        int midY = (rcStage.top + rcStage.bottom) / 2;
        g_v.rcBtnPrevFile = {g_v.S(12), midY - btnSz / 2, g_v.S(12) + btnSz, midY + btnSz / 2};
        g_v.rcBtnNextFile = {W - g_v.S(12) - btnSz, midY - btnSz / 2, W - g_v.S(12), midY + btnSz / 2};
        auto drawArrow = [&](RECT r, const wchar_t *sym, bool hov) {
            DrawPillRect(hdc, r, g_v.S(18), hov ? RGB(64, 64, 72) : RGB(34, 34, 38), hov ? RGB(96, 96, 108) : RGB(54, 54, 60));
            SelectObject(hdc, g_v.fLarge);
            SetTextColor(hdc, hov ? RGB(255, 255, 255) : RGB(204, 204, 212));
            DrawTextW(hdc, sym, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        };
        drawArrow(g_v.rcBtnPrevFile, L"‹", g_v.hoverBtn == 7);
        drawArrow(g_v.rcBtnNextFile, L"›", g_v.hoverBtn == 8);
    }

    // Top Header Bar (42 DIPs, Apple Graphite #202023)
    RECT rcHdr = {0, 0, W, hdrH};
    HBRUSH brHdr = CreateSolidBrush(RGB(32, 32, 35));
    FillRect(hdc, &rcHdr, brHdr);
    DeleteObject(brHdr);
    RECT rcHdrLine = {0, hdrH - 1, W, hdrH};
    HBRUSH brLine = CreateSolidBrush(RGB(50, 50, 54));
    FillRect(hdc, &rcHdrLine, brLine);
    DeleteObject(brLine);

    // Subtle Apple SF-Blue progressive shimmer bar while Stage-2 HD is rendering!
    if (g_v.upgradingToHd) {
        int segW = std::max(g_v.S(120), W / 3);
        int span = W + segW;
        int posX = ((g_v.shimmerPhase * g_v.S(14)) % span) - segW;
        RECT rcProg = {std::max(0, posX), hdrH - g_v.S(2), std::min(W, posX + segW), hdrH};
        if (rcProg.right > rcProg.left) {
            HBRUSH brProg = CreateSolidBrush(RGB(10, 132, 255));
            FillRect(hdc, &rcProg, brProg);
            DeleteObject(brProg);
        }
    }

    // Optional Back button when drilled into a subfolder/file from Folder Grid!
    int lx = g_v.S(14);
    g_v.rcBtnBack = {};
    if (!g_v.backStack.empty()) {
        g_v.rcBtnBack = {lx, g_v.S(8), lx + g_v.S(58), hdrH - g_v.S(8)};
        bool hov = (g_v.hoverBtn == 9);
        DrawPillRect(hdc, g_v.rcBtnBack, g_v.S(7), hov ? RGB(62, 62, 68) : RGB(44, 44, 48), RGB(60, 60, 66));
        SelectObject(hdc, g_v.fSmall);
        SetTextColor(hdc, RGB(242, 242, 247));
        DrawTextW(hdc, L"← 返回", -1, &g_v.rcBtnBack, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        lx = g_v.rcBtnBack.right + g_v.S(8);
    }

    std::wstring badgeLbl = (g_v.current && g_v.current->visual.formatLabel[0]) ? g_v.current->visual.formatLabel : L"FILE";
    COLORREF badgeCol = BadgeColorForLabel(badgeLbl);
    SelectObject(hdc, g_v.fSmall);
    SIZE szLbl = {};
    GetTextExtentPoint32W(hdc, badgeLbl.c_str(), static_cast<int>(badgeLbl.size()), &szLbl);
    int pillW = std::max(g_v.S(38), static_cast<int>(szLbl.cx) + g_v.S(14));
    RECT rcBadge = {lx, g_v.S(10), lx + pillW, hdrH - g_v.S(10)};
    DrawPillRect(hdc, rcBadge, g_v.S(6), badgeCol, badgeCol);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, badgeLbl.c_str(), -1, &rcBadge, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    // Top-right action pills
    int rx = W - g_v.S(10);
    auto placeTopBtn = [&](RECT &outRc, int wDip, const wchar_t *txt, int id, bool isClose) {
        int bw = g_v.S(wDip);
        outRc = {rx - bw, g_v.S(8), rx, hdrH - g_v.S(8)};
        rx = outRc.left - g_v.S(6);
        bool hov = (g_v.hoverBtn == id);
        COLORREF bg = isClose ? (hov ? RGB(220, 53, 53) : RGB(44, 44, 48))
                              : (hov ? RGB(62, 62, 68) : RGB(44, 44, 48));
        COLORREF bd = hov ? RGB(88, 88, 96) : RGB(56, 56, 62);
        DrawPillRect(hdc, outRc, g_v.S(7), bg, bd);
        SelectObject(hdc, g_v.fSmall);
        SetTextColor(hdc, RGB(242, 242, 247));
        DrawTextW(hdc, txt, -1, &outRc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    };
    placeTopBtn(g_v.rcBtnClose, 30, L"✕", 4, true);
    placeTopBtn(g_v.rcBtnMax,   30, IsZoomed(hwnd) ? L"❐" : L"□", 3, false);
    if (g_v.fullPrecisionMode) {
        placeTopBtn(g_v.rcBtnMin, 30, L"—", 10, false);
    } else {
        g_v.rcBtnMin = {};
    }
    placeTopBtn(g_v.rcBtnOpen, 52, (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) ? L"打开" : L"外部", 2, false);
    if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
        placeTopBtn(g_v.rcBtnFit, 46, g_v.fitMode ? L"1:1" : L"适应", 1, false);
    } else {
        g_v.rcBtnFit = {};
    }

    std::wstring titleName = g_v.current ? FileNameOf(g_v.current->filePath) : L"FlyLook";
    if (g_v.fullPrecisionMode && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
        titleName += L"  ·  原图精度";
    }
    SelectObject(hdc, g_v.fBold);
    SetTextColor(hdc, RGB(245, 245, 247));
    RECT rcTitle = {rcBadge.right + g_v.S(10), 0, rx - g_v.S(8), hdrH};
    DrawTextW(hdc, titleName.c_str(), -1, &rcTitle, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    // Bottom HUD Info Bar (36 DIPs)
    RECT rcHud = {0, H - hudH, W, H};
    HBRUSH brHud = CreateSolidBrush(RGB(32, 32, 35));
    FillRect(hdc, &rcHud, brHud);
    DeleteObject(brHud);
    RECT rcHudLine = {0, H - hudH, W, H - hudH + 1};
    HBRUSH brLine2 = CreateSolidBrush(RGB(50, 50, 54));
    FillRect(hdc, &rcHudLine, brLine2);
    DeleteObject(brLine2);

    std::wstring leftInfo;
    if (g_v.current) {
        auto appendSep = [&](const std::wstring &part) {
            if (part.empty()) return;
            if (!leftInfo.empty()) leftInfo += L"   ·   ";
            leftInfo += part;
        };
        if (g_v.current->kind == PreviewContentKind::FolderGrid) {
            wchar_t tmp[128] = {};
            _snwprintf(tmp, 127, L"共 %zu 个项目  ·  单击任意缩略图即可高清查看", g_v.folderItems.size());
            leftInfo = tmp;
        } else if (g_v.current->kind == PreviewContentKind::Visual) {
            const auto &v = g_v.current->visual;
            wchar_t tmp[128] = {};
            if (v.pageWidthMm > 0.5f && v.pageHeightMm > 0.5f) {
                if (v.pageWidthMm >= 1000.0f || v.pageHeightMm >= 1000.0f) {
                    _snwprintf(tmp, 127, L"%.0f × %.0f mm (%.2g × %.2g m)",
                               v.pageWidthMm, v.pageHeightMm, v.pageWidthMm / 1000.0f, v.pageHeightMm / 1000.0f);
                } else {
                    _snwprintf(tmp, 127, L"%.1f × %.1f mm", v.pageWidthMm, v.pageHeightMm);
                }
                appendSep(tmp);
            }
            if (v.sourceWidth > 0 && v.sourceHeight > 0) {
                _snwprintf(tmp, 127, L"%d × %d px", v.sourceWidth, v.sourceHeight);
                appendSep(tmp);
            } else if (v.renderedWidth > 0 && v.renderedHeight > 0 && v.pageWidthMm <= 0.5f) {
                _snwprintf(tmp, 127, L"%d × %d px", v.renderedWidth, v.renderedHeight);
                appendSep(tmp);
            }
            if (v.colorInfo[0]) appendSep(v.colorInfo);
            if (g_v.current->fileSizeBytes > 0) appendSep(FormatFileSizeW(g_v.current->fileSizeBytes));
        } else if (!g_v.current->isDirectory && g_v.current->fileSizeBytes > 0) {
            appendSep(FormatFileSizeW(g_v.current->fileSizeBytes));
        }
    }

    // Multi-page switcher
    g_v.rcBtnPrevPage = {};
    g_v.rcBtnNextPage = {};
    int pageCount = (g_v.current && g_v.current->kind == PreviewContentKind::Visual) ? g_v.current->visual.pageCount : 1;
    int centerLeftLimit = W - g_v.S(170);
    if (pageCount > 1) {
        int midX = W / 2 + g_v.S(36);
        int btnW = g_v.S(26), btnH = g_v.S(22);
        int topY = H - hudH + (hudH - btnH) / 2;
        wchar_t pgTxt[64] = {};
        _snwprintf(pgTxt, 63, L"第 %d / %d 页", g_v.current->visual.currentPage + 1, pageCount);
        int txtW = g_v.S(82);
        g_v.rcBtnPrevPage = {midX - txtW / 2 - btnW - g_v.S(4), topY, midX - txtW / 2 - g_v.S(4), topY + btnH};
        g_v.rcBtnNextPage = {midX + txtW / 2 + g_v.S(4), topY, midX + txtW / 2 + btnW + g_v.S(4), topY + btnH};
        centerLeftLimit = g_v.rcBtnPrevPage.left - g_v.S(10);

        DrawPillRect(hdc, g_v.rcBtnPrevPage, g_v.S(6), g_v.hoverBtn == 5 ? RGB(68, 68, 74) : RGB(44, 44, 48), RGB(62, 62, 68));
        DrawPillRect(hdc, g_v.rcBtnNextPage, g_v.S(6), g_v.hoverBtn == 6 ? RGB(68, 68, 74) : RGB(44, 44, 48), RGB(62, 62, 68));
        SelectObject(hdc, g_v.fSmall);
        SetTextColor(hdc, RGB(242, 242, 247));
        DrawTextW(hdc, L"◀", -1, &g_v.rcBtnPrevPage, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        DrawTextW(hdc, L"▶", -1, &g_v.rcBtnNextPage, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        RECT rcPg = {g_v.rcBtnPrevPage.right, H - hudH, g_v.rcBtnNextPage.left, H};
        DrawTextW(hdc, pgTxt, -1, &rcPg, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        if (W >= g_v.S(760)) {
            SetTextColor(hdc, RGB(142, 142, 147));
            RECT rcHint = {g_v.rcBtnNextPage.right + g_v.S(8), H - hudH, W - g_v.S(155), H};
            DrawTextW(hdc, L"Shift+滚轮翻页", -1, &rcHint, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        }
    }

    SelectObject(hdc, g_v.fSmall);
    SetTextColor(hdc, RGB(174, 174, 178));
    RECT rcLeftHud = {g_v.S(14), H - hudH, std::max<LONG>(g_v.S(180), centerLeftLimit), H};
    DrawTextW(hdc, leftInfo.c_str(), -1, &rcLeftHud, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    std::wstring rightInfo;
    if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) {
        rightInfo = L"Enter 打开文件夹";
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
    RECT rcRightHud = {W - g_v.S(165), H - hudH, W - g_v.S(14), H};
    DrawTextW(hdc, rightInfo.c_str(), -1, &rcRightHud, DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    HBRUSH brOuter = CreateSolidBrush(RGB(56, 56, 58));
    FrameRect(hdc, &rcClient, brOuter);
    DeleteObject(brOuter);

    BitBlt(screenDc, 0, 0, W, H, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBack);
    DeleteObject(hBack);
    DeleteDC(hdc);
}

static void CloseViewer(HWND hwnd) {
    InterlockedIncrement(&g_v.generation);
    KillTimer(hwnd, kTimerShimmerId);
    g_v.upgradingToHd = false;
    g_v.backStack.clear();
    ShowWindow(hwnd, SW_HIDE);
    FreeRenderResult(g_v.current);
    FreeFolderItems();
    if (g_v.standaloneMode) PostQuitMessage(0);
}

static void GoBackNav() {
    if (g_v.backStack.empty()) return;
    NavHistoryEntry prev = std::move(g_v.backStack.back());
    g_v.backStack.pop_back();
    g_v.ctx = std::move(prev.ctx);
    if (!prev.folderPath.empty()) {
        StartLoadFolderGrid(prev.folderPath);
    } else if (!g_v.ctx.selectedPath.empty()) {
        StartLoadFile(g_v.ctx.selectedPath, 0);
    }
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
                if (_wcsicmp(it.path.c_str(), targetPath.c_str()) == 0) {
                    subCtx.selectedIndex = static_cast<int>(subCtx.siblings.size());
                }
                subCtx.siblings.push_back(it.path);
            }
        }
        g_v.ctx = std::move(subCtx);
        StartLoadFile(targetPath, 0);
    }
}

static void SwitchSibling(int delta) {
    if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) return;
    if (g_v.ctx.siblings.size() <= 1 || g_v.ctx.selectedIndex < 0) return;
    int n = static_cast<int>(g_v.ctx.siblings.size());
    g_v.ctx.selectedIndex = (g_v.ctx.selectedIndex + delta + n) % n;
    g_v.ctx.selectedPath = g_v.ctx.siblings[static_cast<size_t>(g_v.ctx.selectedIndex)];
    StartLoadFile(g_v.ctx.selectedPath, 0);
}

static void SwitchPage(int delta) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual || g_v.current->visual.pageCount <= 1) return;
    int pc = g_v.current->visual.pageCount;
    int np = std::max(0, std::min(pc - 1, g_v.currentPage + delta));
    if (np != g_v.currentPage) StartLoadFile(g_v.ctx.selectedPath, np);
}

static void ZoomAroundPoint(HWND hwnd, double factor, int ptX, int ptY) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::Visual) return;
    double oldZ = g_v.fitMode ? ComputeFitZoom(hwnd) : g_v.zoom;
    double newZ = std::max(0.10, std::min(10.0, oldZ * factor));
    RECT st = GetCanvasRect(hwnd);
    double cx = (st.left + st.right) * 0.5;
    double cy = (st.top + st.bottom) * 0.5;
    double relX = ptX - (cx + g_v.panX);
    double relY = ptY - (cy + g_v.panY);
    double ratio = newZ / oldZ;
    g_v.panX -= relX * (ratio - 1.0);
    g_v.panY -= relY * (ratio - 1.0);
    g_v.fitMode = false;
    g_v.zoom = newZ;
    InvalidateRect(hwnd, nullptr, FALSE);
}

static int HitTestButtons(POINT pt) {
    if (PtInRect(&g_v.rcBtnBack, pt))     return 9;
    if (PtInRect(&g_v.rcBtnFit, pt))      return 1;
    if (PtInRect(&g_v.rcBtnOpen, pt))     return 2;
    if (PtInRect(&g_v.rcBtnMin, pt))      return 10;
    if (PtInRect(&g_v.rcBtnMax, pt))      return 3;
    if (PtInRect(&g_v.rcBtnClose, pt))    return 4;
    if (PtInRect(&g_v.rcBtnPrevPage, pt)) return 5;
    if (PtInRect(&g_v.rcBtnNextPage, pt)) return 6;
    if (PtInRect(&g_v.rcBtnPrevFile, pt)) return 7;
    if (PtInRect(&g_v.rcBtnNextFile, pt)) return 8;
    return 0;
}

static int HitTestFolderTile(POINT pt) {
    if (!g_v.current || g_v.current->kind != PreviewContentKind::FolderGrid) return -1;
    RECT st = GetCanvasRect(g_v.hwnd);
    if (!PtInRect(&st, pt)) return -1;
    for (int i = 0; i < static_cast<int>(g_v.folderItems.size()); ++i) {
        if (PtInRect(&g_v.folderItems[static_cast<size_t>(i)].rcHit, pt)) return i;
    }
    return -1;
}

static LRESULT CALLBACK ViewerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_v.hwnd = hwnd;
            HMODULE hU32 = GetModuleHandleW(L"user32.dll");
            using PFN_GetDpi = UINT (WINAPI *)(HWND);
            auto pfnDpi = hU32 ? reinterpret_cast<PFN_GetDpi>(GetProcAddress(hU32, "GetDpiForWindow")) : nullptr;
            g_v.dpi = pfnDpi ? pfnDpi(hwnd) : 96;
            if (g_v.dpi < 96) g_v.dpi = 96;
            EnsureViewerFonts();

            BOOL dark = TRUE;
            DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
            DWORD corner = 2;
            DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));
            return 0;
        }
        case WM_NCCALCSIZE:
            if (wParam == TRUE) return 0;
            break;
        case WM_NCHITTEST: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            const int b = g_v.S(6);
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
            if (pt.y < g_v.S(42) && HitTestButtons(pt) == 0) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintViewerWindow(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wParam == kTimerShimmerId && g_v.upgradingToHd) {
                g_v.shimmerPhase++;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_APP_RENDER_FAST: {
            auto *fast = reinterpret_cast<RenderWorkerResult *>(lParam);
            if (!fast) return 0;
            if (fast->generation != g_v.generation || !g_v.upgradingToHd) {
                FreeRenderResult(fast);
                return 0;
            }
            FreeRenderResult(g_v.current);
            g_v.current = fast;
            g_v.fitMode = true;
            g_v.panX = 0.0; g_v.panY = 0.0;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_APP_RENDER_DONE: {
            auto *res = reinterpret_cast<RenderWorkerResult *>(lParam);
            if (!res) return 0;
            if (res->generation != g_v.generation) {
                FreeRenderResult(res);
                return 0;
            }
            bool hadFast = (g_v.current && g_v.current->isStage1Fast);
            KillTimer(hwnd, kTimerShimmerId);
            g_v.upgradingToHd = false;
            FreeRenderResult(g_v.current);
            g_v.current = res;
            g_v.fitMode = true;
            g_v.panX = 0.0; g_v.panY = 0.0;
            if (res->kind == PreviewContentKind::Visual && !IsZoomed(hwnd) && !hadFast) {
                PositionWindowSmart(hwnd, g_v.ctx.sourceHwnd, res->visual.renderedWidth, res->visual.renderedHeight, false);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_APP_FOLDER_TILE_DONE: {
            auto *upd = reinterpret_cast<FolderTileUpdate *>(lParam);
            if (!upd) return 0;
            if (upd->generation == g_v.generation &&
                upd->index >= 0 && upd->index < static_cast<int>(g_v.folderItems.size())) {
                auto &it = g_v.folderItems[static_cast<size_t>(upd->index)];
                if (it.hThumb) DeleteObject(it.hThumb);
                if (it.hIcon) DestroyIcon(it.hIcon);
                it.hThumb = upd->hThumb;
                it.thumbW = upd->thumbW;
                it.thumbH = upd->thumbH;
                it.hasAlpha = upd->hasAlpha;
                it.hIcon = upd->hIcon;
                it.loaded = true;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                if (upd->hThumb) DeleteObject(upd->hThumb);
                if (upd->hIcon) DestroyIcon(upd->hIcon);
            }
            delete upd;
            return 0;
        }
        case WM_MOUSEMOVE: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (g_v.isPanning) {
                g_v.panX = g_v.panStartX + (pt.x - g_v.panStartPt.x);
                g_v.panY = g_v.panStartY + (pt.y - g_v.panStartPt.y);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            int h = HitTestButtons(pt);
            int th = (h == 0) ? HitTestFolderTile(pt) : -1;
            if (h != g_v.hoverBtn || th != g_v.hoverTileIdx) {
                g_v.hoverBtn = h;
                g_v.hoverTileIdx = th;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, (h != 0 || th >= 0) ? IDC_HAND : IDC_ARROW));
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_v.hoverBtn != 0 || g_v.hoverTileIdx != -1) {
                g_v.hoverBtn = 0;
                g_v.hoverTileIdx = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            int btn = HitTestButtons(pt);
            if (btn == 9) {
                GoBackNav();
            } else if (btn == 1) {
                g_v.fitMode = !g_v.fitMode;
                g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                g_v.panX = 0.0; g_v.panY = 0.0;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == 2) {
                if (g_v.current && !g_v.current->filePath.empty()) {
                    ShellExecuteW(nullptr, L"open", g_v.current->filePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    CloseViewer(hwnd);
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
                SwitchSibling(-1);
            } else if (btn == 8) {
                SwitchSibling(+1);
            } else {
                int tileIdx = HitTestFolderTile(pt);
                if (tileIdx >= 0) {
                    OpenFolderTile(tileIdx);
                } else if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                    g_v.isPanning = true;
                    g_v.panStartPt = pt;
                    g_v.panStartX = g_v.panX;
                    g_v.panStartY = g_v.panY;
                    SetCapture(hwnd);
                }
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (g_v.isPanning) { g_v.isPanning = false; ReleaseCapture(); }
            return 0;
        case WM_LBUTTONDBLCLK: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (pt.y >= g_v.S(42) && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                g_v.fitMode = !g_v.fitMode;
                g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                g_v.panX = 0.0; g_v.panY = 0.0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (g_v.current && g_v.current->kind == PreviewContentKind::FolderGrid) {
                g_v.folderScrollY = std::max(0, std::min(g_v.folderMaxScrollY, g_v.folderScrollY - (delta > 0 ? g_v.S(90) : -g_v.S(90))));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_v.current && g_v.current->kind == PreviewContentKind::Text) {
                g_v.textScrollY = std::max(0, g_v.textScrollY - (delta > 0 ? g_v.S(60) : -g_v.S(60)));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                bool modPageFlip = ((GetKeyState(VK_SHIFT) & 0x8000) != 0) || ((GetKeyState(VK_MENU) & 0x8000) != 0);
                if (modPageFlip && g_v.current->visual.pageCount > 1) {
                    SwitchPage(delta < 0 ? +1 : -1);
                } else {
                    POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                    ScreenToClient(hwnd, &pt);
                    ZoomAroundPoint(hwnd, (delta > 0) ? 1.18 : (1.0 / 1.18), pt.x, pt.y);
                }
            }
            return 0;
        }
        case WM_KEYDOWN: {
            switch (wParam) {
                case VK_ESCAPE:
                    CloseViewer(hwnd);
                    return 0;
                case VK_SPACE:
                    if (g_v.fullPrecisionMode && g_v.current && g_v.current->kind == PreviewContentKind::Visual) {
                        g_v.fitMode = !g_v.fitMode;
                        g_v.zoom = g_v.fitMode ? ComputeFitZoom(hwnd) : 1.0;
                        g_v.panX = 0.0; g_v.panY = 0.0;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    } else {
                        CloseViewer(hwnd);
                    }
                    return 0;
                case VK_BACK:
                    if (!g_v.backStack.empty()) GoBackNav();
                    return 0;
                case VK_LEFT:
                case VK_UP:
                    SwitchSibling(-1);
                    return 0;
                case VK_RIGHT:
                case VK_DOWN:
                    SwitchSibling(+1);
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
                    if (g_v.current && !g_v.current->filePath.empty()) {
                        ShellExecuteW(nullptr, L"open", g_v.current->filePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        CloseViewer(hwnd);
                    }
                    return 0;
                case '0':
                    g_v.fitMode = true; g_v.panX = 0; g_v.panY = 0;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case '1':
                    g_v.fitMode = false; g_v.zoom = 1.0; g_v.panX = 0; g_v.panY = 0;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                case VK_OEM_PLUS:
                case VK_ADD: {
                    RECT st = GetCanvasRect(hwnd);
                    ZoomAroundPoint(hwnd, 1.25, (st.left + st.right) / 2, (st.top + st.bottom) / 2);
                    return 0;
                }
                case VK_OEM_MINUS:
                case VK_SUBTRACT: {
                    RECT st = GetCanvasRect(hwnd);
                    ZoomAroundPoint(hwnd, 0.8, (st.left + st.right) / 2, (st.top + st.bottom) / 2);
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
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_CLOSE:
            CloseViewer(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, kTimerShimmerId);
            FreeRenderResult(g_v.current);
            FreeFolderItems();
            if (g_v.fBold)  DeleteObject(g_v.fBold);
            if (g_v.fBody)  DeleteObject(g_v.fBody);
            if (g_v.fSmall) DeleteObject(g_v.fSmall);
            if (g_v.fMono)  DeleteObject(g_v.fMono);
            if (g_v.fLarge) DeleteObject(g_v.fLarge);
            g_v.hwnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static HWND EnsureViewerWindow(HINSTANCE hInst, bool standalone, bool fullPrecision) {
    g_v.standaloneMode = standalone;
    g_v.fullPrecisionMode = fullPrecision;
    if (g_v.hwnd && IsWindow(g_v.hwnd)) return g_v.hwnd;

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

    DWORD style = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, kViewerWndClass, fullPrecision ? L"FlyLook" : L"FlyLook 预览",
                                style, 100, 100, 920, 660, nullptr, nullptr, hInst, nullptr);
    return hwnd;
}

static void OpenViewerForContext(HINSTANCE hInst, const ExplorerContext &ctx) {
    HWND hwnd = EnsureViewerWindow(hInst, false, false);
    if (!hwnd) return;
    g_v.backStack.clear();
    g_v.ctx = ctx;
    if (!IsWindowVisible(hwnd)) {
        DWORD attr = GetFileAttributesW(ctx.selectedPath.c_str());
        bool isDir = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
        PositionWindowSmart(hwnd, ctx.sourceHwnd, 0, 0, isDir);
    }
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    StartLoadFile(ctx.selectedPath, 0);
}

// ============================================================================
// Global Low-Level Spacebar Hook + System Tray Host
// ============================================================================

static HHOOK g_kbHook = nullptr;
static HWND  g_trayHwnd = nullptr;
static bool  g_trayPaused = false;
static bool  g_spaceIsDown = false;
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
    if (nCode == HC_ACTION && !g_trayPaused && lParam) {
        const auto *kb = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lParam);
        if (kb->vkCode == VK_SPACE) {
            if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                g_spaceIsDown = false;
            } else if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                if (g_spaceIsDown) return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ||
                    (GetAsyncKeyState(VK_MENU)    & 0x8000) ||
                    (GetAsyncKeyState(VK_SHIFT)   & 0x8000) ||
                    (GetAsyncKeyState(VK_LWIN)    & 0x8000) ||
                    (GetAsyncKeyState(VK_RWIN)    & 0x8000)) {
                    return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
                }

                HWND fg = GetForegroundWindow();
                if (g_v.hwnd && IsWindowVisible(g_v.hwnd) && fg == g_v.hwnd) {
                    g_spaceIsDown = true;
                    PostMessageW(g_trayHwnd, WM_APP_TRIGGER_SPACE, 1, reinterpret_cast<LPARAM>(fg));
                    return 1;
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

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static UINT wmTaskbarCreated = 0;
    if (msg == WM_CREATE) { wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated"); return 0; }
    if (wmTaskbarCreated && msg == wmTaskbarCreated) { Shell_NotifyIconW(NIM_ADD, &g_nid); return 0; }

    switch (msg) {
        case WM_APP_TRIGGER_SPACE: {
            if (wParam == 1) {
                if (g_v.hwnd && IsWindowVisible(g_v.hwnd)) CloseViewer(g_v.hwnd);
                return 0;
            }
            HWND fg = reinterpret_cast<HWND>(lParam);
            ExplorerContext ctx;
            if (QueryExplorerSelection(fg, ctx) && !ctx.selectedPath.empty()) {
                if (g_v.hwnd && IsWindowVisible(g_v.hwnd) && g_v.backStack.empty() &&
                    _wcsicmp(g_v.ctx.selectedPath.c_str(), ctx.selectedPath.c_str()) == 0) {
                    CloseViewer(g_v.hwnd);
                } else {
                    OpenViewerForContext(GetModuleHandleW(nullptr), ctx);
                }
            }
            return 0;
        }
        case WM_APP_TRAY_ICON: {
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                POINT pt = {};
                GetCursorPos(&pt);
                HMENU hMenu = CreatePopupMenu();
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_OPEN_SETTINGS, L"打开 FlyLook 偏好设置");
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_REFRESH_CACHE, L"无感刷新缩略图缓存");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(hMenu, MF_STRING | (g_trayPaused ? MF_CHECKED : 0), IDM_TRAY_TOGGLE_PAUSE, L"暂停按空格高清预览");
                AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(hMenu, MF_STRING, IDM_TRAY_EXIT, L"退出 FlyLook 托盘");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(hMenu);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                ShellExecuteW(nullptr, L"open", GetExePath().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
            return 0;
        }
        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case IDM_TRAY_OPEN_SETTINGS:
                    ShellExecuteW(nullptr, L"open", GetExePath().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                case IDM_TRAY_REFRESH_CACHE:
                    RefreshSystemThumbCache();
                    break;
                case IDM_TRAY_TOGGLE_PAUSE:
                    g_trayPaused = !g_trayPaused;
                    wcscpy(g_nid.szTip, g_trayPaused ? L"FlyLook（空格预览已暂停）" : L"FlyLook — 按空格高清快看已就绪");
                    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
                    break;
                case IDM_TRAY_EXIT:
                    DestroyWindow(hwnd);
                    break;
            }
            return 0;
        }
        case WM_APP_QUIT_TRAY:
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = nullptr; }
            if (g_v.hwnd && IsWindow(g_v.hwnd)) DestroyWindow(g_v.hwnd);
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_nid.hIcon) { DestroyIcon(g_nid.hIcon); g_nid.hIcon = nullptr; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool IsTrayDaemonRunning() {
    return FindWindowW(kTrayWndClass, nullptr) != nullptr;
}

static void StopTrayDaemon() {
    const wchar_t *classes[] = {kTrayWndClass, L"FlyPictureTrayHostWindow"};
    for (const wchar_t *cls : classes) {
        HWND h = FindWindowW(cls, nullptr);
        if (h) {
            PostMessageW(h, WM_APP_QUIT_TRAY, 0, 0);
            for (int i = 0; i < 20; ++i) {
                Sleep(40);
                if (!FindWindowW(cls, nullptr)) break;
            }
        }
    }
}

static void StartTrayDaemon(const std::wstring &exePath) {
    if (IsTrayDaemonRunning()) return;
    std::wstring cmd = L"\"" + exePath + L"\" --tray";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exePath.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                       DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static void SetAutoStartTray(bool enable, const std::wstring &exePath) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunRegKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        if (enable) {
            std::wstring val = L"\"" + exePath + L"\" --tray";
            RegSetValueExW(hk, kRunValueName, 0, REG_SZ,
                           reinterpret_cast<const BYTE *>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(hk, kRunValueName);
        }
        RegCloseKey(hk);
    }
}

static int RunTrayDaemon(HINSTANCE hInstance) {
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, kTrayMutexName);
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = TrayWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = kTrayWndClass;
    RegisterClassExW(&wc);

    g_trayHwnd = CreateWindowExW(0, kTrayWndClass, L"FlyLookTray", 0, 0, 0, 0, 0,
                                 nullptr, nullptr, hInstance, nullptr);
    if (!g_trayHwnd) { CloseHandle(hMutex); return 1; }

    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_trayHwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_APP_TRAY_ICON;
    g_nid.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    wcscpy(g_nid.szTip, L"FlyLook — 按空格高清快看已就绪");
    Shell_NotifyIconW(NIM_ADD, &g_nid);

    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInstance, 0);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CloseHandle(hMutex);
    return 0;
}

static int RunStandaloneViewer(HINSTANCE hInstance, const std::wstring &targetPath, bool fullPrecision) {
    HWND hwnd = EnsureViewerWindow(hInstance, true, fullPrecision);
    if (!hwnd) return 1;

    ExplorerContext ctx;
    ctx.selectedPath = targetPath;
    DWORD attr = GetFileAttributesW(targetPath.c_str());
    bool isDir = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
    if (!isDir) PopulateDirectorySiblingsFallback(ctx);
    g_v.ctx = ctx;

    PositionWindowSmart(hwnd, nullptr, 0, 0, isDir);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    StartLoadFile(targetPath, 0);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

} // namespace FlyPreview
