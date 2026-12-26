// FlyLookApp.cpp — FlyLook v1.4.0 Taste × Apple Multi-Theme Direct2D Control Panel,
// Zero-Downtime Hot-Updater, Installer & GPU Spacebar HD Preview
// Zero external dependencies (pure Win32 + Direct2D + DirectWrite + WinHTTP + DWM, Per-Monitor DPI v2, no UAC)
// Modes: GUI (double-click) | <filepath> | --tray | --preview <file> | --view <file> | --install | --uninstall | --refresh | --post-update <tag>

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <winhttp.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <objbase.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

static const wchar_t *kAppName       = L"FlyLook";
static const wchar_t *kAppVersion    = L"v1.9.7";
static const wchar_t *kCfgRegKey     = L"Software\\FlyLook";
static const wchar_t *kThumbIid      = L"{e357fccd-a995-4576-b01f-234630154e96}";
static const wchar_t *kWinPhotoClsid = L"{C7657C4A-9F68-40fa-A4DF-96BC08EB3551}";
static const wchar_t *kIconFbClsid   = L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30E}";
static const wchar_t *kUniversalThumbClsid = L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D312}";
static const wchar_t *kSageClsid     = L"{4A34B3E3-F50E-4FF6-8979-7E4176466FF2}";

struct FormatDef {
    const wchar_t *ext;
    const wchar_t *clsid;
    const wchar_t *providerName;
    bool commonPreset;
    bool preserveOverlay;
    uint32_t dotRgb; // Signature subtle format accent dot (0xRRGGBB)
};

static const FormatDef kFormats[] = {
    {L".ai",       L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D301}", L"FlyLook (AI)",       true,  true,  0xF58210},
    {L".pdf",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D305}", L"FlyLook (PDF)",      true,  false, 0xDC2E2E},
    {L".psd",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D302}", L"FlyLook (PSD)",      true,  true,  0x0084E8},
    {L".psb",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D306}", L"FlyLook (PSB)",      true,  true,  0x0084E8},
    {L".svg",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D303}", L"FlyLook (SVG)",      true,  false, 0x16A34A},
    {L".eps",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D304}", L"FlyLook (EPS)",      true,  true,  0x8B44D6},
    {L".cdr",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D307}", L"FlyLook (CDR)",      true,  true,  0x16A34A},
    {L".sketch",   L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D308}", L"FlyLook (SKETCH)",   false, false, 0xE6A50C},
    {L".fig",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D309}", L"FlyLook (FIG)",      false, false, 0xA259FF},
    {L".afdesign", L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"FlyLook (Affinity)", false, false, 0x2A86D2},
    {L".afphoto",  L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"FlyLook (Affinity)", false, false, 0x9B51E0},
    {L".afpub",    L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"FlyLook (Affinity)", false, false, 0xF2994A},
    {L".tga",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30B}", L"FlyLook (TGA)",      false, false, 0x64748B},
    {L".hdr",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30C}", L"FlyLook (HDR)",      false, false, 0x7C3AED},
    {L".dds",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30D}", L"FlyLook (DDS)",      false, false, 0x059669},
    {L".dwg",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30F}", L"FlyLook (DWG)",      true,  true,  0x0D9488},
    {L".dxf",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D310}", L"FlyLook (DXF)",      true,  true,  0x0891B2},
    {L".dwf",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D311}", L"FlyLook (DWF)",      false, false, 0x0284C7},
};
static constexpr int kNumFormats = static_cast<int>(sizeof(kFormats) / sizeof(kFormats[0]));

static const wchar_t *kStdImageExts[] = {
    L".jpg", L".jpeg", L".jfif", L".png", L".gif", L".bmp", L".webp", L".tif", L".tiff", L".heic", L".avif"
};

static const wchar_t *kViewerAssocExts[] = {
    L".jpg", L".jpeg", L".jfif", L".png", L".webp", L".gif", L".bmp", L".tif", L".tiff",
    L".ico", L".heic", L".avif", L".tga", L".hdr", L".dds"
};

// Design / vector / CAD formats MUST NOT be claimed as default "open" app via Capabilities\FileAssociations,
// otherwise double-clicking Vector Smart Objects (.pdf/.svg) in Photoshop opens FlyLook instead of Illustrator!
static const wchar_t *kLegacyNonDefaultExts[] = {
    L".svg", L".pdf", L".dwg", L".dxf"
};

static bool IsOurClsid(const std::wstring &val) {
    if (_wcsicmp(val.c_str(), kIconFbClsid) == 0) return true;
    for (int i = 0; i < kNumFormats; ++i) {
        if (_wcsicmp(val.c_str(), kFormats[i].clsid) == 0) return true;
    }
    return false;
}

// ============================================================================
// Registry & System Helpers
// ============================================================================

static bool RegWriteString(HKEY root, const wchar_t *subKey, const wchar_t *valName, const wchar_t *data) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) != ERROR_SUCCESS) return false;
    DWORD cb = static_cast<DWORD>((wcslen(data) + 1) * sizeof(wchar_t));
    LONG rc = RegSetValueExW(hk, valName, 0, REG_SZ, reinterpret_cast<const BYTE *>(data), cb);
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

static bool RegWriteDword(HKEY root, const wchar_t *subKey, const wchar_t *valName, DWORD val) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) != ERROR_SUCCESS) return false;
    LONG rc = RegSetValueExW(hk, valName, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&val), sizeof(val));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

static bool RegWriteMultiSz(HKEY root, const wchar_t *subKey, const wchar_t *valName, const std::vector<std::wstring> &items) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) != ERROR_SUCCESS) return false;
    std::vector<wchar_t> buf;
    for (const auto &s : items) {
        if (s.empty()) continue;
        buf.insert(buf.end(), s.begin(), s.end());
        buf.push_back(L'\0');
    }
    buf.push_back(L'\0');
    if (buf.size() == 1) buf.push_back(L'\0');
    LONG rc = RegSetValueExW(hk, valName, 0, REG_MULTI_SZ,
                             reinterpret_cast<const BYTE *>(buf.data()),
                             static_cast<DWORD>(buf.size() * sizeof(wchar_t)));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

static bool RegReadString(HKEY root, const wchar_t *subKey, const wchar_t *valName, std::wstring &out) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    bool ok = false;
    if (RegQueryValueExW(hk, valName, nullptr, &type, nullptr, &cb) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && cb >= sizeof(wchar_t)) {
        std::vector<wchar_t> buf(cb / sizeof(wchar_t) + 2, L'\0');
        if (RegQueryValueExW(hk, valName, nullptr, &type, reinterpret_cast<BYTE *>(buf.data()), &cb) == ERROR_SUCCESS) {
            out = buf.data();
            ok = true;
        }
    }
    RegCloseKey(hk);
    return ok;
}

static DWORD RegReadDword(HKEY root, const wchar_t *subKey, const wchar_t *valName, DWORD defVal) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS) return defVal;
    DWORD val = defVal, type = 0, cb = sizeof(val);
    if (RegQueryValueExW(hk, valName, nullptr, &type, reinterpret_cast<BYTE *>(&val), &cb) != ERROR_SUCCESS || type != REG_DWORD) {
        val = defVal;
    }
    RegCloseKey(hk);
    return val;
}

static std::vector<std::wstring> RegReadMultiSz(HKEY root, const wchar_t *subKey, const wchar_t *valName) {
    std::vector<std::wstring> out;
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS) return out;
    DWORD type = 0, cb = 0;
    if (RegQueryValueExW(hk, valName, nullptr, &type, nullptr, &cb) == ERROR_SUCCESS &&
        type == REG_MULTI_SZ && cb >= 2 * sizeof(wchar_t)) {
        std::vector<wchar_t> buf(cb / sizeof(wchar_t) + 2, L'\0');
        if (RegQueryValueExW(hk, valName, nullptr, &type, reinterpret_cast<BYTE *>(buf.data()), &cb) == ERROR_SUCCESS) {
            const wchar_t *p = buf.data();
            while (*p) {
                out.emplace_back(p);
                p += wcslen(p) + 1;
            }
        }
    }
    RegCloseKey(hk);
    return out;
}

static bool RegKeyExists(HKEY root, const wchar_t *subKey) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS) return false;
    RegCloseKey(hk);
    return true;
}

static void RegDeleteValueSafe(HKEY root, const wchar_t *subKey, const wchar_t *valName) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
        RegDeleteValueW(hk, valName);
        RegCloseKey(hk);
    }
}

static std::wstring GetLocalAppDataDir() {
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf))) return buf;
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    return (n > 0 && n < MAX_PATH) ? std::wstring(buf) : L"";
}

static std::wstring GetInstallDir() {
    std::wstring base = GetLocalAppDataDir();
    return base.empty() ? L"" : (base + L"\\FlyLook");
}

static std::wstring GetExePath() {
    wchar_t buf[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    return buf;
}

static std::wstring GetExeDir() {
    std::wstring p = GetExePath();
    size_t pos = p.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? p.substr(0, pos) : L".";
}

static bool FileExists(const std::wstring &path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY));
}

static void KillProcessesByName(const wchar_t *exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hp) {
                    TerminateProcess(hp, 0);
                    CloseHandle(hp);
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

static bool IsProcessRunning(const wchar_t *exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) { found = true; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static void RunHiddenCmd(const std::wstring &cmdLine, DWORD timeoutMs = 8000) {
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> cmd(cmdLine.begin(), cmdLine.end());
    cmd.push_back(L'\0');
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, timeoutMs);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static bool CreateStartMenuShortcut(const std::wstring &targetExe) {
    wchar_t programsDir[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, programsDir))) return false;
    // Remove legacy shortcut if upgrading from Fly Picture
    DeleteFileW((std::wstring(programsDir) + L"\\Fly Picture.lnk").c_str());

    std::wstring lnkPath = std::wstring(programsDir) + L"\\FlyLook.lnk";
    IShellLinkW *psl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&psl))) || !psl) return false;
    psl->SetPath(targetExe.c_str());
    psl->SetDescription(L"FlyLook — 设计师极速缩略图与按空格高清快看");
    psl->SetIconLocation(targetExe.c_str(), 0);
    std::wstring workDir = GetInstallDir();
    psl->SetWorkingDirectory(workDir.c_str());

    IPersistFile *ppf = nullptr;
    bool ok = false;
    if (SUCCEEDED(psl->QueryInterface(IID_PPV_ARGS(&ppf))) && ppf) {
        ok = SUCCEEDED(ppf->Save(lnkPath.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

static void DeleteStartMenuShortcut() {
    wchar_t programsDir[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, programsDir))) {
        DeleteFileW((std::wstring(programsDir) + L"\\FlyLook.lnk").c_str());
        DeleteFileW((std::wstring(programsDir) + L"\\Fly Picture.lnk").c_str());
    }
}

static bool CopyWithSafeReplace(const std::wstring &src, const std::wstring &dst) {
    if (_wcsicmp(src.c_str(), dst.c_str()) == 0) return true;
    if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) return true;
    wchar_t suffix[64] = {};
    _snwprintf(suffix, 63, L".old_%llu", static_cast<unsigned long long>(GetTickCount64()));
    std::wstring oldPath = dst + suffix;
    if (MoveFileExW(dst.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(oldPath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) return true;
    }
    return false;
}

static void CleanupOldFilesInDir(const std::wstring &dir) {
    WIN32_FIND_DATAW fd = {};
    std::wstring pat = dir + L"\\*.old_*";
    HANDLE hf = FindFirstFileW(pat.c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                DeleteFileW((dir + L"\\" + fd.cFileName).c_str());
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
}

static void CollectCandidateProgIds(const wchar_t *ext, std::vector<std::wstring> &out) {
    std::wstring ucKey = std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\") + ext + L"\\UserChoice";
    std::wstring p;
    auto pushUnique = [&](const std::wstring &s) {
        if (s.empty() || s.find(L'\\') != std::wstring::npos || s.find(L'/') != std::wstring::npos) return;
        for (const auto &ex : out) if (_wcsicmp(ex.c_str(), s.c_str()) == 0) return;
        out.push_back(s);
    };
    if (RegReadString(HKEY_CURRENT_USER, ucKey.c_str(), L"ProgId", p)) pushUnique(p);
    std::wstring clsKey = std::wstring(L"Software\\Classes\\") + ext;
    if (RegReadString(HKEY_CURRENT_USER, clsKey.c_str(), nullptr, p)) pushUnique(p);
    if (RegReadString(HKEY_LOCAL_MACHINE, clsKey.c_str(), nullptr, p)) pushUnique(p);
}

static std::wstring DiscoverNativeDefaultIcon(const wchar_t *ext) {
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD cch = static_cast<DWORD>(ARRAYSIZE(buf));
    if (SUCCEEDED(AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_DEFAULTICON, ext, nullptr, buf, &cch)) && buf[0]) {
        if (buf[0] == L'@' && buf[1] == L'{') return L"";
        if (wcsstr(buf, L"shell32.dll,0") || wcsstr(buf, L"SHELL32.dll,0")) return L"";
        if (wcsstr(buf, L"imageres.dll")) return L"";
        return buf;
    }
    return L"";
}

// ============================================================================
// Core Operations: Options, Zero-Flicker COM Cache Purge, Install, Uninstall
// ============================================================================

struct AppOptions {
    bool enableTopBanner = true;
    bool enableExtremePadding = true;
    bool preserveTypeOverlay = true;
    bool protectStandardImages = true;
    bool enableSpacePreview = true;
    bool autoStartTray = true;
    bool assocVectorPdfDefault = false;
    bool formatEnabled[kNumFormats] = {};

    AppOptions() {
        for (int i = 0; i < kNumFormats; ++i) formatEnabled[i] = true;
    }
};

static bool IsFlyLookInstalled(int *outActiveCount = nullptr) {
    std::wstring dllPath = GetInstallDir() + L"\\FlyLook.dll";
    bool dllOk = FileExists(dllPath);
    int cnt = 0;
    for (int i = 0; i < kNumFormats; ++i) {
        std::wstring k = std::wstring(L"Software\\Classes\\") + kFormats[i].ext + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, k.c_str(), nullptr, v) &&
            _wcsicmp(v.c_str(), kFormats[i].clsid) == 0) {
            ++cnt;
        }
    }
    if (outActiveCount) *outActiveCount = cnt;
    return dllOk && cnt > 0;
}

