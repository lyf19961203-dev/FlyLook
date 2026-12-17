// FlyLookApp.cpp — FlyLook v1.2.0 Apple-Minimalist Direct2D Control Panel, Installer & Spacebar HD Preview
// Zero external dependencies (pure Win32 + Direct2D + DirectWrite + DWM, Per-Monitor DPI v2, no UAC required)
// Modes: GUI (double-click) | --tray | --preview <file> | --install | --uninstall | --refresh | --stop-tray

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
static const wchar_t *kAppVersion    = L"v1.3.0";
static const wchar_t *kCfgRegKey     = L"Software\\FlyLook";
static const wchar_t *kThumbIid      = L"{e357fccd-a995-4576-b01f-234630154e96}";
static const wchar_t *kWinPhotoClsid = L"{C7657C4A-9F68-40fa-A4DF-96BC08EB3551}";
static const wchar_t *kIconFbClsid   = L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30E}";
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
};
static constexpr int kNumFormats = static_cast<int>(sizeof(kFormats) / sizeof(kFormats[0]));

static const wchar_t *kStdImageExts[] = {
    L".jpg", L".jpeg", L".jfif", L".png", L".gif", L".bmp", L".webp", L".tif", L".tiff", L".heic", L".avif"
};

static const wchar_t *kViewerAssocExts[] = {
    L".jpg", L".jpeg", L".jfif", L".png", L".webp", L".gif", L".bmp", L".tif", L".tiff",
    L".ico", L".heic", L".avif", L".tga", L".hdr", L".dds", L".svg"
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

static void RegisterAsDefaultImageViewer(const std::wstring &dstExe) {
    // 1. Register ProgID FlyLook.Image (double-clicking an image opens FlyLook Official Full-Precision Viewer!)
    std::wstring openCmd = L"\"" + dstExe + L"\" \"%1\"";
    std::wstring iconLoc = L"\"" + dstExe + L"\",0";
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image", nullptr, L"FlyLook 图像");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image\\DefaultIcon", nullptr, iconLoc.c_str());
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image\\shell\\open\\command", nullptr, openCmd.c_str());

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
}