static AppOptions LoadCurrentOptions() {
    AppOptions opt;
    bool installed = IsFlyLookInstalled();
    const wchar_t *srcKey = RegKeyExists(HKEY_CURRENT_USER, kCfgRegKey) ? kCfgRegKey : L"Software\\FlyPicture";
    opt.enableTopBanner       = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"EnableTopBanner", 1) != 0);
    opt.enableExtremePadding  = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"EnableExtremePadding", 1) != 0);
    opt.preserveTypeOverlay   = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"PreserveTypeOverlay", 1) != 0);
    opt.protectStandardImages = true;
    opt.enableSpacePreview    = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"EnableSpacePreview", 1) != 0);
    opt.autoStartTray         = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"AutoStartTray", 1) != 0);
    opt.assocVectorPdfDefault = (RegReadDword(HKEY_CURRENT_USER, srcKey, L"AssocVectorPdfDefault", 0) != 0);
    if (installed) {
        for (int i = 0; i < kNumFormats; ++i) {
            std::wstring k = std::wstring(L"Software\\Classes\\") + kFormats[i].ext + L"\\ShellEx\\" + kThumbIid;
            std::wstring v;
            opt.formatEnabled[i] = (RegReadString(HKEY_CURRENT_USER, k.c_str(), nullptr, v) &&
                                    _wcsicmp(v.c_str(), kFormats[i].clsid) == 0);
        }
    }
    return opt;
}

struct IEmptyVolumeCache_Local : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Initialize(HKEY hkRegKey, LPCWSTR pcwszVolume, LPWSTR *ppwszDisplayName,
                                                 LPWSTR *ppwszDescription, DWORD *pdwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSpaceUsed(DWORDLONG *pdwlSpaceUsed, IUnknown *picb) = 0;
    virtual HRESULT STDMETHODCALLTYPE Purge(DWORDLONG dwlSpaceToFree, IUnknown *picb) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowProperties(HWND hwnd) = 0;
    virtual HRESULT STDMETHODCALLTYPE Deactivate(DWORD *pdwFlags) = 0;
};

static bool PurgeThumbCacheViaOfficialCom() {
    static const CLSID CLSID_ThumbCacheCleanup =
        {0x889900c3, 0x59f3, 0x4c2f, {0xae, 0x21, 0xa4, 0x09, 0xea, 0x01, 0xe6, 0x05}};
    static const IID IID_IEmptyVolumeCache_Local =
        {0x8fce5227, 0x04da, 0x11d1, {0xa0, 0x04, 0x00, 0x80, 0x5f, 0x8a, 0xbe, 0x06}};

    IEmptyVolumeCache_Local *evc = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ThumbCacheCleanup, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IEmptyVolumeCache_Local, reinterpret_cast<void **>(&evc))) || !evc) {
        return false;
    }

    LPWSTR dispName = nullptr;
    LPWSTR desc = nullptr;
    DWORD flags = 0;
    bool ok = false;
    if (SUCCEEDED(evc->Initialize(nullptr, L"C:\\", &dispName, &desc, &flags))) {
        DWORDLONG space = 0;
        evc->GetSpaceUsed(&space, nullptr);
        if (SUCCEEDED(evc->Purge(static_cast<DWORDLONG>(-1), nullptr))) ok = true;
        DWORD deactFlags = 0;
        evc->Deactivate(&deactFlags);
    }
    if (dispName) CoTaskMemFree(dispName);
    if (desc) CoTaskMemFree(desc);
    evc->Release();
    return ok;
}

static void RefreshSystemThumbCache() {
    KillProcessesByName(L"dllhost.exe");
    Sleep(150);

    bool purged = PurgeThumbCacheViaOfficialCom();
    if (!purged) {
        KillProcessesByName(L"explorer.exe");
        std::wstring cacheDir = GetLocalAppDataDir() + L"\\Microsoft\\Windows\\Explorer";
        const wchar_t *patterns[] = {L"\\thumbcache_*.db", L"\\iconcache_*.db"};
        for (int attempt = 0; attempt < 6; ++attempt) {
            Sleep(120);
            for (const wchar_t *pat : patterns) {
                WIN32_FIND_DATAW fd = {};
                HANDLE hf = FindFirstFileW((cacheDir + pat).c_str(), &fd);
                if (hf != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            DeleteFileW((cacheDir + L"\\" + fd.cFileName).c_str());
                        }
                    } while (FindNextFileW(hf, &fd));
                    FindClose(hf);
                }
            }
        }
        if (!IsProcessRunning(L"explorer.exe")) {
            ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOWNORMAL);
            Sleep(600);
        }
    }

    RunHiddenCmd(L"ie4uinit.exe -show", 3000);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

#include "FlyQuickPreview.h"
#include "FlyUpdater.h"

static void CleanupLegacyFlyPictureInstall() {
    RegDeleteValueSafe(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"FlyPictureTray");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\FlyPicture");

    std::wstring legacyDir = GetLocalAppDataDir() + L"\\FlyPicture";
    if (!legacyDir.empty()) {
        std::wstring oldDll = legacyDir + L"\\FlyPicture.dll";
        std::wstring oldExe = legacyDir + L"\\FlyPicture.exe";
        if (FileExists(oldDll) && !DeleteFileW(oldDll.c_str())) MoveFileExW(oldDll.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        if (FileExists(oldExe) && !DeleteFileW(oldExe.c_str())) MoveFileExW(oldExe.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        CleanupOldFilesInDir(legacyDir);
        if (!RemoveDirectoryW(legacyDir.c_str())) MoveFileExW(legacyDir.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    }
}

static const wchar_t *kSyncRootBaseKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SyncRootManager";

static int CountUnpatchedCloudSyncRoots() {
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kSyncRootBaseKey, 0, KEY_READ, &hRoot) != ERROR_SUCCESS || !hRoot) return 0;
    int missing = 0;
    wchar_t sub[256] = {};
    for (DWORD i = 0; ; ++i) {
        DWORD sz = ARRAYSIZE(sub);
        if (RegEnumKeyExW(hRoot, i, sub, &sz, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY hSub = nullptr;
        if (RegOpenKeyExW(hRoot, sub, 0, KEY_READ, &hSub) == ERROR_SUCCESS && hSub) {
            wchar_t val[128] = {};
            DWORD valBytes = sizeof(val);
            DWORD type = 0;
            LONG rc = RegQueryValueExW(hSub, L"ThumbnailProvider", nullptr, &type, reinterpret_cast<BYTE *>(val), &valBytes);
            if (rc != ERROR_SUCCESS || type != REG_SZ || val[0] == L'\0') {
                ++missing;
            }
            RegCloseKey(hSub);
        }
    }
    RegCloseKey(hRoot);
    return missing;
}

static bool ApplyCloudSyncThumbProviders(const std::wstring &dllPath) {
    if (dllPath.empty() || !FileExists(dllPath)) return false;
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kSyncRootBaseKey, 0, KEY_READ, &hRoot) != ERROR_SUCCESS || !hRoot) return false;

    std::wstring clsidBase = std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kUniversalThumbClsid;
    bool clsidWritten = RegWriteString(HKEY_LOCAL_MACHINE, clsidBase.c_str(), nullptr, L"FlyLook Universal Thumbnail Provider") &&
                        RegWriteString(HKEY_LOCAL_MACHINE, (clsidBase + L"\\InprocServer32").c_str(), nullptr, dllPath.c_str()) &&
                        RegWriteString(HKEY_LOCAL_MACHINE, (clsidBase + L"\\InprocServer32").c_str(), L"ThreadingModel", L"Both");
    int patched = 0;
    if (clsidWritten) {
        wchar_t sub[256] = {};
        for (DWORD i = 0; ; ++i) {
            DWORD sz = ARRAYSIZE(sub);
            if (RegEnumKeyExW(hRoot, i, sub, &sz, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring subKey = std::wstring(kSyncRootBaseKey) + L"\\" + sub;
            HKEY hSub = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subKey.c_str(), 0, KEY_READ | KEY_SET_VALUE, &hSub) == ERROR_SUCCESS && hSub) {
                wchar_t val[128] = {};
                DWORD valBytes = sizeof(val);
                DWORD type = 0;
                LONG rc = RegQueryValueExW(hSub, L"ThumbnailProvider", nullptr, &type, reinterpret_cast<BYTE *>(val), &valBytes);
                if (rc != ERROR_SUCCESS || type != REG_SZ || val[0] == L'\0') {
                    if (RegSetValueExW(hSub, L"ThumbnailProvider", 0, REG_SZ,
                                       reinterpret_cast<const BYTE *>(kUniversalThumbClsid),
                                       static_cast<DWORD>((wcslen(kUniversalThumbClsid) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS) {
                        ++patched;
                    }
                }
                RegCloseKey(hSub);
            }
        }
    }
    RegCloseKey(hRoot);
    if (patched > 0) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return patched > 0;
}

static void RegisterAsDefaultImageViewer(const std::wstring &dstExe, bool assocVectorPdf = false) {
    // 1. Register ProgID FlyLook.Image (double-clicking an image opens FlyLook Official Full-Precision Viewer!)
    std::wstring openCmd = L"\"" + dstExe + L"\" \"%1\"";
    std::wstring iconLoc = L"\"" + dstExe + L"\",0";
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image", nullptr, L"FlyLook 图像");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image", L"PerceivedType", L"image");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image\\DefaultIcon", nullptr, iconLoc.c_str());
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image\\shell\\open\\command", nullptr, openCmd.c_str());

    // Bind universal IThumbnailProvider directly to FlyLook.Image so Explorer grid AND Win11 Details Pane
    // ALWAYS render crisp thumbnails for BOTH raster images AND PDF/design files associated with FlyLook!
    std::wstring dstDll = GetInstallDir() + L"\\FlyLook.dll";
    if (!FileExists(dstDll)) dstDll = GetExeDir() + L"\\FlyLook.dll";
    std::wstring clsidBase = std::wstring(L"Software\\Classes\\CLSID\\") + kUniversalThumbClsid;
    RegWriteString(HKEY_CURRENT_USER, clsidBase.c_str(), nullptr, L"FlyLook Universal Thumbnail Provider");
    RegWriteDword(HKEY_CURRENT_USER, clsidBase.c_str(), L"DisableProcessIsolation", 1);
    RegWriteString(HKEY_CURRENT_USER, (clsidBase + L"\\InprocServer32").c_str(), nullptr, dstDll.c_str());
    RegWriteString(HKEY_CURRENT_USER, (clsidBase + L"\\InprocServer32").c_str(), L"ThreadingModel", L"Both");
    RegWriteString(HKEY_CURRENT_USER,
                   (std::wstring(L"Software\\Classes\\FlyLook.Image\\ShellEx\\") + kThumbIid).c_str(),
                   nullptr, kUniversalThumbClsid);

    // 2. Register Applications\FlyLook.exe for Open With menu
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\FlyLook.exe", L"FriendlyAppName", L"FlyLook");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\FlyLook.exe\\shell\\open\\command", nullptr, openCmd.c_str());

    // 3. Official Windows RegisteredApplications + Capabilities (lets Windows Settings set FlyLook default in 1 click, overriding third-party viewers)
    RegWriteString(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities", L"ApplicationName", L"FlyLook");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities", L"ApplicationDescription",
                   L"FlyLook 设计师极速缩略图与原图高精度看图软件（支持 WebP / GIF / JPG / PNG / PSD / AI / PDF 等）");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"FlyLook", L"Software\\FlyLook\\Capabilities");

    for (const wchar_t *ext : kViewerAssocExts) {
        RegWriteString(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities\\FileAssociations", ext, L"FlyLook.Image");
        std::wstring owp = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        HKEY hk = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, owp.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
            BYTE empty = 0;
            RegSetValueExW(hk, L"FlyLook.Image", 0, REG_NONE, &empty, 0);
            RegCloseKey(hk);
        }
    }
    // Optional opt-in for .pdf / .svg default open (OFF by default so PS Vector Smart Objects stay in Illustrator)
    static const wchar_t *kOptInVecExts[] = { L".pdf", L".svg" };
    for (const wchar_t *ext : kLegacyNonDefaultExts) {
        RegDeleteValueSafe(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities\\FileAssociations", ext);
    }
    if (assocVectorPdf) {
        for (const wchar_t *ext : kOptInVecExts) {
            RegWriteString(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities\\FileAssociations", ext, L"FlyLook.Image");
            std::wstring owp = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
            HKEY hk = nullptr;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, owp.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
                BYTE empty = 0;
                RegSetValueExW(hk, L"FlyLook.Image", 0, REG_NONE, &empty, 0);
                RegCloseKey(hk);
            }
        }
    }
}

static void UnregisterDefaultImageViewer() {
    RegDeleteValueSafe(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"FlyLook");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image");
    RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\CLSID\\") + kUniversalThumbClsid).c_str());
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\FlyLook.exe");
    for (const wchar_t *ext : kViewerAssocExts) {
        std::wstring owp = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        RegDeleteValueSafe(HKEY_CURRENT_USER, owp.c_str(), L"FlyLook.Image");
    }
    for (const wchar_t *ext : kLegacyNonDefaultExts) {
        RegDeleteValueSafe(HKEY_CURRENT_USER, L"Software\\FlyLook\\Capabilities\\FileAssociations", ext);
        std::wstring owp = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        RegDeleteValueSafe(HKEY_CURRENT_USER, owp.c_str(), L"FlyLook.Image");
    }
}

static bool DoInstallOrApply(const AppOptions &opt, bool doRefreshCache, std::wstring &errMsg) {
    errMsg.clear();
    std::wstring installDir = GetInstallDir();
    if (installDir.empty()) { errMsg = L"无法定位 %LocalAppData% 目录。"; return false; }

    std::wstring dstDll = installDir + L"\\FlyLook.dll";
    std::wstring dstExe = installDir + L"\\FlyLook.exe";

    std::wstring srcDll = GetExeDir() + L"\\FlyLook.dll";
    if (!FileExists(srcDll)) srcDll = dstDll;
    if (!FileExists(srcDll)) {
        errMsg = L"未找到核心引擎文件 FlyLook.dll，请确保 FlyLook.exe 与 FlyLook.dll 位于同一文件夹。";
        return false;
    }

    CreateDirectoryW(installDir.c_str(), nullptr);
    FlyPreview::StopTrayDaemon();
    KillProcessesByName(L"dllhost.exe");
    Sleep(250);
    CleanupOldFilesInDir(installDir);
    CleanupLegacyFlyPictureInstall();

    if (!CopyWithSafeReplace(srcDll, dstDll)) {
        errMsg = L"部署 FlyLook.dll 失败（文件被占用或权限不足）。";
        return false;
    }
    CopyWithSafeReplace(GetExePath(), dstExe);

    std::wstring icaclsCmd = L"icacls \"" + installDir +
                             L"\" /grant \"*S-1-15-2-1:(OI)(CI)(RX)\" \"*S-1-15-2-2:(OI)(CI)(RX)\" \"*S-1-5-32-545:(OI)(CI)(RX)\" /Q";
    RunHiddenCmd(icaclsCmd, 6000);

    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableTopBanner",       opt.enableTopBanner ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableExtremePadding",  opt.enableExtremePadding ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"PaddingRatioPct",       62);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"PreserveTypeOverlay",   opt.preserveTypeOverlay ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"ProtectStandardImages", opt.protectStandardImages ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableSpacePreview",    opt.enableSpacePreview ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"AutoStartTray",         opt.autoStartTray ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"AssocVectorPdfDefault", opt.assocVectorPdfDefault ? 1 : 0);

    std::unordered_set<std::wstring> regClsids;
    for (int i = 0; i < kNumFormats; ++i) {
        if (regClsids.insert(kFormats[i].clsid).second) {
            std::wstring ck = std::wstring(L"Software\\Classes\\CLSID\\") + kFormats[i].clsid;
            std::wstring ik = ck + L"\\InprocServer32";
            RegWriteString(HKEY_CURRENT_USER, ck.c_str(), nullptr, kFormats[i].providerName);
            RegWriteString(HKEY_CURRENT_USER, ik.c_str(), nullptr, dstDll.c_str());
            RegWriteString(HKEY_CURRENT_USER, ik.c_str(), L"ThreadingModel", L"Both");
        }
    }
    {
        std::wstring ck = std::wstring(L"Software\\Classes\\CLSID\\") + kIconFbClsid;
        std::wstring ik = ck + L"\\InprocServer32";
        RegWriteString(HKEY_CURRENT_USER, ck.c_str(), nullptr, L"FlyLook (Native DefaultIcon Passthrough)");
        RegWriteString(HKEY_CURRENT_USER, ik.c_str(), nullptr, dstDll.c_str());
        RegWriteString(HKEY_CURRENT_USER, ik.c_str(), L"ThreadingModel", L"Both");
    }

    for (const auto &oldP : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + oldP + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && IsOurClsid(v)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }
    for (const auto &oldP : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundIconProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + oldP + L"\\ShellEx\\IconHandler";
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && IsOurClsid(v)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }

    std::vector<std::wstring> boundProgIds;
    std::vector<std::wstring> boundIconProgIds;
    std::vector<std::wstring> ownedOverlays = RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"OwnedTypeOverlayExts");
    std::vector<std::wstring> allIconScanProgIds;

    for (int i = 0; i < kNumFormats; ++i) {
        const auto &f = kFormats[i];
        std::wstring extKey = std::wstring(L"Software\\Classes\\") + f.ext;
        std::wstring shellEx = extKey + L"\\ShellEx\\" + kThumbIid;

        std::vector<std::wstring> cands;
        CollectCandidateProgIds(f.ext, cands);
        for (const auto &c : cands) allIconScanProgIds.push_back(c);

        if (opt.formatEnabled[i]) {
            RegWriteString(HKEY_CURRENT_USER, shellEx.c_str(), nullptr, f.clsid);
            RegDeleteValueSafe(HKEY_CURRENT_USER, extKey.c_str(), L"PerceivedType");

            for (const auto &progId : cands) {
                std::wstring pLm = std::wstring(L"Software\\Classes\\") + progId + L"\\ShellEx\\" + kThumbIid;
                if (RegKeyExists(HKEY_LOCAL_MACHINE, pLm.c_str()) || RegKeyExists(HKEY_CURRENT_USER, pLm.c_str())) {
                    RegWriteString(HKEY_CURRENT_USER, pLm.c_str(), nullptr, f.clsid);
                    if (std::find(boundProgIds.begin(), boundProgIds.end(), progId) == boundProgIds.end()) {
                        boundProgIds.push_back(progId);
                    }
                }
            }

            if (opt.preserveTypeOverlay && f.preserveOverlay) {
                std::wstring existingOv;
                bool hasOv = RegReadString(HKEY_CURRENT_USER, extKey.c_str(), L"TypeOverlay", existingOv);
                if (!hasOv || existingOv.empty()) {
                    std::wstring iconLoc = DiscoverNativeDefaultIcon(f.ext);
                    if (!iconLoc.empty()) {
                        RegWriteString(HKEY_CURRENT_USER, extKey.c_str(), L"TypeOverlay", iconLoc.c_str());
                        if (std::find(ownedOverlays.begin(), ownedOverlays.end(), f.ext) == ownedOverlays.end()) {
                            ownedOverlays.push_back(f.ext);
                        }
                    } else if (hasOv && existingOv.empty()) {
                        RegDeleteValueSafe(HKEY_CURRENT_USER, extKey.c_str(), L"TypeOverlay");
                    }
                }
            } else if (!opt.preserveTypeOverlay) {
                RegWriteString(HKEY_CURRENT_USER, extKey.c_str(), L"TypeOverlay", L"");
                if (std::find(ownedOverlays.begin(), ownedOverlays.end(), f.ext) == ownedOverlays.end()) {
                    ownedOverlays.push_back(f.ext);
                }
            }
        } else {
            std::wstring curVal;
            if (RegReadString(HKEY_CURRENT_USER, shellEx.c_str(), nullptr, curVal) && IsOurClsid(curVal)) {
                RegDeleteTreeW(HKEY_CURRENT_USER, shellEx.c_str());
            }
        }
    }

    // Standard raster image protection (keep JPG/PNG/GIF/BMP/WEBP/TIF on Windows native handler, neutralizing third-party viewer ProgID hijacks)
    std::vector<std::wstring> boundStdProgIds;
    for (const auto &oldP : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundStdProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + oldP + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && _wcsicmp(v.c_str(), kWinPhotoClsid) == 0) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }
    for (const wchar_t *ext : kStdImageExts) {
        std::vector<std::wstring> cands;
        CollectCandidateProgIds(ext, cands);
        for (const auto &c : cands) allIconScanProgIds.push_back(c);
        if (opt.protectStandardImages) {
            std::wstring extKey = std::wstring(L"Software\\Classes\\") + ext;
            std::wstring shellEx = extKey + L"\\ShellEx\\" + kThumbIid;
            RegWriteString(HKEY_CURRENT_USER, extKey.c_str(), L"PerceivedType", L"image");
            RegWriteString(HKEY_CURRENT_USER, shellEx.c_str(), nullptr, kWinPhotoClsid);

            // Override third-party high-precedence ProgID thumbnail hijacks (e.g. third-party viewer ProgIDs on .webp/.gif/.jpg)
            for (const auto &progId : cands) {
                std::wstring pKey = std::wstring(L"Software\\Classes\\") + progId + L"\\ShellEx\\" + kThumbIid;
                std::wstring lmVal;
                if (RegReadString(HKEY_LOCAL_MACHINE, pKey.c_str(), nullptr, lmVal) &&
                    _wcsicmp(lmVal.c_str(), kWinPhotoClsid) != 0) {
                    RegWriteString(HKEY_CURRENT_USER, pKey.c_str(), nullptr, kWinPhotoClsid);
                    if (std::find(boundStdProgIds.begin(), boundStdProgIds.end(), progId) == boundStdProgIds.end()) {
                        boundStdProgIds.push_back(progId);
                    }
                }
            }
        }
    }

    for (const auto &progId : allIconScanProgIds) {
        std::wstring ihKey = std::wstring(L"Software\\Classes\\") + progId + L"\\ShellEx\\IconHandler";
        std::wstring lmVal;
        if (RegReadString(HKEY_LOCAL_MACHINE, ihKey.c_str(), nullptr, lmVal) &&
            _wcsicmp(lmVal.c_str(), kSageClsid) == 0) {
            RegWriteString(HKEY_CURRENT_USER, ihKey.c_str(), nullptr, kIconFbClsid);
            if (std::find(boundIconProgIds.begin(), boundIconProgIds.end(), progId) == boundIconProgIds.end()) {
                boundIconProgIds.push_back(progId);
            }
        }
    }

    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundProgIds", boundProgIds);
    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundStdProgIds", boundStdProgIds);
    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundIconProgIds", boundIconProgIds);
    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"OwnedTypeOverlayExts", ownedOverlays);

    RegisterAsDefaultImageViewer(dstExe, opt.assocVectorPdfDefault);
    CreateStartMenuShortcut(dstExe);
    FlyPreview::SetAutoStartTray(opt.enableSpacePreview && opt.autoStartTray, dstExe);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

    // Universal cloud sync root fix (e.g. BaiduSyncdisk missing ThumbnailProvider in SyncRootManager):
    // Silently apply if already elevated; otherwise skip automatic UAC unless user invokes --fix-cloud-thumbs.
    if (CountUnpatchedCloudSyncRoots() > 0) {
        ApplyCloudSyncThumbProviders(GetInstallDir() + L"\\FlyLook.dll");
    }

    if (doRefreshCache) RefreshSystemThumbCache();
    if (opt.enableSpacePreview) {
        FlyPreview::StartTrayDaemon(dstExe);
        Sleep(160);
    }
    return true;
}

static bool DoUninstallAll(bool doRefreshCache) {
    FlyPreview::StopTrayDaemon();
    FlyPreview::SetAutoStartTray(false, L"");

    for (int i = 0; i < kNumFormats; ++i) {
        std::wstring shellEx = std::wstring(L"Software\\Classes\\") + kFormats[i].ext + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, shellEx.c_str(), nullptr, v) && IsOurClsid(v)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, shellEx.c_str());
        }
    }
    for (const auto &p : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + p + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && IsOurClsid(v)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }
    for (const auto &p : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundIconProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + p + L"\\ShellEx\\IconHandler";
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && IsOurClsid(v)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }
    for (const auto &ext : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"OwnedTypeOverlayExts")) {
        RegDeleteValueSafe(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\") + ext).c_str(), L"TypeOverlay");
    }

    for (const auto &p : RegReadMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundStdProgIds")) {
        std::wstring pk = std::wstring(L"Software\\Classes\\") + p + L"\\ShellEx\\" + kThumbIid;
        std::wstring v;
        if (RegReadString(HKEY_CURRENT_USER, pk.c_str(), nullptr, v) && _wcsicmp(v.c_str(), kWinPhotoClsid) == 0) {
            RegDeleteTreeW(HKEY_CURRENT_USER, pk.c_str());
        }
    }
    UnregisterDefaultImageViewer();

    std::unordered_set<std::wstring> seen;
    for (int i = 0; i < kNumFormats; ++i) {
        if (seen.insert(kFormats[i].clsid).second) {
            RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\CLSID\\") + kFormats[i].clsid).c_str());
        }
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\CLSID\\") + kIconFbClsid).c_str());
    RegDeleteTreeW(HKEY_CURRENT_USER, kCfgRegKey);

    DeleteStartMenuShortcut();
    KillProcessesByName(L"dllhost.exe");
    Sleep(300);

    std::wstring installDir = GetInstallDir();
    if (!installDir.empty()) {
        std::wstring dll = installDir + L"\\FlyLook.dll";
        if (!DeleteFileW(dll.c_str())) MoveFileExW(dll.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        CleanupOldFilesInDir(installDir);
        std::wstring exe = installDir + L"\\FlyLook.exe";
        if (_wcsicmp(GetExePath().c_str(), exe.c_str()) != 0) {
            DeleteFileW(exe.c_str());
            RemoveDirectoryW(installDir.c_str());
        } else {
            MoveFileExW(exe.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            MoveFileExW(installDir.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        }
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    if (doRefreshCache) RefreshSystemThumbCache();
    return true;
}

// ============================================================================
// Taste × Apple Multi-Theme Direct2D + DirectWrite Control Panel (v1.4.0)
// ============================================================================

namespace AppleUi {

static constexpr float kWinDipW          = 588.0f;
static constexpr float kWinDipHCollapsed = 776.0f;
static constexpr float kWinDipHExpanded  = 916.0f;
static constexpr float kMinDipW          = 520.0f;
static constexpr float kMinDipH          = 540.0f;

enum HitId {
    HIT_NONE          = 0,
    HIT_ROW_BANNER    = 1,
    HIT_ROW_PADDING   = 2,
    HIT_ROW_OVERLAY   = 3,
    HIT_ROW_SPACE     = 4,
    HIT_ROW_AUTO      = 5,
    HIT_ROW_ASSOC_VEC = 6,
    HIT_LINK_ALL      = 10,
    HIT_LINK_COMMON   = 11,
    HIT_DRAWER_TOGGLE = 12,
    HIT_LINK_WEBSITE  = 13,
    HIT_BTN_APPLY     = 20,
    HIT_BTN_REFRESH   = 21,
    HIT_BTN_UNINST    = 22,
    HIT_BTN_DEFAPP    = 23,
    HIT_BTN_UPDATE    = 24,
    HIT_THEME_BASE    = 30, // 30..34: Atelier, Apple, Studio, Auto, Glass
    HIT_FMT_BASE      = 100
};

struct RowSpec {
    HitId id;
    const wchar_t *title;
    const wchar_t *subtitle;
};

static const RowSpec kRows[6] = {
    {HIT_ROW_BANNER,    L"顶部格式色带",            L"在设计源文件顶部显示柔和色彩标识，普通图片保持纯净"},
    {HIT_ROW_PADDING,   L"超宽画板智能补白",        L"手环、横幅等极端比例画板完整展示，不丢失右下角角标"},
    {HIT_ROW_OVERLAY,   L"原生软件角标",            L"自动识别本机 AI / PS / CDR 等图标，不改动默认打开方式"},
    {HIT_ROW_SPACE,     L"按空格极速快看",          L"独立钩子微线程 + GPU 硬件加速：单图、多页 PDF 与文件夹画廊"},
    {HIT_ROW_AUTO,      L"开机自启托盘",            L"随系统静默启动空格预览守护，待机常驻内存约 2 MB"},
    {HIT_ROW_ASSOC_VEC, L"关联 PDF / 矢量默认打开", L"默认关闭；开启后可能影响 PS 双击矢量智能对象唤起 Illustrator"},
};

struct StdImgChip {
    const wchar_t *label;
    uint32_t dotRgb;
};

// Top-4 highest-frequency raster image formats (shown on home screen)
static const StdImgChip kCommonImages[4] = {
    {L".jpg",  0x0EA5E9},
    {L".png",  0x10B981},
    {L".webp", 0x14B8A6},
    {L".gif",  0xF59E0B},
};

// Additional built-in raster image formats (shown inside collapsible drawer)
static const StdImgChip kMoreImages[4] = {
    {L".bmp",         0x64748B},
    {L".tif",         0x6366F1},
    {L".ico",         0x8B5CF6},
    {L".heic / .avif",0xEC4899},
};

// Indices into kFormats[] for the 4 highest-frequency designer source formats (AI, PSD, PDF, SVG)
static const int kCommonDesignIdx[4] = {0, 2, 1, 4};
// Indices into kFormats[] for the remaining 14 specialized designer & CAD formats (shown in drawer)
static const int kMoreDesignIdx[14]  = {15, 16, 17, 6, 5, 3, 7, 8, 9, 10, 11, 12, 13, 14};

static const wchar_t *kThemeLabels[5] = {L"纸艺", L"浅色", L"暗房", L"自动", L"玻璃"};

struct State {
    HWND hwnd = nullptr;
    UINT dpi = 96;
    AppOptions opt;
    AppOptions savedOpt;
    bool isInstalled = false;
    bool trayRunning = false;
    int activeFmtCount = 0;

    int themeMode = FlyTheme::THEME_ATELIER;
    FlyTheme::Palette pal = FlyTheme::GetPalette(FlyTheme::THEME_ATELIER);
    bool formatsExpanded = false;

    // Hot-Update live state
    FlyUpdater::UpdateState updState = FlyUpdater::UpdateState::Idle;
    std::wstring updLatestTag;
    std::wstring updDownloadUrl;
    std::wstring updErr;
    int updProgress = 0;
    bool updSilentCheck = false;

    int hoverId = HIT_NONE;
    int pressedId = HIT_NONE;
    bool busy = false;
    std::wstring toastText;
    ULONGLONG toastUntil = 0;
    std::wstring startupToast;

    // Direct2D / DirectWrite resources
    ID2D1Factory *d2dFac = nullptr;
    IDWriteFactory *dwFac = nullptr;
    ID2D1HwndRenderTarget *rt = nullptr;
    ID2D1Bitmap *appIconBmp = nullptr;
    IDWriteTextFormat *tfBrand = nullptr;
    IDWriteTextFormat *tfSection = nullptr;
    IDWriteTextFormat *tfRowTitle = nullptr;
    IDWriteTextFormat *tfRowSub = nullptr;
    IDWriteTextFormat *tfChip = nullptr;
    IDWriteTextFormat *tfBtn = nullptr;
    IDWriteTextFormat *tfSmall = nullptr;
    IDWriteTextFormat *tfSmallLeft = nullptr;

    // Hit rects in DIPs
    D2D1_RECT_F rcThemeSeg[5] = {};
    D2D1_RECT_F rcBtnUpdate = {};
    D2D1_RECT_F rcBtnDefApp = {};
    D2D1_RECT_F rcLinkLogo = {};
    D2D1_RECT_F rcLinkSite = {};
    D2D1_RECT_F rcRow[6] = {};
    D2D1_RECT_F rcLinkAll = {};
    D2D1_RECT_F rcLinkCommon = {};
    D2D1_RECT_F rcDrawerToggle = {};
    D2D1_RECT_F rcFmt[kNumFormats] = {};
    D2D1_RECT_F rcBtnApply = {};
    D2D1_RECT_F rcBtnRefresh = {};
    D2D1_RECT_F rcBtnUninst = {};

    // Dynamic responsive viewport & scroll metrics (DIPs)
    float curDipW = kWinDipW;
    float curDipH = kWinDipHCollapsed;
    float cardL = 22.0f;
    float cardR = kWinDipW - 22.0f;
    float card2Bottom = 598.0f;
    float contentDipH = kWinDipHCollapsed;
    float scrollY = 0.0f;
    float maxScrollY = 0.0f;
    float winDipH = kWinDipHCollapsed;
};

static State g_st;

template <typename T>
static void SafeRel(T *&p) {
    if (p) { p->Release(); p = nullptr; }
}

static bool PtInDip(const D2D1_RECT_F &r, float x, float y) {
    return (r.right > r.left && r.bottom > r.top && x >= r.left && x <= r.right && y >= r.top && y <= r.bottom);
}

static bool AreOptionsEqual(const AppOptions &a, const AppOptions &b) {
    if (a.enableTopBanner != b.enableTopBanner ||
        a.enableExtremePadding != b.enableExtremePadding ||
        a.preserveTypeOverlay != b.preserveTypeOverlay ||
        a.enableSpacePreview != b.enableSpacePreview ||
        a.autoStartTray != b.autoStartTray ||
        a.assocVectorPdfDefault != b.assocVectorPdfDefault) return false;
    for (int i = 0; i < kNumFormats; ++i) {
        if (a.formatEnabled[i] != b.formatEnabled[i]) return false;
    }
    return true;
}

static bool IsSettingsDirty() {
    return !AreOptionsEqual(g_st.opt, g_st.savedOpt);
}

static COLORREF ToColorRef(D2D1_COLOR_F c) {
    return RGB(static_cast<BYTE>(std::min(255.0f, std::max(0.0f, c.r * 255.0f + 0.5f))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, c.g * 255.0f + 0.5f))),
               static_cast<BYTE>(std::min(255.0f, std::max(0.0f, c.b * 255.0f + 0.5f))));
}

static void SyncTitlebarTheme(HWND hwnd) {
    if (!hwnd) return;
    BOOL dark = g_st.pal.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    COLORREF capCol = ToColorRef(g_st.pal.bgCanvas);
    COLORREF txtCol = ToColorRef(g_st.pal.textPrimary);
    DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &capCol, sizeof(capCol));
    DwmSetWindowAttribute(hwnd, 36 /* DWMWA_TEXT_COLOR */,    &txtCol, sizeof(txtCol));
}

static void ResizeWindowToContent(HWND hwnd) {
    if (!hwnd) return;
    int cw = MulDiv(static_cast<int>(kWinDipW), static_cast<int>(g_st.dpi), 96);
    int ch = MulDiv(static_cast<int>(g_st.winDipH), static_cast<int>(g_st.dpi), 96);
    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    RECT rc = {0, 0, cw, ch};
    bool adjOk = false;
    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        using PFN_AdjDpi = BOOL (WINAPI *)(LPRECT, DWORD, BOOL, DWORD, UINT);
        auto pfnAdj = reinterpret_cast<PFN_AdjDpi>(GetProcAddress(hU32, "AdjustWindowRectExForDpi"));
        if (pfnAdj) adjOk = (pfnAdj(&rc, style, FALSE, 0, g_st.dpi) != FALSE);
    }
    if (!adjOk) AdjustWindowRectEx(&rc, style, FALSE, 0);
    int ww = rc.right - rc.left;
    int wh = rc.bottom - rc.top;
    SetWindowPos(hwnd, nullptr, 0, 0, ww, wh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void ComputeLayoutRects() {
    // Fluid responsive centered container (adapts cleanly from 520px compact up to 860px wide/maximized!)
    float maxContentW = 860.0f;
    float innerW = std::min(maxContentW, std::max(476.0f, g_st.curDipW - 44.0f));
    const float cardL = floorf((g_st.curDipW - innerW) * 0.5f);
    const float cardR = cardL + innerW;
    g_st.cardL = cardL;
    g_st.cardR = cardR;

    // 0. Top-right 5-segment theme control (width 225, height 28)
    const float segTotalW = 225.0f;
    const float segL = cardR - segTotalW;
    const float segW = (segTotalW - 6.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        g_st.rcThemeSeg[i] = D2D1::RectF(segL + 3.0f + i * segW, 19.0f, segL + 3.0f + (i + 1) * segW, 43.0f);
    }

    // 1. Update card action button (inside y = 78..130; 设为默认看图 moved to 文件关联 group)
    float updW = (g_st.updState == FlyUpdater::UpdateState::Available) ? 98.0f : 82.0f;
    g_st.rcBtnUpdate = D2D1::RectF(cardR - 14.0f - updW, 90.0f, cardR - 14.0f, 118.0f);

    // 2. Card 2: Grouped Preferences card (y = 166..456, 4 visible toggles + 设为默认看图)
    g_st.rcRow[0] = D2D1::RectF(cardL, 190.0f, cardR, 234.0f); // 顶部格式色带
    g_st.rcRow[1] = D2D1::RectF(0, 0, 0, 0);                  // 已移除（默认开启超宽画板智能补白）
    g_st.rcRow[2] = D2D1::RectF(cardL, 234.0f, cardR, 278.0f); // 原生软件角标
    g_st.rcRow[3] = D2D1::RectF(cardL, 300.0f, cardR, 344.0f); // 按空格极速快看
    g_st.rcRow[4] = D2D1::RectF(cardL, 344.0f, cardR, 388.0f); // 开机自启托盘
    g_st.rcRow[5] = D2D1::RectF(0, 0, 0, 0);                  // 已移除（默认关闭 PDF/矢量关联）
    g_st.rcBtnDefApp = D2D1::RectF(cardR - 114.0f, 417.0f, cardR - 16.0f, 445.0f);

    // 3. Section 3 header links (y = 469..489)
    g_st.rcLinkAll    = D2D1::RectF(cardR - 86.0f, 469.0f, cardR - 48.0f, 489.0f);
    g_st.rcLinkCommon = D2D1::RectF(cardR - 44.0f, 469.0f, cardR,         489.0f);

    for (int i = 0; i < kNumFormats; ++i) g_st.rcFmt[i] = D2D1::RectF(0, 0, 0, 0);

    const float gridL = cardL + 14.0f;
    const float gridW = (cardR - cardL) - 28.0f;
    const float gap4  = 10.0f;
    const float w4    = (gridW - gap4 * 3.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        int fi = kCommonDesignIdx[i];
        float x = gridL + i * (w4 + gap4);
        g_st.rcFmt[fi] = D2D1::RectF(x, 580.0f, x + w4, 610.0f);
    }

    g_st.rcDrawerToggle = D2D1::RectF(cardL, 622.0f, cardR, 658.0f);

    if (g_st.formatsExpanded) {
        int moreCols = (innerW >= 680.0f) ? 7 : 5;
        int moreRows = (14 + moreCols - 1) / moreCols;
        const float gapM = 8.0f;
        const float wM   = (gridW - gapM * (moreCols - 1)) / static_cast<float>(moreCols);
        for (int i = 0; i < 14; ++i) {
            int fi = kMoreDesignIdx[i];
            int r = i / moreCols, c = i % moreCols;
            float x = gridL + c * (wM + gapM);
            float y = 680.0f + r * 35.0f;
            g_st.rcFmt[fi] = D2D1::RectF(x, y, x + wM, y + 28.0f);
        }
        float imgSubY = 680.0f + moreRows * 35.0f + 4.0f;
        g_st.card2Bottom = imgSubY + 56.0f;
        g_st.contentDipH = g_st.card2Bottom + 116.0f;
        g_st.winDipH = g_st.contentDipH;
    } else {
        g_st.card2Bottom = 660.0f;
        g_st.contentDipH = kWinDipHCollapsed;
        g_st.winDipH = kWinDipHCollapsed;
    }

    // 4. Footer: only 2 primary buttons side by side + demoted centered red uninstall link below
    float fy = g_st.card2Bottom + 16.0f;
    float gapBtn = 12.0f;
    float refW = std::min(196.0f, std::max(150.0f, innerW * 0.34f));
    float applyW = std::max(190.0f, innerW - refW - gapBtn);
    g_st.rcBtnApply   = D2D1::RectF(cardL,                          fy, cardL + applyW,                  fy + 38.0f);
    g_st.rcBtnRefresh = D2D1::RectF(g_st.rcBtnApply.right + gapBtn, fy, cardR,                           fy + 38.0f);
    float linkW = 92.0f;
    float midX = (cardL + cardR) * 0.5f;
    g_st.rcBtnUninst  = D2D1::RectF(midX - linkW * 0.5f, fy + 68.0f, midX + linkW * 0.5f, fy + 88.0f);

    g_st.maxScrollY = std::max(0.0f, g_st.contentDipH - g_st.curDipH);
    g_st.scrollY = std::max(0.0f, std::min(g_st.scrollY, g_st.maxScrollY));
}

static void DiscardRenderTarget() {
    SafeRel(g_st.appIconBmp);
    SafeRel(g_st.rt);
}

static ID2D1Bitmap *LoadAppIconD2D(ID2D1RenderTarget *rt) {
    HICON hIco = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 96, 96, LR_DEFAULTCOLOR));
    if (!hIco) return nullptr;

    IWICImagingFactory *wic = nullptr;
    ID2D1Bitmap *bmp = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) && wic) {
        IWICBitmap *wb = nullptr;
        if (SUCCEEDED(wic->CreateBitmapFromHICON(hIco, &wb)) && wb) {
            IWICFormatConverter *conv = nullptr;
            if (SUCCEEDED(wic->CreateFormatConverter(&conv)) && conv) {
                if (SUCCEEDED(conv->Initialize(wb, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                               nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
                    rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
                }
                conv->Release();
            }
            wb->Release();
        }
        wic->Release();
    }
    DestroyIcon(hIco);
    return bmp;
}

static bool EnsureDeviceResources(HWND hwnd) {
    if (!g_st.d2dFac) {
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_st.d2dFac))) return false;
    }
    if (!g_st.dwFac) {
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown **>(&g_st.dwFac)))) return false;
        auto mkFmt = [&](const wchar_t *face, DWRITE_FONT_WEIGHT w, float sz,
                         DWRITE_TEXT_ALIGNMENT hAlign, DWRITE_PARAGRAPH_ALIGNMENT vAlign) -> IDWriteTextFormat * {
            IDWriteTextFormat *tf = nullptr;
            g_st.dwFac->CreateTextFormat(face, nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sz, L"zh-CN", &tf);
            if (tf) {
                tf->SetTextAlignment(hAlign);
                tf->SetParagraphAlignment(vAlign);
                tf->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            }
            return tf;
        };
        g_st.tfBrand     = mkFmt(L"Segoe UI",           DWRITE_FONT_WEIGHT_SEMI_BOLD, 21.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfSection   = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.5f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfRowTitle  = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.5f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        g_st.tfRowSub    = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_NORMAL,    10.5f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        g_st.tfChip      = mkFmt(L"Segoe UI",           DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.5f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfBtn       = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.5f, DWRITE_TEXT_ALIGNMENT_CENTER,  DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfSmall     = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_NORMAL,    11.0f, DWRITE_TEXT_ALIGNMENT_CENTER,  DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfSmallLeft = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_NORMAL,    11.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (!g_st.rt) {
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        D2D1_SIZE_U sz = D2D1::SizeU(static_cast<UINT32>(std::max<LONG>(1, rc.right)),
                                     static_cast<UINT32>(std::max<LONG>(1, rc.bottom)));
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
        props.dpiX = static_cast<float>(g_st.dpi);
        props.dpiY = static_cast<float>(g_st.dpi);
        if (FAILED(g_st.d2dFac->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(hwnd, sz), &g_st.rt))) {
            return false;
        }
        g_st.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        g_st.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        g_st.appIconBmp = LoadAppIconD2D(g_st.rt);
    }
    return true;
}