static void UnregisterDefaultImageViewer() {
    RegDeleteValueSafe(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"FlyLook");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\FlyLook.Image");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\Applications\\FlyLook.exe");
    for (const wchar_t *ext : kViewerAssocExts) {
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

    RegisterAsDefaultImageViewer(dstExe);
    CreateStartMenuShortcut(dstExe);
    FlyPreview::SetAutoStartTray(opt.enableSpacePreview && opt.autoStartTray, dstExe);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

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
// Apple macOS Sequoia Minimalist Direct2D + DirectWrite Settings Interface
// ============================================================================

namespace AppleUi {

static constexpr float kWinDipW = 540.0f;
static constexpr float kWinDipH = 656.0f;

enum HitId {
    HIT_NONE        = 0,
    HIT_ROW_BANNER  = 1,
    HIT_ROW_PADDING = 2,
    HIT_ROW_OVERLAY = 3,
    HIT_ROW_SPACE   = 4,
    HIT_ROW_AUTO    = 5,
    HIT_LINK_ALL    = 10,
    HIT_LINK_COMMON = 11,
    HIT_BTN_APPLY   = 20,
    HIT_BTN_REFRESH = 21,
    HIT_BTN_UNINST  = 22,
    HIT_BTN_DEFAPP  = 23,
    HIT_FMT_BASE    = 100
};

struct RowSpec {
    HitId id;
    const wchar_t *title;
    const wchar_t *subtitle;
};

static const RowSpec kRows[5] = {
    {HIT_ROW_BANNER,  L"顶部格式色带",     L"在设计源文件顶部显示柔和色彩标识，普通图片保持纯净"},
    {HIT_ROW_PADDING, L"超宽画板智能补白", L"手环、横幅等极端比例画板完整展示，不丢失右下角角标"},
    {HIT_ROW_OVERLAY, L"原生软件角标",     L"自动识别本机 AI / PS / CDR 等图标，不改动默认打开方式"},
    {HIT_ROW_SPACE,   L"按空格高清快看",   L"支持单图、多页 PDF（Shift+滚轮）与子文件夹缩略图网格"},
    {HIT_ROW_AUTO,    L"开机自启托盘",     L"随系统静默启动空格预览服务，常驻内存仅约 2 MB"},
};

struct State {
    HWND hwnd = nullptr;
    UINT dpi = 96;
    AppOptions opt;
    bool isInstalled = false;
    bool trayRunning = false;
    int activeFmtCount = 0;

    int hoverId = HIT_NONE;
    int pressedId = HIT_NONE;
    bool busy = false;
    std::wstring toastText;
    ULONGLONG toastUntil = 0;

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

    // Hit rects in DIPs
    D2D1_RECT_F rcRow[5] = {};
    D2D1_RECT_F rcLinkAll = {};
    D2D1_RECT_F rcLinkCommon = {};
    D2D1_RECT_F rcFmt[kNumFormats] = {};
    D2D1_RECT_F rcBtnApply = {};
    D2D1_RECT_F rcBtnRefresh = {};
    D2D1_RECT_F rcBtnUninst = {};
    D2D1_RECT_F rcBtnDefApp = {};
};

static State g_st;

template <typename T>
static void SafeRel(T *&p) {
    if (p) { p->Release(); p = nullptr; }
}

static D2D1_COLOR_F Rgb(uint32_t hex, float a = 1.0f) {
    return D2D1::ColorF(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
        static_cast<float>((hex >> 8)  & 0xFF) / 255.0f,
        static_cast<float>( hex        & 0xFF) / 255.0f,
        a);
}

static bool PtInDip(const D2D1_RECT_F &r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

static void ComputeLayoutRects() {
    // Card 1: 5 Apple Settings rows (y = 112..372, each 52 DIPs)
    const float cardL = 22.0f, cardR = kWinDipW - 22.0f;
    for (int i = 0; i < 5; ++i) {
        float top = 112.0f + i * 52.0f;
        g_st.rcRow[i] = D2D1::RectF(cardL, top, cardR, top + 52.0f);
    }

    // Section 2 header links
    g_st.rcLinkAll    = D2D1::RectF(cardR - 86.0f, 384.0f, cardR - 48.0f, 406.0f);
    g_st.rcLinkCommon = D2D1::RectF(cardR - 44.0f, 384.0f, cardR,         406.0f);

    // Card 2: 15 Apple Pill Chips (3 rows x 5 cols inside y = 410..548)
    const float gridL = cardL + 14.0f;
    const float chipW = 86.0f;
    const float chipH = 31.0f;
    const float gapX  = 9.5f;
    const float gapY  = 11.0f;
    for (int i = 0; i < kNumFormats; ++i) {
        int r = i / 5, c = i % 5;
        float x = gridL + c * (chipW + gapX);
        float y = 424.0f + r * (chipH + gapY);
        g_st.rcFmt[i] = D2D1::RectF(x, y, x + chipW, y + chipH);
    }

    // Header quiet pill button: 设为默认看图 (top-right, aligns cleanly with brand row)
    g_st.rcBtnDefApp  = D2D1::RectF(cardR - 104.0f, 16.0f, cardR, 42.0f);

    // Footer action pills (y = 568..606)
    g_st.rcBtnApply   = D2D1::RectF(cardL,          568.0f, cardL + 226.0f, 606.0f);
    g_st.rcBtnRefresh = D2D1::RectF(cardL + 238.0f, 568.0f, cardL + 378.0f, 606.0f);
    g_st.rcBtnUninst  = D2D1::RectF(cardL + 390.0f, 568.0f, cardR,          606.0f);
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
        g_st.tfBrand    = mkFmt(L"Segoe UI",           DWRITE_FONT_WEIGHT_SEMI_BOLD, 21.0f, DWRITE_TEXT_ALIGNMENT_LEADING,  DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfSection  = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.5f, DWRITE_TEXT_ALIGNMENT_LEADING,  DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfRowTitle = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.0f, DWRITE_TEXT_ALIGNMENT_LEADING,  DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        g_st.tfRowSub   = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_NORMAL,    11.0f, DWRITE_TEXT_ALIGNMENT_LEADING,  DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        g_st.tfChip     = mkFmt(L"Segoe UI",           DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.0f, DWRITE_TEXT_ALIGNMENT_LEADING,  DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfBtn      = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.0f, DWRITE_TEXT_ALIGNMENT_CENTER,   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        g_st.tfSmall    = mkFmt(L"Microsoft YaHei UI", DWRITE_FONT_WEIGHT_NORMAL,    11.0f, DWRITE_TEXT_ALIGNMENT_CENTER,   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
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

static void DrawAppleToggle(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float rightX, float centerY,
                            bool on, bool disabled, bool hovered) {
    const float w = 40.0f, h = 23.0f, r = h * 0.5f;
    D2D1_RECT_F tr = D2D1::RectF(rightX - w, centerY - r, rightX, centerY + r);
    float alpha = disabled ? 0.42f : 1.0f;

    uint32_t trackHex = on ? (hovered ? 0x2DB84E : 0x34C759) : (hovered ? 0xC7C7CC : 0xD8D8DE);
    br->SetColor(Rgb(trackHex, alpha));
    rt->FillRoundedRectangle(D2D1::RoundedRect(tr, r, r), br);

    // Subtle floating white circular thumb + soft Apple drop shadow
    float knobR = 9.5f;
    float knobCx = on ? (tr.right - r) : (tr.left + r);
    br->SetColor(Rgb(0x000000, disabled ? 0.06f : 0.14f));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobCx, centerY + 1.0f), knobR, knobR), br);

    br->SetColor(Rgb(0xFFFFFF, disabled ? 0.85f : 1.0f));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobCx, centerY), knobR, knobR), br);
}

static bool GetRowBool(int idx) {
    switch (idx) {
        case 0: return g_st.opt.enableTopBanner;
        case 1: return g_st.opt.enableExtremePadding;
        case 2: return g_st.opt.preserveTypeOverlay;
        case 3: return g_st.opt.enableSpacePreview;
        case 4: return g_st.opt.autoStartTray && g_st.opt.enableSpacePreview;
    }
    return false;
}

static void PaintAppleWindow(HWND hwnd) {
    if (!EnsureDeviceResources(hwnd)) return;
    ID2D1HwndRenderTarget *rt = g_st.rt;

    rt->BeginDraw();
    // 1. Apple macOS Sequoia light neutral canvas (#F5F5F7)
    rt->Clear(Rgb(0xF5F5F7));

    ID2D1SolidColorBrush *br = nullptr;
    rt->CreateSolidColorBrush(Rgb(0x1D1D1F), &br);
    if (!br) { rt->EndDraw(); return; }

    // 2. Minimalist Brand Header (no heavy box, no rainbow bar — pure macOS clarity)
    if (g_st.appIconBmp) {
        rt->DrawBitmap(g_st.appIconBmp, D2D1::RectF(24.0f, 16.0f, 70.0f, 62.0f), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }

    br->SetColor(Rgb(0x1D1D1F));
    rt->DrawTextW(kAppName, static_cast<UINT32>(wcslen(kAppName)), g_st.tfBrand,
                  D2D1::RectF(82.0f, 14.0f, 200.0f, 42.0f), br);

    // Subtle version pill beside FlyLook
    D2D1_RECT_F rcVer = D2D1::RectF(164.0f, 19.0f, 214.0f, 38.0f);
    br->SetColor(Rgb(0xE8E8ED));
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcVer, 9.0f, 9.0f), br);
    br->SetColor(Rgb(0x6E6E73));
    rt->DrawTextW(kAppVersion, static_cast<UINT32>(wcslen(kAppVersion)), g_st.tfSmall, rcVer, br);

    // Quiet Apple SF-Blue pill button: 设为默认看图 (opens Windows Default Apps straight on FlyLook!)
    {
        bool hov = (g_st.hoverId == HIT_BTN_DEFAPP);
        bool prs = (g_st.pressedId == HIT_BTN_DEFAPP);
        br->SetColor(Rgb(prs ? 0xCBE2FF : (hov ? 0xDCEBFF : 0xEAF3FF)));
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnDefApp, 8.0f, 8.0f), br);
        br->SetColor(Rgb(0x007AFF));
        rt->DrawTextW(L"设为默认看图", 6, g_st.tfSmall, g_st.rcBtnDefApp, br);
    }

    // Calm live status line with Apple green indicator dot
    float dotY = 52.0f;
    br->SetColor(Rgb(g_st.isInstalled ? 0x34C759 : 0xAEAEB2));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(86.0f, dotY), 3.8f, 3.8f), br);

    wchar_t stLine[128] = {};
    if (g_st.isInstalled) {
        _snwprintf(stLine, 127, L"已生效  ·  %d 种设计格式  ·  %ls",
                   g_st.activeFmtCount, g_st.trayRunning ? L"空格高清快看运行中" : L"空格快看未开启");
    } else {
        wcscpy(stLine, L"未安装  ·  点击下方「一键安装并生效」即刻启用");
    }
    br->SetColor(Rgb(0x6E6E73));
    rt->DrawTextW(stLine, static_cast<UINT32>(wcslen(stLine)), g_st.tfRowSub,
                  D2D1::RectF(96.0f, 44.5f, kWinDipW - 24.0f, 62.0f), br);

    // 3. Section 1: Preferences Grouped Card (macOS Inset Grouped Style)
    br->SetColor(Rgb(0x86868B));
    rt->DrawTextW(L"偏好设置", 4, g_st.tfSection, D2D1::RectF(30.0f, 88.0f, 200.0f, 106.0f), br);

    D2D1_RECT_F rcCard1 = D2D1::RectF(22.0f, 112.0f, kWinDipW - 22.0f, 372.0f);
    br->SetColor(Rgb(0xFFFFFF));
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCard1, 12.0f, 12.0f), br);

    for (int i = 0; i < 5; ++i) {
        const D2D1_RECT_F &rr = g_st.rcRow[i];
        bool disabled = (i == 4 && !g_st.opt.enableSpacePreview);
        bool hovered = (!disabled && g_st.hoverId == kRows[i].id);

        if (hovered) {
            br->SetColor(Rgb(0xF8F8FA));
            float rTop = (i == 0) ? 12.0f : 0.0f;
            float rBot = (i == 4) ? 12.0f : 0.0f;
            if (rTop > 0.0f || rBot > 0.0f) {
                rt->FillRoundedRectangle(D2D1::RoundedRect(rr, 10.0f, 10.0f), br);
            } else {
                rt->FillRectangle(rr, br);
            }
        }
        if (i > 0) {
            br->SetColor(Rgb(0xEFEFF4));
            rt->DrawLine(D2D1::Point2F(rr.left + 16.0f, rr.top), D2D1::Point2F(rr.right - 16.0f, rr.top), br, 1.0f);
        }

        float textAlpha = disabled ? 0.42f : 1.0f;
        br->SetColor(Rgb(0x1D1D1F, textAlpha));
        rt->DrawTextW(kRows[i].title, static_cast<UINT32>(wcslen(kRows[i].title)), g_st.tfRowTitle,
                      D2D1::RectF(rr.left + 16.0f, rr.top + 9.0f, rr.right - 72.0f, rr.top + 28.0f), br);

        br->SetColor(Rgb(0x86868B, textAlpha));
        rt->DrawTextW(kRows[i].subtitle, static_cast<UINT32>(wcslen(kRows[i].subtitle)), g_st.tfRowSub,
                      D2D1::RectF(rr.left + 16.0f, rr.top + 28.0f, rr.right - 72.0f, rr.bottom - 4.0f), br);

        DrawAppleToggle(rt, br, rr.right - 16.0f, (rr.top + rr.bottom) * 0.5f,
                        GetRowBool(i), disabled, hovered);
    }

    br->SetColor(Rgb(0xE5E5EA));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcCard1, 12.0f, 12.0f), br, 1.0f);

    // 4. Section 2: Supported Designer Formats (15 Interactive Apple Pill Chips)
    br->SetColor(Rgb(0x86868B));
    const wchar_t *sec2Title = L"支持的设计师格式（15 种）";
    rt->DrawTextW(sec2Title, static_cast<UINT32>(wcslen(sec2Title)), g_st.tfSection, D2D1::RectF(30.0f, 386.0f, 280.0f, 404.0f), br);

    // Quiet SF-Blue text actions: 全选 / 仅常用
    br->SetColor(Rgb(g_st.hoverId == HIT_LINK_ALL ? 0x0051B5 : 0x007AFF));
    rt->DrawTextW(L"全选", 2, g_st.tfSmall, g_st.rcLinkAll, br);
    br->SetColor(Rgb(g_st.hoverId == HIT_LINK_COMMON ? 0x0051B5 : 0x007AFF));
    rt->DrawTextW(L"仅常用", 3, g_st.tfSmall, g_st.rcLinkCommon, br);

    D2D1_RECT_F rcCard2 = D2D1::RectF(22.0f, 410.0f, kWinDipW - 22.0f, 549.0f);
    br->SetColor(Rgb(0xFFFFFF));
    rt->FillRoundedRectangle(D2D1::RoundedRect(rcCard2, 12.0f, 12.0f), br);
    br->SetColor(Rgb(0xE5E5EA));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(rcCard2, 12.0f, 12.0f), br, 1.0f);

    for (int i = 0; i < kNumFormats; ++i) {
        const D2D1_RECT_F &cr = g_st.rcFmt[i];
        bool on = g_st.opt.formatEnabled[i];
        bool hov = (g_st.hoverId == HIT_FMT_BASE + i);

        uint32_t fillHex = on ? (hov ? 0xE6F2FF : 0xF2F8FF) : (hov ? 0xECECF1 : 0xF5F5F7);
        uint32_t bdHex   = on ? (hov ? 0x80BFFF : 0xC2DFFF) : (hov ? 0xD1D1D6 : 0xE8E8ED);
        br->SetColor(Rgb(fillHex));
        rt->FillRoundedRectangle(D2D1::RoundedRect(cr, 8.0f, 8.0f), br);
        br->SetColor(Rgb(bdHex));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(cr, 8.0f, 8.0f), br, 1.0f);

        // Micro signature accent dot
        float midY = (cr.top + cr.bottom) * 0.5f;
        br->SetColor(Rgb(on ? kFormats[i].dotRgb : 0xC7C7CC));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cr.left + 12.0f, midY), 3.4f, 3.4f), br);

        br->SetColor(Rgb(on ? 0x1D1D1F : 0x8E8E93));
        rt->DrawTextW(kFormats[i].ext, static_cast<UINT32>(wcslen(kFormats[i].ext)), g_st.tfChip,
                      D2D1::RectF(cr.left + 21.0f, cr.top, cr.right - 4.0f, cr.bottom), br);
    }

    // 5. Bottom Apple Action Pills
    {
        bool hov = (g_st.hoverId == HIT_BTN_APPLY);
        bool prs = (g_st.pressedId == HIT_BTN_APPLY);
        uint32_t bg = g_st.busy ? 0x8EC2FF : (prs ? 0x0058BD : (hov ? 0x006AE0 : 0x007AFF));
        br->SetColor(Rgb(bg));
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnApply, 10.0f, 10.0f), br);
        br->SetColor(Rgb(0xFFFFFF));
        const wchar_t *cta = g_st.busy ? L"正在应用…" : (g_st.isInstalled ? L"保存并应用设置" : L"一键安装并生效");
        rt->DrawTextW(cta, static_cast<UINT32>(wcslen(cta)), g_st.tfBtn, g_st.rcBtnApply, br);
    }
    {
        bool hov = (g_st.hoverId == HIT_BTN_REFRESH);
        bool prs = (g_st.pressedId == HIT_BTN_REFRESH);
        br->SetColor(Rgb(prs ? 0xE5E5EA : (hov ? 0xF0F0F5 : 0xFFFFFF)));
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnRefresh, 10.0f, 10.0f), br);
        br->SetColor(Rgb(0xD8D8DF));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnRefresh, 10.0f, 10.0f), br, 1.0f);
        br->SetColor(Rgb(0x1D1D1F));
        rt->DrawTextW(L"刷新缩略图缓存", 7, g_st.tfBtn, g_st.rcBtnRefresh, br);
    }
    {
        bool enabled = g_st.isInstalled && !g_st.busy;
        bool hov = enabled && (g_st.hoverId == HIT_BTN_UNINST);
        bool prs = enabled && (g_st.pressedId == HIT_BTN_UNINST);
        br->SetColor(Rgb(prs ? 0xFFE2E0 : (hov ? 0xFFF2F2 : 0xFFFFFF), enabled ? 1.0f : 0.6f));
        rt->FillRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnUninst, 10.0f, 10.0f), br);
        br->SetColor(Rgb(hov ? 0xFFCCC9 : 0xE2E2E8));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(g_st.rcBtnUninst, 10.0f, 10.0f), br, 1.0f);
        br->SetColor(Rgb(hov ? 0xFF3B30 : 0x6E6E73, enabled ? 1.0f : 0.45f));
        rt->DrawTextW(L"彻底卸载", 4, g_st.tfBtn, g_st.rcBtnUninst, br);
    }

    // 6. Quiet Footer or Live Toast Feedback
    bool showToast = (!g_st.toastText.empty() && GetTickCount64() < g_st.toastUntil);
    br->SetColor(Rgb(showToast ? 0x007AFF : 0x98989D));
    const wchar_t *foot = showToast ? g_st.toastText.c_str() : L"MIT 开源  ·  免管理员权限 (HKCU)  ·  零第三方依赖";
    rt->DrawTextW(foot, static_cast<UINT32>(wcslen(foot)), g_st.tfSmall,
                  D2D1::RectF(22.0f, 618.0f, kWinDipW - 22.0f, 640.0f), br);

    br->Release();
    HRESULT hr = rt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) DiscardRenderTarget();
}