// Crisp Lucide-style 1.5px vector icons (zero emojis!)
static void DrawLucideChevron(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float cx, float cy, bool up, D2D1_COLOR_F col) {
    br->SetColor(col);
    float dy = up ? -2.2f : 2.2f;
    rt->DrawLine(D2D1::Point2F(cx - 4.0f, cy - dy), D2D1::Point2F(cx, cy + dy), br, 1.5f);
    rt->DrawLine(D2D1::Point2F(cx, cy + dy), D2D1::Point2F(cx + 4.0f, cy - dy), br, 1.5f);
}

static void DrawLucideUpdateIcon(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float cx, float cy,
                                 FlyUpdater::UpdateState st, const FlyTheme::Palette &pal) {
    if (st == FlyUpdater::UpdateState::UpToDate) {
        br->SetColor(pal.greenSoftBg);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 11.0f, 11.0f), br);
        br->SetColor(pal.green);
        rt->DrawLine(D2D1::Point2F(cx - 4.0f, cy + 0.2f), D2D1::Point2F(cx - 1.0f, cy + 3.2f), br, 1.7f);
        rt->DrawLine(D2D1::Point2F(cx - 1.0f, cy + 3.2f), D2D1::Point2F(cx + 4.5f, cy - 3.0f), br, 1.7f);
    } else if (st == FlyUpdater::UpdateState::Available || st == FlyUpdater::UpdateState::Downloading || st == FlyUpdater::UpdateState::Applying) {
        br->SetColor(pal.accentSoftBg);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 11.0f, 11.0f), br);
        br->SetColor(pal.accent);
        // Download arrow
        rt->DrawLine(D2D1::Point2F(cx, cy - 4.5f), D2D1::Point2F(cx, cy + 3.5f), br, 1.6f);
        rt->DrawLine(D2D1::Point2F(cx - 3.2f, cy + 0.6f), D2D1::Point2F(cx, cy + 3.8f), br, 1.6f);
        rt->DrawLine(D2D1::Point2F(cx + 3.2f, cy + 0.6f), D2D1::Point2F(cx, cy + 3.8f), br, 1.6f);
        rt->DrawLine(D2D1::Point2F(cx - 4.2f, cy + 5.6f), D2D1::Point2F(cx + 4.2f, cy + 5.6f), br, 1.4f);
    } else {
        br->SetColor(pal.subtlePillBg);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 11.0f, 11.0f), br);
        br->SetColor(pal.textSecondary);
        // Minimal Lucide sparkle/circle icon
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 5.2f, 5.2f), br, 1.4f);
        rt->DrawLine(D2D1::Point2F(cx, cy - 2.4f), D2D1::Point2F(cx, cy + 0.4f), br, 1.4f);
        rt->DrawLine(D2D1::Point2F(cx, cy + 0.4f), D2D1::Point2F(cx + 2.2f, cy + 1.8f), br, 1.4f);
    }
}

static void DrawThemeToggle(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float rightX, float centerY,
                            bool on, bool disabled, bool hovered, const FlyTheme::Palette &pal) {
    const float w = 38.0f, h = 21.0f, r = h * 0.5f;
    D2D1_RECT_F tr = D2D1::RectF(rightX - w, centerY - r, rightX, centerY + r);
    float alpha = disabled ? 0.40f : 1.0f;

    D2D1_COLOR_F track = on ? pal.accent : pal.toggleOffTrack;
    track.a *= alpha;
    if (hovered && !disabled) {
        track.r = std::min(1.0f, track.r * 0.94f);
        track.g = std::min(1.0f, track.g * 0.94f);
        track.b = std::min(1.0f, track.b * 0.94f);
    }
    br->SetColor(track);
    rt->FillRoundedRectangle(D2D1::RoundedRect(tr, r, r), br);

    float knobR = 8.4f;
    float knobCx = on ? (tr.right - r) : (tr.left + r);
    br->SetColor(FlyTheme::Hex(0x000000, disabled ? 0.05f : 0.14f));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobCx, centerY + 0.9f), knobR, knobR), br);

    D2D1_COLOR_F kc = pal.toggleKnob;
    kc.a *= (disabled ? 0.80f : 1.0f);
    br->SetColor(kc);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobCx, centerY), knobR, knobR), br);
}

static bool GetRowBool(int idx) {
    switch (idx) {
        case 0: return g_st.opt.enableTopBanner;
        case 1: return g_st.opt.enableExtremePadding;
        case 2: return g_st.opt.preserveTypeOverlay;
        case 3: return g_st.opt.enableSpacePreview;
        case 4: return g_st.opt.autoStartTray && g_st.opt.enableSpacePreview;
        case 5: return g_st.opt.assocVectorPdfDefault;
    }
    return false;
}

static void DrawFormatChip(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                           const D2D1_RECT_F &cr, const wchar_t *label, uint32_t dotRgb,
                           bool active, bool hovered, bool interactive, const FlyTheme::Palette &pal) {
    D2D1_COLOR_F bg = active
        ? (hovered && interactive ? pal.subtlePillHover : (interactive ? pal.accentSoftBg : pal.subtlePillBg))
        : (hovered && interactive ? pal.cardBgHover : pal.bgCanvas);
    D2D1_COLOR_F bd = (hovered && interactive) ? pal.accent : (active ? (interactive ? pal.accent : pal.subtlePillBorder) : pal.cardBorder);

    br->SetColor(bg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(cr, 7.0f, 7.0f), br);
    br->SetColor(bd);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(cr, 7.0f, 7.0f), br, (active && interactive) ? 1.2f : 1.0f);

    float midY = (cr.top + cr.bottom) * 0.5f;
    if (interactive) {
        D2D1_RECT_F cb = D2D1::RectF(cr.left + 7.0f, midY - 6.0f, cr.left + 19.0f, midY + 6.0f);
        if (active) {
            br->SetColor(pal.accent);
            rt->FillRoundedRectangle(D2D1::RoundedRect(cb, 3.0f, 3.0f), br);
            br->SetColor(FlyTheme::Hex(0xFFFFFF));
            rt->DrawLine(D2D1::Point2F(cb.left + 2.6f, midY + 0.2f), D2D1::Point2F(cb.left + 5.0f, midY + 2.7f), br, 1.4f);
            rt->DrawLine(D2D1::Point2F(cb.left + 5.0f, midY + 2.7f), D2D1::Point2F(cb.left + 9.4f, midY - 2.6f), br, 1.4f);
        } else {
            br->SetColor(hovered ? pal.accent : pal.textMuted);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(cb, 3.0f, 3.0f), br, 1.1f);
        }
        br->SetColor(active ? pal.textPrimary : pal.textMuted);
        rt->DrawTextW(label, static_cast<UINT32>(wcslen(label)), g_st.tfChip,
                      D2D1::RectF(cr.left + 23.0f, cr.top, cr.right - 14.0f, cr.bottom), br);
        br->SetColor(active ? FlyTheme::Hex(dotRgb) : pal.textMuted);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cr.right - 9.0f, midY), 2.5f, 2.5f), br);
    } else {
        br->SetColor(FlyTheme::Hex(dotRgb));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cr.left + 11.0f, midY), 2.8f, 2.8f), br);
        br->SetColor(pal.textSecondary);
        rt->DrawTextW(label, static_cast<UINT32>(wcslen(label)), g_st.tfChip,
                      D2D1::RectF(cr.left + 19.0f, cr.top, cr.right - 4.0f, cr.bottom), br);
    }
}