static int HitTestDip(float x, float y) {
    for (int i = 0; i < 5; ++i) {
        if (PtInDip(g_st.rcRow[i], x, y)) {
            if (i == 4 && !g_st.opt.enableSpacePreview) return HIT_NONE;
            return kRows[i].id;
        }
    }
    if (PtInDip(g_st.rcLinkAll, x, y))    return HIT_LINK_ALL;
    if (PtInDip(g_st.rcLinkCommon, x, y)) return HIT_LINK_COMMON;
    for (int i = 0; i < kNumFormats; ++i) {
        if (PtInDip(g_st.rcFmt[i], x, y)) return HIT_FMT_BASE + i;
    }
    if (PtInDip(g_st.rcBtnDefApp, x, y))  return HIT_BTN_DEFAPP;
    if (PtInDip(g_st.rcBtnApply, x, y))   return HIT_BTN_APPLY;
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
    g_st.toastUntil = GetTickCount64() + 4500;
    SetTimer(hwnd, 1, 4600, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void HandleClick(HWND hwnd, int hit) {
    if (g_st.busy) return;
    switch (hit) {
        case HIT_ROW_BANNER:  g_st.opt.enableTopBanner      = !g_st.opt.enableTopBanner;      break;
        case HIT_ROW_PADDING: g_st.opt.enableExtremePadding = !g_st.opt.enableExtremePadding; break;
        case HIT_ROW_OVERLAY: g_st.opt.preserveTypeOverlay  = !g_st.opt.preserveTypeOverlay;  break;
        case HIT_ROW_SPACE:   g_st.opt.enableSpacePreview   = !g_st.opt.enableSpacePreview;   break;
        case HIT_ROW_AUTO:    g_st.opt.autoStartTray        = !g_st.opt.autoStartTray;        break;
        case HIT_LINK_ALL:
            for (int i = 0; i < kNumFormats; ++i) g_st.opt.formatEnabled[i] = true;
            break;
        case HIT_LINK_COMMON:
            for (int i = 0; i < kNumFormats; ++i) g_st.opt.formatEnabled[i] = kFormats[i].commonPreset;
            break;
        case HIT_BTN_DEFAPP: {
            std::wstring dstExe = GetInstallDir() + L"\\FlyLook.exe";
            if (!FileExists(dstExe)) dstExe = GetExePath();
            RegisterAsDefaultImageViewer(dstExe);
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
            // Open Windows 11/10 official Default Apps page focused directly on FlyLook (1 click to claim JPG/PNG/WebP/GIF!)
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
            bool ok = DoInstallOrApply(g_st.opt, true, err);
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            g_st.busy = false;
            RefreshStatusState();
            if (ok) ShowToast(hwnd, L"已保存并无感刷新缓存，在文件夹按 F5 或按空格即刻体验");
            else MessageBoxW(hwnd, err.c_str(), kAppName, MB_ICONERROR);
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

            // Seamless macOS-style titlebar matching #F5F5F7 canvas on Windows 11!
            COLORREF capCol = RGB(245, 245, 247);
            COLORREF txtCol = RGB(29, 29, 31);
            DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &capCol, sizeof(capCol));
            DwmSetWindowAttribute(hwnd, 36 /* DWMWA_TEXT_COLOR */,    &txtCol, sizeof(txtCol));
            DWORD corner = 2 /* DWMWCP_ROUND */;
            DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));

            HINSTANCE hInst = GetModuleHandleW(nullptr);
            HICON hBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
            HICON hSm  = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSm));

            g_st.opt = LoadCurrentOptions();
            RefreshStatusState();
            ComputeLayoutRects();
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            BeginPaint(hwnd, &ps);
            PaintAppleWindow(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            float x = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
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
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            g_st.pressedId = HitTestDip(x, y);
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            ReleaseCapture();
            float x = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / static_cast<float>(g_st.dpi);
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
        case WM_SIZE:
            if (g_st.rt) {
                g_st.rt->Resize(D2D1::SizeU(LOWORD(lParam), HIWORD(lParam)));
            }
            return 0;
        case WM_DESTROY:
            DiscardRenderTarget();
            SafeRel(g_st.tfBrand);
            SafeRel(g_st.tfSection);
            SafeRel(g_st.tfRowTitle);
            SafeRel(g_st.tfRowSub);
            SafeRel(g_st.tfChip);
            SafeRel(g_st.tfBtn);
            SafeRel(g_st.tfSmall);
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
        // Double-clicking an image associated with FlyLook (or Right-Click -> Open with FlyLook):
        // Windows passes the file path directly as argv[1]! Launch Official Full-Precision Viewer Mode!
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
    int cw = MulDiv(static_cast<int>(AppleUi::kWinDipW), static_cast<int>(initDpi), 96);
    int ch = MulDiv(static_cast<int>(AppleUi::kWinDipH), static_cast<int>(initDpi), 96);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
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