static void PaintMainWindow(HWND hwnd) {
    if (!EnsureDeviceResources(hwnd)) return;
    ID2D1HwndRenderTarget *rt = g_st.rt;
    const auto &pal = g_st.pal;

    RECT rcCli = {};
    GetClientRect(hwnd, &rcCli);
    UINT pxW = static_cast<UINT>(std::max<LONG>(1, rcCli.right));
    UINT pxH = static_cast<UINT>(std::max<LONG>(1, rcCli.bottom));
    D2D1_SIZE_U cur = rt->GetPixelSize();
    if (cur.width != pxW || cur.height != pxH) rt->Resize(D2D1::SizeU(pxW, pxH));

    rt->BeginDraw();
    rt->Clear(pal.bgCanvas);
    rt->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, -g_st.scrollY));

    ID2D1SolidColorBrush *br = nullptr;
    rt->CreateSolidColorBrush(pal.textPrimary, &br);
    if (!br) { rt->EndDraw(); return; }

    const float cardL = g_st.cardL, cardR = g_st.cardR;

    // ------------------------------------------------------------------------
    // 1. Editorial Brand Header + 4-Segment Theme Switcher
    // ------------------------------------------------------------------------
    g_st.rcLinkLogo = D2D1::RectF(cardL, 14.0f, cardL + 132.0f, 60.0f);
    if (g_st.appIconBmp) {
        rt->DrawBitmap(g_st.appIconBmp, D2D1::RectF(cardL + 2.0f, 17.0f, cardL + 44.0f, 59.0f), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }

    br->SetColor(pal.textPrimary);
    rt->DrawTextW(kAppName, static_cast<UINT32>(wcslen(kAppName)), g_st.tfBrand,
                  D2D1::RectF(cardL + 56.0f, 15.0f, cardL + 168.0f, 41.0f), br);

    // Subtle version badge + clickable website link pill
    D2D1_RECT_F rcVer = D2D1::RectF(cardL + 136.0f, 19.5f, cardL + 184.0f, 37.5f);
    br->SetColor(pal.subtlePillBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcVer, 8.5f, 8.5f), br);
    br->SetColor(pal.subtlePillBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcVer, 8.5f, 8.5f), br, 1.0f);
    br->SetColor(pal.textSecondary);
    rt->DrawTextW(kAppVersion, static_cast<UINT32>(wcslen(kAppVersion)), g_st.tfSmall, rcVer, br);

    g_st.rcLinkSite = D2D1::RectF(cardL + 190.0f, 19.5f, cardL + 240.0f, 37.5f);
    bool hovSite = (g_st.hoverId == HIT_LINK_WEBSITE);
    br->SetColor(hovSite ? pal.subtlePillHover : pal.subtlePillBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcLinkSite, 8.5f, 8.5f), br);
    br->SetColor(hovSite ? pal.accent : pal.subtlePillBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcLinkSite, 8.5f, 8.5f), br, 1.0f);
    br->SetColor(hovSite ? pal.accentText : pal.textSecondary);
    rt->DrawTextW(L"官网 ↗", 4, g_st.tfSmall, g_st.rcLinkSite, br);

    // Theme Segmented Control (纸艺 | 浅色 | 暗房 | 自动 | 玻璃)
    D2D1_RECT_F rcSegTrack = D2D1::RectF(cardR - 225.0f, 16.0f, cardR, 46.0f);
    br->SetColor(pal.segTrackBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcSegTrack, 9.0f, 9.0f), br);
    for (int i = 0; i < 5; ++i) {
        bool active = (g_st.themeMode == i);
        bool hov    = (g_st.hoverId == HIT_THEME_BASE + i);
        if (active) {
            br->SetColor(pal.segActiveBg);
            rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcThemeSeg[i], 6.5f, 6.5f), br);
            br->SetColor(pal.cardBorder);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcThemeSeg[i], 6.5f, 6.5f), br, 0.8f);
        } else if (hov) {
            br->SetColor(pal.subtlePillHover);
            rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcThemeSeg[i], 6.5f, 6.5f), br);
        }
        br->SetColor(active ? pal.textPrimary : pal.textSecondary);
        rt->DrawTextW(kThemeLabels[i], static_cast<UINT32>(wcslen(kThemeLabels[i])), g_st.tfSmall, g_st.rcThemeSeg[i], br);
    }

    // Calm live status line (6px dot vertically centered with text)
    bool dirty = IsSettingsDirty();
    br->SetColor(g_st.isInstalled ? (dirty ? pal.accent : pal.green) : pal.textMuted);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cardL + 60.0f, 52.5f), 3.0f, 3.0f), br);
    wchar_t stLine[160] = {};
    if (g_st.isInstalled) {
        const wchar_t *spaceTxt = g_st.trayRunning
            ? (g_st.opt.enableSpacePreview ? L"GPU 空格快看运行中" : L"空格快看（待保存关闭）")
            : (g_st.opt.enableSpacePreview ? (dirty ? L"空格快看待保存启用" : L"空格快看已开启") : L"空格快看未开启");
        _snwprintf(stLine, 159, L"%ls  ·  已接管 %d 种设计/CAD  ·  %ls",
                   dirty ? L"待保存" : L"已就绪", g_st.activeFmtCount, spaceTxt);
    } else {
        wcscpy(stLine, L"未安装  ·  点击下方「一键安装并生效」即刻启用");
    }
    br->SetColor(pal.textSecondary);
    rt->DrawTextW(stLine, static_cast<UINT32>(wcslen(stLine)), g_st.tfRowSub,
                  D2D1::RectF(cardL + 68.0f, 45.5f, cardR, 61.5f), br);

    // ------------------------------------------------------------------------
    // 2. Card 1: Hot-Update Strip (y = 78..130)
    // ------------------------------------------------------------------------
    D2D1_RECT_F rcCardUpd = D2D1::RectF(cardL, 78.0f, cardR, 130.0f);
    br->SetColor(pal.cardBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCardUpd, 11.0f, 11.0f), br);
    br->SetColor(pal.cardBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcCardUpd, 11.0f, 11.0f), br, 1.0f);

    DrawLucideUpdateIcon(rt, br, cardL + 22.0f, 104.0f, g_st.updState, pal);

    std::wstring updTitle, updSub;
    switch (g_st.updState) {
        case FlyUpdater::UpdateState::Checking:
            updTitle = L"正在检查更新…";
            updSub   = L"正在连接 GitHub Releases 获取最新版本信息";
            break;
        case FlyUpdater::UpdateState::UpToDate:
            updTitle = L"当前已是最新版本";
            updSub   = L"所有渲染引擎与空格快看模块均已同步";
            break;
        case FlyUpdater::UpdateState::Available:
            updTitle = std::wstring(L"发现新版本 ") + g_st.updLatestTag;
            updSub   = L"点击右侧「立即热更新」零中断在线升级";
            break;
        case FlyUpdater::UpdateState::Downloading: {
            wchar_t t[96] = {};
            _snwprintf(t, 95, L"正在下载 %ls（%d%%）…", g_st.updLatestTag.c_str(), g_st.updProgress);
            updTitle = t;
            updSub   = L"下载完成后将自动热替换核心并重启托盘";
            break;
        }
        case FlyUpdater::UpdateState::Applying:
            updTitle = std::wstring(L"正在热替换 ") + g_st.updLatestTag + L"…";
            updSub   = L"正在无缝切换核心文件，请稍候 1 秒";
            break;
        case FlyUpdater::UpdateState::Error:
            updTitle = L"检查或更新未完成";
            updSub   = g_st.updErr.empty() ? L"请检查网络后重试" : g_st.updErr;
            break;
        default:
            updTitle = L"在线热升级就绪";
            updSub   = L"支持一键检查并在线热更新，告别离线包";
            break;
    }

    float updTxtR = g_st.rcBtnUpdate.left - 12.0f;
    br->SetColor(g_st.updState == FlyUpdater::UpdateState::Available ? pal.accentText : pal.textPrimary);
    rt->DrawTextW(updTitle.c_str(), static_cast<UINT32>(updTitle.size()), g_st.tfRowTitle,
                  D2D1::RectF(cardL + 40.0f, 86.0f, updTxtR, 105.0f), br);
    br->SetColor(pal.textSecondary);
    rt->DrawTextW(updSub.c_str(), static_cast<UINT32>(updSub.size()), g_st.tfRowSub,
                  D2D1::RectF(cardL + 40.0f, 105.5f, updTxtR, 123.0f), br);

    // Live download progress hairline along bottom of Card 1
    if (g_st.updState == FlyUpdater::UpdateState::Downloading || g_st.updState == FlyUpdater::UpdateState::Applying) {
        float pct = (g_st.updState == FlyUpdater::UpdateState::Applying) ? 1.0f : (static_cast<float>(g_st.updProgress) / 100.0f);
        float pw = (cardR - cardL - 22.0f) * std::max(0.06f, std::min(1.0f, pct));
        br->SetColor(pal.accent);
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cardL + 11.0f, 127.0f, cardL + 11.0f + pw, 129.5f), 1.2f, 1.2f), br);
    }

    // Button: 检查更新 / 立即热更新
    {
        bool isAvail = (g_st.updState == FlyUpdater::UpdateState::Available);
        bool isBusyUpd = (g_st.updState == FlyUpdater::UpdateState::Checking ||
                          g_st.updState == FlyUpdater::UpdateState::Downloading ||
                          g_st.updState == FlyUpdater::UpdateState::Applying);
        bool hov = (!isBusyUpd && g_st.hoverId == HIT_BTN_UPDATE);
        D2D1_COLOR_F bg = isAvail ? (hov ? pal.primaryBtnHover : pal.primaryBtnBg)
                                  : (hov ? pal.subtlePillHover : pal.subtlePillBg);
        br->SetColor(bg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnUpdate, 7.5f, 7.5f), br);
        if (!isAvail) {
            br->SetColor(pal.subtlePillBorder);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnUpdate, 7.5f, 7.5f), br, 1.0f);
        }
        const wchar_t *uTxt = isAvail ? L"立即热更新" : (isBusyUpd ? L"处理中…" : L"检查更新");
        br->SetColor(isAvail ? pal.primaryBtnText : (isBusyUpd ? pal.textMuted : pal.textPrimary));
        rt->DrawTextW(uTxt, static_cast<UINT32>(wcslen(uTxt)), g_st.tfSmall, g_st.rcBtnUpdate, br);
        if (isAvail) {
            D2D1_ELLIPSE dot = D2D1::Ellipse(D2D1::Point2F(g_st.rcBtnUpdate.right - 2.0f, g_st.rcBtnUpdate.top + 2.0f), 4.5f, 4.5f);
            br->SetColor(FlyTheme::Hex(0xEF4444));
            rt->FillEllipse(dot, br);
            br->SetColor(FlyTheme::Hex(0xFFFFFF, 0.85f));
            rt->DrawEllipse(dot, br, 1.0f);
        }
    }

    // ------------------------------------------------------------------------
    // 3. Section 2: Preferences Grouped Card (y = 166..456)
    // ------------------------------------------------------------------------
    br->SetColor(pal.textMuted);
    rt->DrawTextW(L"核心偏好", 4, g_st.tfSection, D2D1::RectF(cardL + 6.0f, 144.0f, cardL + 200.0f, 162.0f), br);

    D2D1_RECT_F rcCardPref = D2D1::RectF(cardL, 166.0f, cardR, 456.0f);
    br->SetColor(pal.cardBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCardPref, 11.0f, 11.0f), br);

    auto drawPrefGroupLabel = [&](const wchar_t *txt, float yTop, bool withDivider) {
        if (withDivider) {
            br->SetColor(pal.divider);
            rt->DrawLine(D2D1::Point2F(cardL + 16.0f, yTop - 3.0f), D2D1::Point2F(cardR - 16.0f, yTop - 3.0f), br, 1.0f);
        }
        br->SetColor(pal.textMuted);
        rt->DrawTextW(txt, static_cast<UINT32>(wcslen(txt)), g_st.tfRowSub,
                      D2D1::RectF(cardL + 16.0f, yTop + 1.0f, cardR - 16.0f, yTop + 17.0f), br);
    };
    drawPrefGroupLabel(L"显示与外观", 172.0f, false);
    drawPrefGroupLabel(L"交互与后台", 282.0f, true);
    drawPrefGroupLabel(L"文件关联",   392.0f, true);

    for (int i = 0; i < 6; ++i) {
        if (i == 1 || i == 5) continue;
        const D2D1_RECT_F &rr = g_st.rcRow[i];
        bool disabled = (i == 4 && !g_st.opt.enableSpacePreview);
        bool hovered  = (!disabled && g_st.hoverId == kRows[i].id);

        if (hovered) {
            br->SetColor(pal.cardBgHover);
            rt->FillRectangle(rr, br);
        }
        if (i == 2 || i == 4) {
            br->SetColor(pal.divider);
            rt->DrawLine(D2D1::Point2F(rr.left + 16.0f, rr.top), D2D1::Point2F(rr.right - 16.0f, rr.top), br, 1.0f);
        }

        float textAlpha = disabled ? 0.40f : 1.0f;
        D2D1_COLOR_F tc = pal.textPrimary; tc.a *= textAlpha;
        br->SetColor(tc);
        rt->DrawTextW(kRows[i].title, static_cast<UINT32>(wcslen(kRows[i].title)), g_st.tfRowTitle,
                      D2D1::RectF(rr.left + 16.0f, rr.top + 6.5f, rr.right - 70.0f, rr.top + 24.0f), br);

        D2D1_COLOR_F sc = pal.textSecondary; sc.a *= textAlpha;
        br->SetColor(sc);
        rt->DrawTextW(kRows[i].subtitle, static_cast<UINT32>(wcslen(kRows[i].subtitle)), g_st.tfRowSub,
                      D2D1::RectF(rr.left + 16.0f, rr.top + 24.5f, rr.right - 70.0f, rr.bottom - 3.0f), br);

        DrawThemeToggle(rt, br, rr.right - 16.0f, (rr.top + rr.bottom) * 0.5f,
                        GetRowBool(i), disabled, hovered, pal);
    }

    // Relocated「设为默认看图」row inside 文件关联 group (y = 410..452)
    {
        br->SetColor(pal.divider);
        rt->DrawLine(D2D1::Point2F(cardL + 16.0f, 410.0f), D2D1::Point2F(cardR - 16.0f, 410.0f), br, 1.0f);
        br->SetColor(pal.textPrimary);
        rt->DrawTextW(L"系统默认看图应用", 8, g_st.tfRowTitle,
                      D2D1::RectF(cardL + 16.0f, 415.0f, g_st.rcBtnDefApp.left - 12.0f, 433.0f), br);
        br->SetColor(pal.textSecondary);
        const wchar_t *defSub = L"打开 Windows 默认应用设置，可将常用图片关联至 FlyLook";
        rt->DrawTextW(defSub, static_cast<UINT32>(wcslen(defSub)), g_st.tfRowSub,
                      D2D1::RectF(cardL + 16.0f, 433.5f, g_st.rcBtnDefApp.left - 12.0f, 449.5f), br);
        bool hov = (g_st.hoverId == HIT_BTN_DEFAPP);
        br->SetColor(hov ? pal.subtlePillHover : pal.accentSoftBg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnDefApp, 7.5f, 7.5f), br);
        br->SetColor(pal.accentText);
        rt->DrawTextW(L"设为默认看图", 6, g_st.tfSmall, g_st.rcBtnDefApp, br);
    }

    br->SetColor(pal.cardBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcCardPref, 11.0f, 11.0f), br, 1.0f);

    // ------------------------------------------------------------------------
    // 4. Section 3: Formats Card (clear count: 18 toggleable design/CAD + 8 built-in images)
    // ------------------------------------------------------------------------
    br->SetColor(pal.textMuted);
    int fmtOnCount = 0;
    for (int i = 0; i < kNumFormats; ++i) if (g_st.opt.formatEnabled[i]) ++fmtOnCount;
    wchar_t secFmtTitle[160] = {};
    _snwprintf(secFmtTitle, 159, L"支持的文件格式（已接管 %d / %d 种设计/CAD · 内置 8 项图片）", fmtOnCount, kNumFormats);
    rt->DrawTextW(secFmtTitle, static_cast<UINT32>(wcslen(secFmtTitle)), g_st.tfSection,
                  D2D1::RectF(cardL + 6.0f, 470.0f, cardR - 94.0f, 488.0f), br);

    br->SetColor(g_st.hoverId == HIT_LINK_ALL ? pal.textPrimary : pal.accentText);
    rt->DrawTextW(L"全选", 2, g_st.tfSmall, g_st.rcLinkAll, br);
    br->SetColor(g_st.hoverId == HIT_LINK_COMMON ? pal.textPrimary : pal.accentText);
    rt->DrawTextW(L"仅常用", 3, g_st.tfSmall, g_st.rcLinkCommon, br);

    D2D1_RECT_F rcCardFmt = D2D1::RectF(cardL, 494.0f, cardR, g_st.card2Bottom);
    br->SetColor(pal.cardBg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCardFmt, 11.0f, 11.0f), br);

    const float gridL = cardL + 14.0f;
    const float gridW = (cardR - cardL) - 28.0f;
    const float gap4  = 10.0f;
    const float w4    = (gridW - gap4 * 3.0f) / 4.0f;

    // Row 1: Top-4 Common Raster Images (built-in)
    br->SetColor(pal.textMuted);
    const wchar_t *subImg1 = L"常用图片（内置支持 · 原图查看与空格快看，无需接管）";
    rt->DrawTextW(subImg1, static_cast<UINT32>(wcslen(subImg1)), g_st.tfRowSub,
                  D2D1::RectF(gridL, 502.0f, cardR - 14.0f, 518.0f), br);
    for (int i = 0; i < 4; ++i) {
        float x = gridL + i * (w4 + gap4);
        D2D1_RECT_F cr = D2D1::RectF(x, 522.0f, x + w4, 552.0f);
        DrawFormatChip(rt, br, cr, kCommonImages[i].label, kCommonImages[i].dotRgb, true, false, false, pal);
    }

    // Row 2: Top-4 Common Designer Source Files (checkbox toggles)
    br->SetColor(pal.textMuted);
    const wchar_t *subDes1 = L"常用设计源文件（点击复选框开关 · 全选/仅常用作用于 18 种设计/CAD）";
    rt->DrawTextW(subDes1, static_cast<UINT32>(wcslen(subDes1)), g_st.tfRowSub,
                  D2D1::RectF(gridL, 560.0f, cardR - 14.0f, 576.0f), br);
    for (int i = 0; i < 4; ++i) {
        int fi = kCommonDesignIdx[i];
        DrawFormatChip(rt, br, g_st.rcFmt[fi], kFormats[fi].ext, kFormats[fi].dotRgb,
                       g_st.opt.formatEnabled[fi], g_st.hoverId == HIT_FMT_BASE + fi, true, pal);
    }

    // Collapsible Drawer Trigger Bar (y = 622..658)
    br->SetColor(pal.divider);
    rt->DrawLine(D2D1::Point2F(cardL + 14.0f, 622.0f), D2D1::Point2F(cardR - 14.0f, 622.0f), br, 1.0f);
    if (g_st.hoverId == HIT_DRAWER_TOGGLE) {
        br->SetColor(pal.cardBgHover);
        rt->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(cardL + 1.0f, 623.0f, cardR - 1.0f, g_st.formatsExpanded ? 657.0f : g_st.card2Bottom - 1.0f),
            g_st.formatsExpanded ? 0.0f : 10.0f, g_st.formatsExpanded ? 0.0f : 10.0f), br);
    }
    const wchar_t *drawerTxt = g_st.formatsExpanded
        ? L"收起更多专业、CAD 与扩展格式"
        : L"展开更多格式（+14 种设计/CAD · +4 项内置图片）";
    br->SetColor(g_st.hoverId == HIT_DRAWER_TOGGLE ? pal.textPrimary : pal.textSecondary);
    rt->DrawTextW(drawerTxt, static_cast<UINT32>(wcslen(drawerTxt)), g_st.tfSmallLeft,
                  D2D1::RectF(gridL, 624.0f, cardR - 36.0f, 656.0f), br);
    DrawLucideChevron(rt, br, cardR - 22.0f, 640.0f, g_st.formatsExpanded, pal.textSecondary);

    // Expanded Drawer Content
    if (g_st.formatsExpanded) {
        br->SetColor(pal.textMuted);
        const wchar_t *subDes2 = L"CAD 与专业设计源文件（14 种 · 点击复选框开关）";
        rt->DrawTextW(subDes2, static_cast<UINT32>(wcslen(subDes2)), g_st.tfRowSub,
                      D2D1::RectF(gridL, 660.0f, cardR - 14.0f, 676.0f), br);
        for (int i = 0; i < 14; ++i) {
            int fi = kMoreDesignIdx[i];
            DrawFormatChip(rt, br, g_st.rcFmt[fi], kFormats[fi].ext, kFormats[fi].dotRgb,
                           g_st.opt.formatEnabled[fi], g_st.hoverId == HIT_FMT_BASE + fi, true, pal);
        }

        int moreCols = ((cardR - cardL) >= 680.0f) ? 7 : 5;
        int moreRows = (14 + moreCols - 1) / moreCols;
        float imgSubY = 680.0f + moreRows * 35.0f + 4.0f;
        br->SetColor(pal.textMuted);
        const wchar_t *subImg2 = L"其他内置图片格式（看图与缩略图支持）";
        rt->DrawTextW(subImg2, static_cast<UINT32>(wcslen(subImg2)), g_st.tfRowSub,
                      D2D1::RectF(gridL, imgSubY, cardR - 14.0f, imgSubY + 16.0f), br);
        for (int i = 0; i < 4; ++i) {
            float x = gridL + i * (w4 + gap4);
            D2D1_RECT_F cr = D2D1::RectF(x, imgSubY + 19.0f, x + w4, imgSubY + 47.0f);
            DrawFormatChip(rt, br, cr, kMoreImages[i].label, kMoreImages[i].dotRgb, true, false, false, pal);
        }
    }

    br->SetColor(pal.cardBorder);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcCardFmt, 11.0f, 11.0f), br, 1.0f);

    // ------------------------------------------------------------------------
    // 5. Footer: 2 Action Pills (Plan B dirty state) + Quiet Hint + Demoted Red Uninstall Link
    // ------------------------------------------------------------------------
    {
        bool canApply = !g_st.busy && (!g_st.isInstalled || dirty);
        bool hov = canApply && (g_st.hoverId == HIT_BTN_APPLY);
        D2D1_COLOR_F bg = !canApply ? pal.subtlePillBg : (hov ? pal.primaryBtnHover : pal.primaryBtnBg);
        br->SetColor(bg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnApply, 9.5f, 9.5f), br);
        if (!canApply) {
            br->SetColor(pal.cardBorder);
            rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnApply, 9.5f, 9.5f), br, 1.0f);
        }
        br->SetColor(canApply ? pal.primaryBtnText : pal.textMuted);
        const wchar_t *cta = g_st.busy
            ? L"正在应用…"
            : (!g_st.isInstalled ? L"一键安装并生效" : (dirty ? L"保存并应用设置" : L"当前设置已生效"));
        rt->DrawTextW(cta, static_cast<UINT32>(wcslen(cta)), g_st.tfBtn, g_st.rcBtnApply, br);
    }
    {
        bool hov = (g_st.hoverId == HIT_BTN_REFRESH);
        br->SetColor(hov ? pal.subtlePillHover : pal.cardBg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnRefresh, 9.5f, 9.5f), br);
        br->SetColor(pal.cardBorder);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnRefresh, 9.5f, 9.5f), br, 1.0f);
        br->SetColor(pal.textPrimary);
        rt->DrawTextW(L"刷新缩略图缓存", 7, g_st.tfBtn, g_st.rcBtnRefresh, br);
    }

    bool showToast = (!g_st.toastText.empty() && GetTickCount64() < g_st.toastUntil);
    br->SetColor(showToast ? pal.accentText : (dirty && g_st.isInstalled ? pal.accentText : pal.textMuted));
    const wchar_t *foot = showToast
        ? g_st.toastText.c_str()
        : ((dirty && g_st.isInstalled)
            ? L"设置已修改，请点击「保存并应用设置」使其生效"
            : L"MIT 开源  ·  GPU 矢量无损  ·  PDF 页面整理  ·  零外置依赖");
    float footY = g_st.rcBtnApply.bottom + 9.0f;
    rt->DrawTextW(foot, static_cast<UINT32>(wcslen(foot)), g_st.tfSmall,
                  D2D1::RectF(cardL, footY, cardR, footY + 20.0f), br);

    if (g_st.isInstalled) {
        bool hovU = !g_st.busy && (g_st.hoverId == HIT_BTN_UNINST);
        D2D1_COLOR_F uc = pal.red;
        uc.a = hovU ? 1.0f : 0.72f;
        br->SetColor(uc);
        rt->DrawTextW(L"彻底卸载", 4, g_st.tfSmall, g_st.rcBtnUninst, br);
    }

    // Overlay scrollbar in screen coordinates if window was resized shorter than content!
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    if (g_st.maxScrollY > 1.0f) {
        float barH = std::max(30.0f, g_st.curDipH * g_st.curDipH / g_st.contentDipH);
        float barY = 6.0f + (g_st.scrollY / g_st.maxScrollY) * (g_st.curDipH - 12.0f - barH);
        br->SetColor(pal.textMuted);
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(g_st.curDipW - 7.0f, barY, g_st.curDipW - 3.0f, barY + barH), 2.0f, 2.0f), br);
    }

    br->Release();
    HRESULT hr = rt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) DiscardRenderTarget();
}

static int HitTestDip(float x, float y) {
    for (int i = 0; i < 5; ++i) {
        if (PtInDip(g_st.rcThemeSeg[i], x, y)) return HIT_THEME_BASE + i;
    }
    if (PtInDip(g_st.rcLinkLogo, x, y) || PtInDip(g_st.rcLinkSite, x, y)) return HIT_LINK_WEBSITE;
    if (PtInDip(g_st.rcBtnUpdate, x, y)) return HIT_BTN_UPDATE;
    if (PtInDip(g_st.rcBtnDefApp, x, y)) return HIT_BTN_DEFAPP;
    for (int i = 0; i < 6; ++i) {
        if (PtInDip(g_st.rcRow[i], x, y)) {
            if (i == 4 && !g_st.opt.enableSpacePreview) return HIT_NONE;
            return kRows[i].id;
        }
    }
    if (PtInDip(g_st.rcLinkAll, x, y))       return HIT_LINK_ALL;
    if (PtInDip(g_st.rcLinkCommon, x, y))    return HIT_LINK_COMMON;
    if (PtInDip(g_st.rcDrawerToggle, x, y))  return HIT_DRAWER_TOGGLE;
    for (int i = 0; i < kNumFormats; ++i) {
        if (PtInDip(g_st.rcFmt[i], x, y)) return HIT_FMT_BASE + i;
    }
    if ((!g_st.isInstalled || IsSettingsDirty()) && PtInDip(g_st.rcBtnApply, x, y)) return HIT_BTN_APPLY;
    if (PtInDip(g_st.rcBtnRefresh, x, y)) return HIT_BTN_REFRESH;
    if (g_st.isInstalled && PtInDip(g_st.rcBtnUninst, x, y)) return HIT_BTN_UNINST;
    return HIT_NONE;
}

static void RefreshStatusState() {
    g_st.isInstalled = IsFlyLookInstalled(&g_st.activeFmtCount);
    g_st.trayRunning = FlyPreview::IsTrayDaemonRunning();
}

static void ShowToast(HWND hwnd, const wchar_t *msg) {
    g_st.toastText = msg;
    g_st.toastUntil = GetTickCount64() + 5000;
    SetTimer(hwnd, 1, 5100, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void HandleClick(HWND hwnd, int hit) {
    if (g_st.busy) return;
    if (hit >= HIT_THEME_BASE && hit < HIT_THEME_BASE + 5) {
        int newMode = hit - HIT_THEME_BASE;
        if (newMode != g_st.themeMode) {
            g_st.themeMode = newMode;
            g_st.pal = FlyTheme::GetPalette(newMode);
            FlyTheme::SaveThemeMode(newMode);
            SyncTitlebarTheme(hwnd);
            FlyPreview::NotifyTrayThemeChanged();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return;
    }

    switch (hit) {
        case HIT_ROW_BANNER:  g_st.opt.enableTopBanner      = !g_st.opt.enableTopBanner;      break;
        case HIT_ROW_PADDING: g_st.opt.enableExtremePadding = !g_st.opt.enableExtremePadding; break;
        case HIT_ROW_OVERLAY: g_st.opt.preserveTypeOverlay  = !g_st.opt.preserveTypeOverlay;  break;
        case HIT_ROW_SPACE:   g_st.opt.enableSpacePreview   = !g_st.opt.enableSpacePreview;   break;
        case HIT_ROW_AUTO:      g_st.opt.autoStartTray          = !g_st.opt.autoStartTray;          break;
        case HIT_ROW_ASSOC_VEC: g_st.opt.assocVectorPdfDefault  = !g_st.opt.assocVectorPdfDefault;  break;
        case HIT_LINK_ALL:
            for (int i = 0; i < kNumFormats; ++i) g_st.opt.formatEnabled[i] = true;
            break;
        case HIT_LINK_COMMON:
            for (int i = 0; i < kNumFormats; ++i) g_st.opt.formatEnabled[i] = kFormats[i].commonPreset;
            break;
        case HIT_DRAWER_TOGGLE:
            g_st.formatsExpanded = !g_st.formatsExpanded;
            ComputeLayoutRects();
            if (!IsZoomed(hwnd) && g_st.curDipH < g_st.contentDipH) {
                ResizeWindowToContent(hwnd);
            } else if (!IsZoomed(hwnd) && !g_st.formatsExpanded && g_st.curDipH > kWinDipHCollapsed + 20.0f) {
                ResizeWindowToContent(hwnd);
            }
            break;
        case HIT_LINK_WEBSITE:
            ShellExecuteW(hwnd, L"open", L"https://lyf19961203-dev.github.io/FlyLook/", nullptr, nullptr, SW_SHOWNORMAL);
            return;
        case HIT_BTN_UPDATE: {
            if (g_st.updState == FlyUpdater::UpdateState::Checking ||
                g_st.updState == FlyUpdater::UpdateState::Downloading ||
                g_st.updState == FlyUpdater::UpdateState::Applying) {
                return;
            }
            if (g_st.updState == FlyUpdater::UpdateState::Available && !g_st.updDownloadUrl.empty()) {
                g_st.updState = FlyUpdater::UpdateState::Downloading;
                g_st.updProgress = 0;
                std::wstring instDir = GetInstallDir();
                if (instDir.empty()) instDir = GetExeDir();
                FlyUpdater::StartApplyHotUpdateAsync(hwnd, instDir, g_st.updLatestTag, g_st.updDownloadUrl);
            } else {
                g_st.updState = FlyUpdater::UpdateState::Checking;
                g_st.updErr.clear();
                FlyUpdater::StartCheckUpdateAsync(hwnd, kAppVersion);
            }
            ComputeLayoutRects();
            break;
        }
        case HIT_BTN_DEFAPP: {
            std::wstring dstExe = GetInstallDir() + L"\\FlyLook.exe";
            if (!FileExists(dstExe)) dstExe = GetExePath();
            RegisterAsDefaultImageViewer(dstExe);
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
            HINSTANCE hi = ShellExecuteW(hwnd, L"open", L"ms-settings:defaultapps?registeredAppUser=FlyLook", nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(hi) <= 32) {
                ShellExecuteW(hwnd, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
            }
            ShowToast(hwnd, L"已打开系统默认应用页：点击顶部「设为默认值」即可把图片默认关联至 FlyLook");
            break;
        }
        case HIT_BTN_APPLY: {
            bool any = false;
            for (int i = 0; i < kNumFormats; ++i) if (g_st.opt.formatEnabled[i]) any = true;
            if (!any) {
                MessageBoxW(hwnd, L"请至少选择一种设计师文件格式。", kAppName, MB_ICONWARNING);
                return;
            }
            g_st.busy = true;
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateWindow(hwnd);
            SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            std::wstring err;
            g_st.opt.enableExtremePadding = true;
            g_st.opt.assocVectorPdfDefault = false;
            bool ok = DoInstallOrApply(g_st.opt, true, err);
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            g_st.busy = false;
            RefreshStatusState();
            if (ok) {
                g_st.savedOpt = g_st.opt;
                ShowToast(hwnd, L"已保存并无感刷新缓存，在文件夹按 F5 或按空格即刻体验");
            } else {
                MessageBoxW(hwnd, err.c_str(), kAppName, MB_ICONERROR);
            }
            break;
        }
        case HIT_BTN_REFRESH: {
            g_st.busy = true;
            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateWindow(hwnd);
            SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            RefreshSystemThumbCache();
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            g_st.busy = false;
            ShowToast(hwnd, L"已无感清空缩略图缓存（无需重启资源管理器，按 F5 刷新即可）");
            break;
        }
        case HIT_BTN_UNINST: {
            int ans = MessageBoxW(hwnd,
                L"确定要彻底卸载 FlyLook 吗？\n\n卸载会完整还原用户级缩略图注册项并停止空格预览托盘，不影响你的设计软件与文件。",
                kAppName, MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2);
            if (ans == IDYES) {
                g_st.busy = true;
                InvalidateRect(hwnd, nullptr, FALSE);
                UpdateWindow(hwnd);
                SetCursor(LoadCursorW(nullptr, IDC_WAIT));
                DoUninstallAll(true);
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                g_st.busy = false;
                RefreshStatusState();
                ShowToast(hwnd, L"FlyLook 已彻底卸载并还原系统设置");
            }
            break;
        }
        default:
            if (hit >= HIT_FMT_BASE && hit < HIT_FMT_BASE + kNumFormats) {
                int idx = hit - HIT_FMT_BASE;
                g_st.opt.formatEnabled[idx] = !g_st.opt.formatEnabled[idx];
            }
            break;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_st.hwnd = hwnd;
            HMODULE hU32 = GetModuleHandleW(L"user32.dll");
            using PFN_GetDpi = UINT (WINAPI *)(HWND);
            auto pfnDpi = hU32 ? reinterpret_cast<PFN_GetDpi>(GetProcAddress(hU32, "GetDpiForWindow")) : nullptr;
            g_st.dpi = pfnDpi ? pfnDpi(hwnd) : 96;
            if (g_st.dpi < 96) g_st.dpi = 96;

            g_st.pal = FlyTheme::GetPalette(g_st.themeMode);
            SyncTitlebarTheme(hwnd);
            DWORD corner = 2 /* DWMWCP_ROUND */;
            DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));

            HINSTANCE hInst = GetModuleHandleW(nullptr);
            HICON hBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
            HICON hSm  = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSm));

            g_st.opt = LoadCurrentOptions();
            g_st.opt.enableExtremePadding = true;
            g_st.opt.assocVectorPdfDefault = false;
            g_st.savedOpt = g_st.opt;
            RefreshStatusState();
            if (g_st.isInstalled && g_st.opt.enableSpacePreview && !g_st.trayRunning) {
                FlyPreview::StartTrayDaemon(GetExePath());
                for (int i = 0; i < 8; ++i) {
                    Sleep(50);
                    if (FlyPreview::IsTrayDaemonRunning()) break;
                }
                RefreshStatusState();
            }
            ComputeLayoutRects();
            if (!g_st.startupToast.empty()) {
                ShowToast(hwnd, g_st.startupToast.c_str());
                g_st.startupToast.clear();
            }
            // Quietly check for updates on launch to light up the red dot badge
            g_st.updSilentCheck = true;
            FlyUpdater::StartCheckUpdateAsync(hwnd, kAppVersion);
            return 0;
        }
        case FlyUpdater::WM_APP_UPDATE_CHECK_DONE: {
            auto *res = reinterpret_cast<FlyUpdater::UpdateCheckResult *>(lParam);
            if (res) {
                if (res->ok) {
                    g_st.updLatestTag = res->latestTag;
                    g_st.updDownloadUrl = res->downloadUrl;
                    if (res->hasUpdate) {
                        g_st.updState = FlyUpdater::UpdateState::Available;
                        if (!g_st.updSilentCheck) {
                            ShowToast(hwnd, (L"发现新版本 " + res->latestTag + L"，点击「立即热更新」即可在线升级").c_str());
                        }
                    } else {
                        g_st.updState = FlyUpdater::UpdateState::UpToDate;
                        if (!g_st.updSilentCheck) {
                            ShowToast(hwnd, (std::wstring(L"当前已是最新版本 ") + kAppVersion).c_str());
                        }
                    }
                    g_st.updSilentCheck = false;
                } else {
                    if (g_st.updSilentCheck) {
                        g_st.updState = FlyUpdater::UpdateState::Idle;
                    } else {
                        g_st.updState = FlyUpdater::UpdateState::Error;
                        g_st.updErr = res->errMsg;
                    }
                    g_st.updSilentCheck = false;
                }
                delete res;
                ComputeLayoutRects();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case FlyUpdater::WM_APP_UPDATE_PROGRESS: {
            g_st.updProgress = static_cast<int>(wParam);
            if (lParam == 1) g_st.updState = FlyUpdater::UpdateState::Applying;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case FlyUpdater::WM_APP_UPDATE_APPLY_DONE: {
            auto *res = reinterpret_cast<FlyUpdater::UpdateApplyResult *>(lParam);
            if (res) {
                if (res->ok && !res->newExePath.empty()) {
                    // Launch newly swapped FlyLook.exe --post-update <tag> and cleanly exit this old process!
                    std::wstring cmd = L"\"" + res->newExePath + L"\" --post-update " + res->newTag;
                    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
                    cmdBuf.push_back(L'\0');
                    STARTUPINFOW si = {}; si.cb = sizeof(si);
                    PROCESS_INFORMATION pi = {};
                    if (CreateProcessW(res->newExePath.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                                       DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                    }
                    delete res;
                    DestroyWindow(hwnd);
                    return 0;
                } else {
                    g_st.updState = FlyUpdater::UpdateState::Error;
                    g_st.updErr = res->errMsg.empty() ? L"热更新失败" : res->errMsg;
                    ShowToast(hwnd, g_st.updErr.c_str());
                    delete res;
                    ComputeLayoutRects();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            BeginPaint(hwnd, &ps);
            PaintMainWindow(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto *mmi = reinterpret_cast<MINMAXINFO *>(lParam);
            if (mmi) {
                UINT d = (g_st.dpi >= 96) ? g_st.dpi : 96;
                mmi->ptMinTrackSize.x = MulDiv(static_cast<int>(kMinDipW) + 16, static_cast<int>(d), 96);
                mmi->ptMinTrackSize.y = MulDiv(static_cast<int>(kMinDipH) + 39, static_cast<int>(d), 96);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (g_st.maxScrollY > 0.0f) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                g_st.scrollY = std::max(0.0f, std::min(g_st.maxScrollY, g_st.scrollY - (delta > 0 ? 54.0f : -54.0f)));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            float x = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi) + g_st.scrollY;
            int hit = HitTestDip(x, y);
            if (hit != g_st.hoverId) {
                g_st.hoverId = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, hit != HIT_NONE ? IDC_HAND : IDC_ARROW));
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_st.hoverId != HIT_NONE || g_st.pressedId != HIT_NONE) {
                g_st.hoverId = HIT_NONE;
                g_st.pressedId = HIT_NONE;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            float x = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi) + g_st.scrollY;
            g_st.pressedId = HitTestDip(x, y);
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            ReleaseCapture();
            float x = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi) + g_st.scrollY;
            int upHit = HitTestDip(x, y);
            int wasPressed = g_st.pressedId;
            g_st.pressedId = HIT_NONE;
            if (upHit != HIT_NONE && upHit == wasPressed) {
                HandleClick(hwnd, upHit);
            } else {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_TIMER:
            if (wParam == 1) {
                KillTimer(hwnd, 1);
                g_st.toastText.clear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_SIZE: {
            UINT w = LOWORD(lParam), h = HIWORD(lParam);
            if (w > 0 && h > 0) {
                g_st.curDipW = static_cast<float>(w) * 96.0f / static_cast<float>(g_st.dpi);
                g_st.curDipH = static_cast<float>(h) * 96.0f / static_cast<float>(g_st.dpi);
                ComputeLayoutRects();
                if (g_st.rt) g_st.rt->Resize(D2D1::SizeU(w, h));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_DESTROY:
            DiscardRenderTarget();
            SafeRel(g_st.tfBrand);
            SafeRel(g_st.tfSection);
            SafeRel(g_st.tfRowTitle);
            SafeRel(g_st.tfRowSub);
            SafeRel(g_st.tfChip);
            SafeRel(g_st.tfBtn);
            SafeRel(g_st.tfSmall);
            SafeRel(g_st.tfSmallLeft);
            SafeRel(g_st.dwFac);
            SafeRel(g_st.d2dFac);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace AppleUi

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        using PFN_SetDpiCtx = BOOL (WINAPI *)(DPI_AWARENESS_CONTEXT);
        auto pfn = reinterpret_cast<PFN_SetDpiCtx>(GetProcAddress(hU32, "SetProcessDpiAwarenessContext"));
        if (pfn) pfn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    // Load saved theme first (can be overridden by --theme for preview/QA)
    AppleUi::g_st.themeMode = FlyTheme::LoadSavedThemeMode();

    if (lpCmdLine && lpCmdLine[0]) {
        int argc = 0;
        LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        std::wstring cmd = lpCmdLine;

        if (cmd.find(L"--tray") != std::wstring::npos) {
            if (argv) LocalFree(argv);
            int rc = FlyPreview::RunTrayDaemon(hInstance);
            CoUninitialize();
            return rc;
        }
        if (cmd.find(L"--stop-tray") != std::wstring::npos) {
            if (argv) LocalFree(argv);
            FlyPreview::StopTrayDaemon();
            CoUninitialize();
            return 0;
        }
        if (cmd.find(L"--preview") != std::wstring::npos && argv && argc >= 3) {
            std::wstring targetPath;
            for (int i = 1; i + 1 < argc; ++i) {
                if (_wcsicmp(argv[i], L"--preview") == 0) { targetPath = argv[i + 1]; break; }
            }
            LocalFree(argv);
            int rc = targetPath.empty() ? 1 : FlyPreview::RunStandaloneViewer(hInstance, targetPath, false);
            CoUninitialize();
            return rc;
        }
        if (cmd.find(L"--view") != std::wstring::npos && argv && argc >= 3) {
            std::wstring targetPath;
            for (int i = 1; i + 1 < argc; ++i) {
                if (_wcsicmp(argv[i], L"--view") == 0) { targetPath = argv[i + 1]; break; }
            }
            LocalFree(argv);
            int rc = targetPath.empty() ? 1 : FlyPreview::RunStandaloneViewer(hInstance, targetPath, true);
            CoUninitialize();
            return rc;
        }
        if (cmd.find(L"--pdf-org") != std::wstring::npos && argv && argc >= 3) {
            std::wstring targetPath;
            for (int i = 1; i + 1 < argc; ++i) {
                if (_wcsicmp(argv[i], L"--pdf-org") == 0) { targetPath = argv[i + 1]; break; }
            }
            LocalFree(argv);
            int rc = targetPath.empty() ? 1 : FlyPreview::RunStandaloneViewer(hInstance, targetPath, true, true);
            CoUninitialize();
            return rc;
        }
        // Double-clicking an image/PDF/CAD associated with FlyLook (Windows passes file path as argv[1])
        if (argv && argc >= 2 && argv[1][0] != L'-') {
            std::wstring targetPath = argv[1];
            DWORD attr = GetFileAttributesW(targetPath.c_str());
            LocalFree(argv);
            if (attr != INVALID_FILE_ATTRIBUTES) {
                int rc = FlyPreview::RunStandaloneViewer(hInstance, targetPath, true);
                CoUninitialize();
                return rc;
            }
            CoUninitialize();
            return 1;
        }

        // Handle post-hot-update seamless activation (silent apply + start new tray + open GUI with toast)
        if (cmd.find(L"--post-update") != std::wstring::npos) {
            std::wstring newTag = kAppVersion;
            if (argv) {
                for (int i = 1; i + 1 < argc; ++i) {
                    if (_wcsicmp(argv[i], L"--post-update") == 0) { newTag = argv[i + 1]; break; }
                }
            }
            AppOptions opt = LoadCurrentOptions();
            std::wstring err;
            DoInstallOrApply(opt, false, err);
            AppleUi::g_st.startupToast = L"已成功热升级至 " + newTag + L"（核心与空格预览托盘已自动切换为最新版）";
        }
        if (cmd.find(L"--theme") != std::wstring::npos && argv) {
            for (int i = 1; i + 1 < argc; ++i) {
                if (_wcsicmp(argv[i], L"--theme") == 0) {
                    if (_wcsicmp(argv[i + 1], L"atelier") == 0)     AppleUi::g_st.themeMode = FlyTheme::THEME_ATELIER;
                    else if (_wcsicmp(argv[i + 1], L"apple") == 0)  AppleUi::g_st.themeMode = FlyTheme::THEME_APPLE;
                    else if (_wcsicmp(argv[i + 1], L"studio") == 0) AppleUi::g_st.themeMode = FlyTheme::THEME_STUDIO;
                    else if (_wcsicmp(argv[i + 1], L"auto") == 0)   AppleUi::g_st.themeMode = FlyTheme::THEME_AUTO;
                    else if (_wcsicmp(argv[i + 1], L"glass") == 0)  AppleUi::g_st.themeMode = FlyTheme::THEME_GLASS;
                }
            }
        }
        if (cmd.find(L"--expand") != std::wstring::npos) {
            AppleUi::g_st.formatsExpanded = true;
        }
        if (argv) LocalFree(argv);

        if (cmd.find(L"--install") != std::wstring::npos) {
            bool noRefresh = (cmd.find(L"--no-refresh") != std::wstring::npos);
            AppOptions opt = LoadCurrentOptions();
            for (int i = 0; i < kNumFormats; ++i) opt.formatEnabled[i] = true;
            std::wstring err;
            bool ok = DoInstallOrApply(opt, !noRefresh, err);
            CoUninitialize();
            return ok ? 0 : 1;
        }
        if (cmd.find(L"--uninstall") != std::wstring::npos) {
            bool noRefresh = (cmd.find(L"--no-refresh") != std::wstring::npos);
            bool ok = DoUninstallAll(!noRefresh);
            CoUninitialize();
            return ok ? 0 : 1;
        }
        if (cmd.find(L"--refresh") != std::wstring::npos) {
            RefreshSystemThumbCache();
            CoUninitialize();
            return 0;
        }
        if (cmd.find(L"--fix-cloud-thumbs") != std::wstring::npos) {
            std::wstring dll = GetInstallDir() + L"\\FlyLook.dll";
            if (!FileExists(dll)) dll = GetExeDir() + L"\\FlyLook.dll";
            bool ok = ApplyCloudSyncThumbProviders(dll);
            CoUninitialize();
            return ok ? 0 : 1;
        }
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = AppleUi::MainWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FlyLookSettingsWindow";
    RegisterClassExW(&wc);

    UINT initDpi = 96;
    if (HDC hdc = GetDC(nullptr)) {
        initDpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
        ReleaseDC(nullptr, hdc);
    }
    AppleUi::ComputeLayoutRects();
    int cw = MulDiv(static_cast<int>(AppleUi::kWinDipW), static_cast<int>(initDpi), 96);
    int ch = MulDiv(static_cast<int>(AppleUi::g_st.winDipH), static_cast<int>(initDpi), 96);
    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = {0, 0, cw, ch};
    bool adjOk = false;
    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        using PFN_AdjDpi = BOOL (WINAPI *)(LPRECT, DWORD, BOOL, DWORD, UINT);
        auto pfnAdj = reinterpret_cast<PFN_AdjDpi>(GetProcAddress(hU32, "AdjustWindowRectExForDpi"));
        if (pfnAdj) adjOk = (pfnAdj(&rc, style, FALSE, 0, initDpi) != FALSE);
    }
    if (!adjOk) AdjustWindowRectEx(&rc, style, FALSE, 0);
    int ww = rc.right - rc.left;
    int wh = rc.bottom - rc.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"FlyLook",
                                style, sx, sy, ww, wh, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) { CoUninitialize(); return 1; }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    return 0;
}
