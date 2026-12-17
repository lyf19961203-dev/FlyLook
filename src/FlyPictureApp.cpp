// FlyPictureApp.cpp — Fly Picture v1.1.0 Native Win32 Control Panel, Installer & Spacebar HD Quick Preview
// Zero external dependencies (pure Win32 C++17, Per-Monitor DPI v2, ComCtl32 v6, no UAC required)
// Supports GUI mode (double-click), Tray Spacebar HD Viewer (--tray), Standalone Preview (--preview <file>),
// and CLI mode: --install | --uninstall | --refresh | --stop-tray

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
#include <commctrl.h>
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

static const wchar_t *kAppName       = L"Fly Picture";
static const wchar_t *kAppVersion    = L"v1.1.0";
static const wchar_t *kCfgRegKey     = L"Software\\FlyPicture";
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
};

static const FormatDef kFormats[] = {
    {L".ai",       L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D301}", L"Fly Picture (AI)",       true,  true },
    {L".pdf",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D305}", L"Fly Picture (PDF)",      true,  false},
    {L".psd",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D302}", L"Fly Picture (PSD)",      true,  true },
    {L".psb",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D306}", L"Fly Picture (PSB)",      true,  true },
    {L".svg",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D303}", L"Fly Picture (SVG)",      true,  false},
    {L".eps",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D304}", L"Fly Picture (EPS)",      true,  true },
    {L".cdr",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D307}", L"Fly Picture (CDR)",      true,  true },
    {L".sketch",   L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D308}", L"Fly Picture (SKETCH)",   false, false},
    {L".fig",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D309}", L"Fly Picture (FIG)",      false, false},
    {L".afdesign", L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"Fly Picture (Affinity)", false, false},
    {L".afphoto",  L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"Fly Picture (Affinity)", false, false},
    {L".afpub",    L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30A}", L"Fly Picture (Affinity)", false, false},
    {L".tga",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30B}", L"Fly Picture (TGA)",      false, false},
    {L".hdr",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30C}", L"Fly Picture (HDR)",      false, false},
    {L".dds",      L"{8A4F2E10-7C3B-4D9A-B5E2-91F0C4A8D30D}", L"Fly Picture (DDS)",      false, false},
};
static constexpr int kNumFormats = static_cast<int>(sizeof(kFormats) / sizeof(kFormats[0]));

static const wchar_t *kStdImageExts[] = {
    L".jpg", L".jpeg", L".png", L".gif", L".bmp", L".webp", L".tif", L".tiff"
};

// ============================================================================
// Registry, Process, ACL & Shell Helpers
// ============================================================================

static bool RegReadString(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName, std::wstring &out) {
    out.clear();
    DWORD cb = 0;
    if (RegGetValueW(hRoot, subKey, valName, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, nullptr, &cb) != ERROR_SUCCESS || cb <= 2) {
        return false;
    }
    std::vector<wchar_t> buf(cb / sizeof(wchar_t) + 2, L'\0');
    if (RegGetValueW(hRoot, subKey, valName, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buf.data(), &cb) != ERROR_SUCCESS) {
        return false;
    }
    out = buf.data();
    return !out.empty();
}

static DWORD RegReadDword(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName, DWORD defVal) {
    DWORD val = defVal, cb = sizeof(val);
    if (RegGetValueW(hRoot, subKey, valName, RRF_RT_REG_DWORD, nullptr, &val, &cb) == ERROR_SUCCESS) return val;
    return defVal;
}

static bool RegWriteString(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName, const wchar_t *val) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(hRoot, subKey, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return false;
    DWORD cb = static_cast<DWORD>((wcslen(val) + 1) * sizeof(wchar_t));
    LSTATUS st = RegSetValueExW(hKey, valName, 0, REG_SZ, reinterpret_cast<const BYTE *>(val), cb);
    RegCloseKey(hKey);
    return st == ERROR_SUCCESS;
}

static bool RegWriteDword(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName, DWORD val) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(hRoot, subKey, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return false;
    LSTATUS st = RegSetValueExW(hKey, valName, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&val), sizeof(val));
    RegCloseKey(hKey);
    return st == ERROR_SUCCESS;
}

static bool RegWriteMultiSz(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName, const std::vector<std::wstring> &items) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(hRoot, subKey, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return false;
    std::vector<wchar_t> blob;
    for (const auto &s : items) {
        if (s.empty()) continue;
        blob.insert(blob.end(), s.begin(), s.end());
        blob.push_back(L'\0');
    }
    blob.push_back(L'\0');
    if (blob.size() == 1) blob.push_back(L'\0');
    LSTATUS st = RegSetValueExW(hKey, valName, 0, REG_MULTI_SZ,
                                reinterpret_cast<const BYTE *>(blob.data()),
                                static_cast<DWORD>(blob.size() * sizeof(wchar_t)));
    RegCloseKey(hKey);
    return st == ERROR_SUCCESS;
}

static std::vector<std::wstring> RegReadMultiSz(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName) {
    std::vector<std::wstring> out;
    DWORD cb = 0;
    if (RegGetValueW(hRoot, subKey, valName, RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &cb) != ERROR_SUCCESS || cb <= 2) return out;
    std::vector<wchar_t> buf(cb / sizeof(wchar_t) + 2, L'\0');
    if (RegGetValueW(hRoot, subKey, valName, RRF_RT_REG_MULTI_SZ, nullptr, buf.data(), &cb) != ERROR_SUCCESS) return out;
    const wchar_t *p = buf.data();
    while (*p) {
        out.emplace_back(p);
        p += wcslen(p) + 1;
    }
    return out;
}

static bool RegKeyExists(HKEY hRoot, const wchar_t *subKey) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(hRoot, subKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }
    return false;
}

static void RegDeleteValueSafe(HKEY hRoot, const wchar_t *subKey, const wchar_t *valName) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(hRoot, subKey, 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
        RegDeleteValueW(hKey, valName);
        RegCloseKey(hKey);
    }
}

static bool IsOurClsid(const std::wstring &val) {
    if (_wcsicmp(val.c_str(), kIconFbClsid) == 0) return true;
    for (const auto &f : kFormats) {
        if (_wcsicmp(val.c_str(), f.clsid) == 0) return true;
    }
    return false;
}

static std::wstring GetLocalAppDataDir() {
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf))) return buf;
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    return (n > 0 && n < MAX_PATH) ? std::wstring(buf) : L"";
}

static std::wstring GetInstallDir() {
    std::wstring base = GetLocalAppDataDir();
    return base.empty() ? L"" : (base + L"\\FlyPicture");
}

static std::wstring GetExePath() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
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
    std::wstring lnkPath = std::wstring(programsDir) + L"\\Fly Picture.lnk";

    IShellLinkW *psl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&psl))) || !psl) {
        return false;
    }
    psl->SetPath(targetExe.c_str());
    psl->SetDescription(L"Fly Picture - 设计师极速缩略图增强工具");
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
        std::wstring lnkPath = std::wstring(programsDir) + L"\\Fly Picture.lnk";
        DeleteFileW(lnkPath.c_str());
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

static bool IsProcessRunning(const wchar_t *exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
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
// Core Operations: Install/Apply, Refresh Cache, Uninstall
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

static bool IsFlyPictureInstalled(int *outActiveCount = nullptr) {
    std::wstring dllPath = GetInstallDir() + L"\\FlyPicture.dll";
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
    bool installed = IsFlyPictureInstalled();
    opt.enableTopBanner       = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableTopBanner", 1) != 0);
    opt.enableExtremePadding  = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableExtremePadding", 1) != 0);
    opt.preserveTypeOverlay   = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"PreserveTypeOverlay", 1) != 0);
    opt.protectStandardImages = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"ProtectStandardImages", 1) != 0);
    opt.enableSpacePreview    = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableSpacePreview", 1) != 0);
    opt.autoStartTray         = (RegReadDword(HKEY_CURRENT_USER, kCfgRegKey, L"AutoStartTray", 1) != 0);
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

// Minimal official IEmptyVolumeCache definition (from emptyvc.h) to purge Windows Thumbnail Cache
// via C:\Windows\System32\thumbcache.dll WITHOUT killing explorer.exe or hitting file-lock failures!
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
        if (SUCCEEDED(evc->Purge(static_cast<DWORDLONG>(-1), nullptr))) {
            ok = true;
        }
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

    // 1. Preferred zero-flicker official Windows COM purge (clears locked thumbcache_*.db & negative cache cleanly!)
    bool purged = PurgeThumbCacheViaOfficialCom();

    // 2. Fallback only if official COM cleaner is unavailable on a stripped Windows image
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

    // Refresh icon cache gently & notify all open Explorer windows to re-fetch thumbnails
    RunHiddenCmd(L"ie4uinit.exe -show", 3000);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

#include "FlyQuickPreview.h"

static bool DoInstallOrApply(const AppOptions &opt, bool doRefreshCache, std::wstring &errMsg) {
    errMsg.clear();
    std::wstring installDir = GetInstallDir();
    if (installDir.empty()) { errMsg = L"无法定位 %LocalAppData% 目录。"; return false; }

    std::wstring dstDll = installDir + L"\\FlyPicture.dll";
    std::wstring dstExe = installDir + L"\\FlyPicture.exe";

    // Locate source FlyPicture.dll (next to current exe first, else already deployed)
    std::wstring srcDll = GetExeDir() + L"\\FlyPicture.dll";
    if (!FileExists(srcDll)) srcDll = dstDll;
    if (!FileExists(srcDll)) {
        errMsg = L"未找到核心引擎文件 FlyPicture.dll，请确保 FlyPicture.exe 与 FlyPicture.dll 在同一文件夹内。";
        return false;
    }

    CreateDirectoryW(installDir.c_str(), nullptr);
    FlyPreview::StopTrayDaemon();
    KillProcessesByName(L"dllhost.exe");
    Sleep(250);
    CleanupOldFilesInDir(installDir);

    if (!CopyWithSafeReplace(srcDll, dstDll)) {
        errMsg = L"部署 FlyPicture.dll 失败（文件被占用或无权限）。";
        return false;
    }
    CopyWithSafeReplace(GetExePath(), dstExe);

    // Grant Read & Execute permissions to AppContainer / Users so Windows 11 sandboxed DllHost.exe always loads cleanly
    std::wstring icaclsCmd = L"icacls \"" + installDir +
                             L"\" /grant \"*S-1-15-2-1:(OI)(CI)(RX)\" \"*S-1-15-2-2:(OI)(CI)(RX)\" \"*S-1-5-32-545:(OI)(CI)(RX)\" /Q";
    RunHiddenCmd(icaclsCmd, 6000);

    // Save preferences
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableTopBanner",       opt.enableTopBanner ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableExtremePadding",  opt.enableExtremePadding ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"PaddingRatioPct",       62);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"PreserveTypeOverlay",   opt.preserveTypeOverlay ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"ProtectStandardImages", opt.protectStandardImages ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"EnableSpacePreview",    opt.enableSpacePreview ? 1 : 0);
    RegWriteDword(HKEY_CURRENT_USER, kCfgRegKey, L"AutoStartTray",         opt.autoStartTray ? 1 : 0);

    // Register all unique CLSIDs (13 thumbnail providers + 1 icon passthrough)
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
        RegWriteString(HKEY_CURRENT_USER, ck.c_str(), nullptr, L"Fly Picture (Native DefaultIcon Passthrough)");
        RegWriteString(HKEY_CURRENT_USER, ik.c_str(), nullptr, dstDll.c_str());
        RegWriteString(HKEY_CURRENT_USER, ik.c_str(), L"ThreadingModel", L"Both");
    }

    // Clear previously bound ProgIDs before re-evaluating enabled formats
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

            // Dynamic ProgID precedence override (e.g. CorelDraw.Graphic.27)
            for (const auto &progId : cands) {
                std::wstring pLm = std::wstring(L"Software\\Classes\\") + progId + L"\\ShellEx\\" + kThumbIid;
                if (RegKeyExists(HKEY_LOCAL_MACHINE, pLm.c_str()) || RegKeyExists(HKEY_CURRENT_USER, pLm.c_str())) {
                    RegWriteString(HKEY_CURRENT_USER, pLm.c_str(), nullptr, f.clsid);
                    if (std::find(boundProgIds.begin(), boundProgIds.end(), progId) == boundProgIds.end()) {
                        boundProgIds.push_back(progId);
                    }
                }
            }

            // Dynamic native bottom-right TypeOverlay discovery (zero hardcoded paths!)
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
                // Explicitly suppress bottom-right overlay icon when unchecked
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

    // Standard raster image protection (keep JPG/PNG/GIF/BMP/WEBP/TIF on native Windows PhotoMetadataHandler)
    for (const wchar_t *ext : kStdImageExts) {
        std::vector<std::wstring> cands;
        CollectCandidateProgIds(ext, cands);
        for (const auto &c : cands) allIconScanProgIds.push_back(c);
        if (opt.protectStandardImages) {
            std::wstring extKey = std::wstring(L"Software\\Classes\\") + ext;
            std::wstring shellEx = extKey + L"\\ShellEx\\" + kThumbIid;
            RegWriteString(HKEY_CURRENT_USER, extKey.c_str(), L"PerceivedType", L"image");
            RegWriteString(HKEY_CURRENT_USER, shellEx.c_str(), nullptr, kWinPhotoClsid);
        }
    }

    // Neutralize broken legacy SageThumbs HKLM IconHandler if installed on user's PC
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
    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"BoundIconProgIds", boundIconProgIds);
    RegWriteMultiSz(HKEY_CURRENT_USER, kCfgRegKey, L"OwnedTypeOverlayExts", ownedOverlays);

    CreateStartMenuShortcut(dstExe);
    FlyPreview::SetAutoStartTray(opt.enableSpacePreview && opt.autoStartTray, dstExe);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

    if (doRefreshCache) RefreshSystemThumbCache();
    if (opt.enableSpacePreview) {
        FlyPreview::StartTrayDaemon(dstExe);
        Sleep(180);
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
        std::wstring ek = std::wstring(L"Software\\Classes\\") + ext;
        RegDeleteValueSafe(HKEY_CURRENT_USER, ek.c_str(), L"TypeOverlay");
    }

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
        std::wstring dll = installDir + L"\\FlyPicture.dll";
        if (!DeleteFileW(dll.c_str())) MoveFileExW(dll.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
        CleanupOldFilesInDir(installDir);
        std::wstring exe = installDir + L"\\FlyPicture.exe";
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
// Modern Per-Monitor DPI-Aware Win32 GUI Control Panel
// ============================================================================

enum CtrlId {
    ID_CHK_BANNER     = 101,
    ID_CHK_PADDING    = 102,
    ID_CHK_OVERLAY    = 103,
    ID_CHK_STDPHOTO   = 104,
    ID_CHK_SPACEVIEW  = 105,
    ID_CHK_AUTOSTART  = 106,
    ID_BTN_ALL_FMT    = 110,
    ID_BTN_COMMON_FMT = 111,
    ID_BTN_INSTALL    = 120,
    ID_BTN_REFRESH    = 121,
    ID_BTN_UNINSTALL  = 122,
    ID_FMT_BASE       = 200
};

struct UiState {
    HWND hwnd = nullptr;
    UINT dpi = 96;
    HFONT fTitle = nullptr;
    HFONT fSub = nullptr;
    HFONT fSection = nullptr;
    HFONT fBody = nullptr;
    HFONT fSmall = nullptr;
    HFONT fBtnBold = nullptr;
    HBRUSH brCanvas = nullptr;
    HBRUSH brCard = nullptr;
    HICON hAppIcon = nullptr;
    HICON hAppIconSmall = nullptr;

    HWND chkBanner = nullptr;
    HWND chkPadding = nullptr;
    HWND chkOverlay = nullptr;
    HWND chkStdPhoto = nullptr;
    HWND chkSpaceView = nullptr;
    HWND chkAutoStart = nullptr;
    HWND chkFmt[kNumFormats] = {};
    HWND btnAllFmt = nullptr;
    HWND btnCommonFmt = nullptr;
    HWND btnInstall = nullptr;
    HWND btnRefresh = nullptr;
    HWND btnUninstall = nullptr;

    bool isInstalled = false;
    bool trayRunning = false;
    int activeFmtCount = 0;
    std::wstring statusSubText;

    int S(int dip) const { return MulDiv(dip, static_cast<int>(dpi), 96); }
};

static UiState g_ui;

static void UpdateStatusData() {
    g_ui.isInstalled = IsFlyPictureInstalled(&g_ui.activeFmtCount);
    g_ui.trayRunning = FlyPreview::IsTrayDaemonRunning();
    if (g_ui.isInstalled) {
        g_ui.statusSubText = g_ui.trayRunning
            ? L"缩略图引擎已就绪  ·  按空格高清看图托盘运行中（纯用户态，零依赖）"
            : L"引擎位置：%LocalAppData%\\FlyPicture\\FlyPicture.dll（按空格预览未启动）";
    } else {
        g_ui.statusSubText = L"点击下方「一键安装 / 应用设置」即刻启用缩略图与按空格高清看图";
    }
    if (g_ui.btnUninstall) EnableWindow(g_ui.btnUninstall, g_ui.isInstalled ? TRUE : FALSE);
}

static void SyncUiFromRegistry() {
    AppOptions opt = LoadCurrentOptions();
    SendMessageW(g_ui.chkBanner,    BM_SETCHECK, opt.enableTopBanner       ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_ui.chkPadding,   BM_SETCHECK, opt.enableExtremePadding  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_ui.chkOverlay,   BM_SETCHECK, opt.preserveTypeOverlay   ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_ui.chkStdPhoto,  BM_SETCHECK, opt.protectStandardImages ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_ui.chkSpaceView, BM_SETCHECK, opt.enableSpacePreview    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_ui.chkAutoStart, BM_SETCHECK, opt.autoStartTray         ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(g_ui.chkAutoStart, opt.enableSpacePreview ? TRUE : FALSE);
    for (int i = 0; i < kNumFormats; ++i) {
        SendMessageW(g_ui.chkFmt[i], BM_SETCHECK, opt.formatEnabled[i] ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    UpdateStatusData();
    InvalidateRect(g_ui.hwnd, nullptr, TRUE);
}

static AppOptions CollectUiOptions() {
    AppOptions opt;
    opt.enableTopBanner       = (SendMessageW(g_ui.chkBanner,    BM_GETCHECK, 0, 0) == BST_CHECKED);
    opt.enableExtremePadding  = (SendMessageW(g_ui.chkPadding,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    opt.preserveTypeOverlay   = (SendMessageW(g_ui.chkOverlay,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    opt.protectStandardImages = (SendMessageW(g_ui.chkStdPhoto,  BM_GETCHECK, 0, 0) == BST_CHECKED);
    opt.enableSpacePreview    = (SendMessageW(g_ui.chkSpaceView, BM_GETCHECK, 0, 0) == BST_CHECKED);
    opt.autoStartTray         = (SendMessageW(g_ui.chkAutoStart, BM_GETCHECK, 0, 0) == BST_CHECKED);
    for (int i = 0; i < kNumFormats; ++i) {
        opt.formatEnabled[i] = (SendMessageW(g_ui.chkFmt[i], BM_GETCHECK, 0, 0) == BST_CHECKED);
    }
    return opt;
}

static void CreateUiFonts() {
    auto mk = [&](int pt, int weight, const wchar_t *face) -> HFONT {
        return CreateFontW(-MulDiv(pt, static_cast<int>(g_ui.dpi), 72), 0, 0, 0, weight,
                           FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    };
    g_ui.fTitle   = mk(16, FW_BOLD,     L"Segoe UI");
    g_ui.fSub     = mk(9,  FW_NORMAL,   L"Microsoft YaHei UI");
    g_ui.fSection = mk(10, FW_SEMIBOLD, L"Microsoft YaHei UI");
    g_ui.fBody    = mk(9,  FW_NORMAL,   L"Microsoft YaHei UI");
    g_ui.fSmall   = mk(8,  FW_NORMAL,   L"Microsoft YaHei UI");
    g_ui.fBtnBold = mk(9,  FW_SEMIBOLD, L"Microsoft YaHei UI");
}

static void FillRoundedRect(HDC hdc, RECT rc, int radius, COLORREF fill, COLORREF border) {
    HBRUSH hbr = CreateSolidBrush(fill);
    HPEN hpen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldB = SelectObject(hdc, hbr);
    HGDIOBJ oldP = SelectObject(hdc, hpen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(hbr);
    DeleteObject(hpen);
}

static void PaintMainWindow(HWND hwnd, HDC hdc) {
    RECT rcClient = {};
    GetClientRect(hwnd, &rcClient);
    int W = rcClient.right;

    // Canvas background
    FillRect(hdc, &rcClient, g_ui.brCanvas);

    // 1. Modern Deep Navy Header Banner (84 DIPs)
    int hdrH = g_ui.S(84);
    RECT rcHdr = {0, 0, W, hdrH};
    HBRUSH brHdr = CreateSolidBrush(RGB(18, 26, 44));
    FillRect(hdc, &rcHdr, brHdr);
    DeleteObject(brHdr);

    // Signature 4-color top accent strip (4 DIPs)
    int stripH = std::max(3, g_ui.S(4));
    COLORREF segCols[4] = {RGB(255, 154, 0), RGB(229, 57, 53), RGB(0, 148, 255), RGB(15, 185, 110)};
    int segW = W / 4;
    for (int i = 0; i < 4; ++i) {
        RECT rSeg = {i * segW, 0, (i == 3) ? W : (i + 1) * segW, stripH};
        HBRUSH bs = CreateSolidBrush(segCols[i]);
        FillRect(hdc, &rSeg, bs);
        DeleteObject(bs);
    }

    // Header app icon
    int icoSz = g_ui.S(44);
    if (g_ui.hAppIcon) {
        DrawIconEx(hdc, g_ui.S(22), g_ui.S(22), g_ui.hAppIcon, icoSz, icoSz, 0, nullptr, DI_NORMAL);
    }

    // Header Title + dynamically measured Version pill + Subtitle
    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(hdc, g_ui.fTitle);
    SetTextColor(hdc, RGB(255, 255, 255));
    RECT rcTitle = {g_ui.S(78), g_ui.S(18), g_ui.S(340), g_ui.S(48)};
    DrawTextW(hdc, kAppName, -1, &rcTitle, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    SIZE szTitle = {};
    GetTextExtentPoint32W(hdc, kAppName, static_cast<int>(wcslen(kAppName)), &szTitle);
    int pillLeft = g_ui.S(78) + szTitle.cx + g_ui.S(10);
    RECT rcPill = {pillLeft, g_ui.S(24), pillLeft + g_ui.S(54), g_ui.S(43)};
    FillRoundedRect(hdc, rcPill, g_ui.S(8), RGB(38, 62, 108), RGB(64, 102, 170));
    SelectObject(hdc, g_ui.fSmall);
    SetTextColor(hdc, RGB(186, 218, 255));
    DrawTextW(hdc, kAppVersion, -1, &rcPill, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    SelectObject(hdc, g_ui.fSub);
    SetTextColor(hdc, RGB(176, 194, 222));
    RECT rcSub = {g_ui.S(78), g_ui.S(49), W - g_ui.S(20), g_ui.S(72)};
    DrawTextW(hdc, L"设计师缩略图 + 按空格高清看图套件 · 15 种专业格式 · 零第三方依赖", -1, &rcSub, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    int padX = g_ui.S(18);
    int cardW = W - padX * 2;
    int rad = g_ui.S(10);

    // 2. Card 1: Status Card (y=98..162)
    RECT rcCard1 = {padX, g_ui.S(98), padX + cardW, g_ui.S(162)};
    FillRoundedRect(hdc, rcCard1, rad, RGB(255, 255, 255), RGB(222, 228, 238));

    COLORREF dotCol = g_ui.isInstalled ? RGB(16, 163, 74) : RGB(148, 163, 184);
    HBRUSH brDot = CreateSolidBrush(dotCol);
    HPEN penDot = CreatePen(PS_SOLID, 1, dotCol);
    HGDIOBJ oB = SelectObject(hdc, brDot);
    HGDIOBJ oP = SelectObject(hdc, penDot);
    int dSz = g_ui.S(10);
    Ellipse(hdc, padX + g_ui.S(16), g_ui.S(115), padX + g_ui.S(16) + dSz, g_ui.S(115) + dSz);
    SelectObject(hdc, oB); SelectObject(hdc, oP);
    DeleteObject(brDot); DeleteObject(penDot);

    SelectObject(hdc, g_ui.fSection);
    SetTextColor(hdc, RGB(24, 34, 52));
    wchar_t stHeadline[128] = {};
    if (g_ui.isInstalled) {
        _snwprintf(stHeadline, 127, L"已安装并生效 · 当前已接管 %d / %d 种设计师格式", g_ui.activeFmtCount, kNumFormats);
    } else {
        wcscpy(stHeadline, L"尚未安装（绿色单包，随时一键安装或彻底卸载）");
    }
    RECT rcSt1 = {padX + g_ui.S(34), g_ui.S(109), padX + cardW - g_ui.S(14), g_ui.S(131)};
    DrawTextW(hdc, stHeadline, -1, &rcSt1, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    SelectObject(hdc, g_ui.fSmall);
    SetTextColor(hdc, RGB(100, 116, 139));
    RECT rcSt2 = {padX + g_ui.S(34), g_ui.S(133), padX + cardW - g_ui.S(14), g_ui.S(154)};
    DrawTextW(hdc, g_ui.statusSubText.c_str(), -1, &rcSt2, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS);

    // 3. Card 2: Display & Spacebar Quick Preview Preferences Card (y=174..362)
    RECT rcCard2 = {padX, g_ui.S(174), padX + cardW, g_ui.S(362)};
    FillRoundedRect(hdc, rcCard2, rad, RGB(255, 255, 255), RGB(222, 228, 238));
    SelectObject(hdc, g_ui.fSection);
    SetTextColor(hdc, RGB(24, 34, 52));
    RECT rcS2 = {padX + g_ui.S(16), g_ui.S(184), padX + cardW - g_ui.S(16), g_ui.S(204)};
    DrawTextW(hdc, L"视觉偏好与按空格高清快看", -1, &rcS2, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 4. Card 3: Formats Card (y=374..520)
    RECT rcCard3 = {padX, g_ui.S(374), padX + cardW, g_ui.S(520)};
    FillRoundedRect(hdc, rcCard3, rad, RGB(255, 255, 255), RGB(222, 228, 238));
    RECT rcS3 = {padX + g_ui.S(16), g_ui.S(386), padX + g_ui.S(320), g_ui.S(408)};
    DrawTextW(hdc, L"接管的设计师源文件格式（15 种）", -1, &rcS3, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 5. Footer
    SelectObject(hdc, g_ui.fSmall);
    SetTextColor(hdc, RGB(120, 134, 154));
    RECT rcFoot = {padX, g_ui.S(580), padX + cardW, g_ui.S(600)};
    DrawTextW(hdc, L"MIT Open Source  ·  免管理员权限 (HKCU)  ·  缩略图 + 空格高清看图一体", -1, &rcFoot, DT_CENTER | DT_SINGLELINE | DT_VCENTER);

    SelectObject(hdc, oldFont);
}

static void DrawPrimaryAccentButton(const DRAWITEMSTRUCT *dis) {
    bool pressed = ((dis->itemState & ODS_SELECTED) != 0);
    bool disabled = ((dis->itemState & ODS_DISABLED) != 0);
    COLORREF bg = disabled ? RGB(180, 192, 208) : (pressed ? RGB(0, 74, 140) : RGB(0, 103, 192));
    COLORREF bd = disabled ? RGB(160, 174, 192) : RGB(0, 84, 160);

    FillRect(dis->hDC, &dis->rcItem, g_ui.brCanvas);
    FillRoundedRect(dis->hDC, dis->rcItem, g_ui.S(8), bg, bd);

    wchar_t text[64] = {};
    GetWindowTextW(dis->hwndItem, text, 64);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, RGB(255, 255, 255));
    HGDIOBJ oldF = SelectObject(dis->hDC, g_ui.fBtnBold);
    RECT rcTxt = dis->rcItem;
    DrawTextW(dis->hDC, text, -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dis->hDC, oldF);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_ui.hwnd = hwnd;
            HMODULE hU32 = GetModuleHandleW(L"user32.dll");
            using PFN_GetDpiForWindow = UINT (WINAPI *)(HWND);
            auto pfnDpi = hU32 ? reinterpret_cast<PFN_GetDpiForWindow>(GetProcAddress(hU32, "GetDpiForWindow")) : nullptr;
            g_ui.dpi = pfnDpi ? pfnDpi(hwnd) : 96;
            if (g_ui.dpi < 96) g_ui.dpi = 96;

            CreateUiFonts();
            g_ui.brCanvas = CreateSolidBrush(RGB(244, 247, 251));
            g_ui.brCard   = CreateSolidBrush(RGB(255, 255, 255));

            HINSTANCE hInst = GetModuleHandleW(nullptr);
            g_ui.hAppIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, g_ui.S(48), g_ui.S(48), LR_DEFAULTCOLOR));
            g_ui.hAppIconSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, g_ui.S(16), g_ui.S(16), LR_DEFAULTCOLOR));
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_ui.hAppIcon));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_ui.hAppIconSmall));

            auto mkChk = [&](int id, const wchar_t *txt, int x, int y, int w, int h) -> HWND {
                HWND c = CreateWindowExW(0, L"BUTTON", txt,
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                         g_ui.S(x), g_ui.S(y), g_ui.S(w), g_ui.S(h),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
                SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g_ui.fBody), TRUE);
                return c;
            };
            auto mkBtn = [&](int id, const wchar_t *txt, int x, int y, int w, int h, DWORD extraStyle, HFONT fnt) -> HWND {
                HWND b = CreateWindowExW(0, L"BUTTON", txt,
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | extraStyle,
                                         g_ui.S(x), g_ui.S(y), g_ui.S(w), g_ui.S(h),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
                SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(fnt), TRUE);
                return b;
            };

            // Display & Spacebar Preview option checkboxes inside Card 2
            g_ui.chkBanner    = mkChk(ID_CHK_BANNER,    L"设计源文件顶部显示彩色格式条（2345 风格，普通图片保持纯净）", 34, 210, 490, 22);
            g_ui.chkPadding   = mkChk(ID_CHK_PADDING,   L"超窄 / 超宽画板智能补白卡片（手环、横幅等完整显示且不丢角标）", 34, 234, 490, 22);
            g_ui.chkOverlay   = mkChk(ID_CHK_OVERLAY,   L"自动保留右下角原生软件角标（动态识别本机 AI / PS / CDR 等图标）", 34, 258, 490, 22);
            g_ui.chkStdPhoto  = mkChk(ID_CHK_STDPHOTO,  L"保护普通图片（JPG / PNG / WEBP 等）走 Windows 原生引擎", 34, 282, 490, 22);
            g_ui.chkSpaceView = mkChk(ID_CHK_SPACEVIEW, L"启用按空格高清快看（选中设计稿/图片按空格秒看全图与尺寸）", 34, 308, 490, 22);
            g_ui.chkAutoStart = mkChk(ID_CHK_AUTOSTART, L"开机自动启动按空格预览托盘（纯用户态，常驻内存仅约 4 MB）", 54, 332, 470, 22);

            // Format preset quick buttons inside Card 3 header
            g_ui.btnAllFmt    = mkBtn(ID_BTN_ALL_FMT,    L"全选",     426, 385, 48, 24, BS_PUSHBUTTON, g_ui.fSmall);
            g_ui.btnCommonFmt = mkBtn(ID_BTN_COMMON_FMT, L"仅常用",   480, 385, 52, 24, BS_PUSHBUTTON, g_ui.fSmall);

            // 15 format checkboxes in clean 3x5 grid inside Card 3
            for (int i = 0; i < kNumFormats; ++i) {
                int row = i / 5;
                int col = i % 5;
                int x = 34 + col * 100;
                int y = 420 + row * 31;
                g_ui.chkFmt[i] = mkChk(ID_FMT_BASE + i, kFormats[i].ext, x, y, 94, 22);
            }

            // Bottom Action Buttons
            g_ui.btnInstall   = mkBtn(ID_BTN_INSTALL,   L"一键安装 / 应用设置",  18, 532, 206, 38, BS_OWNERDRAW,  g_ui.fBtnBold);
            g_ui.btnRefresh   = mkBtn(ID_BTN_REFRESH,   L"刷新缩略图缓存",      236, 532, 152, 38, BS_PUSHBUTTON, g_ui.fBody);
            g_ui.btnUninstall = mkBtn(ID_BTN_UNINSTALL, L"彻底卸载",            400, 532, 142, 38, BS_PUSHBUTTON, g_ui.fBody);

            SyncUiFromRegistry();
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            HWND hCtl = reinterpret_cast<HWND>(lParam);
            if (hCtl == g_ui.btnInstall || hCtl == g_ui.btnRefresh || hCtl == g_ui.btnUninstall) {
                SetBkMode(hdc, TRANSPARENT);
                return reinterpret_cast<INT_PTR>(g_ui.brCanvas);
            }
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(34, 46, 66));
            return reinterpret_cast<INT_PTR>(g_ui.brCard);
        }
        case WM_DRAWITEM: {
            auto *dis = reinterpret_cast<const DRAWITEMSTRUCT *>(lParam);
            if (dis && dis->CtlID == ID_BTN_INSTALL) {
                DrawPrimaryAccentButton(dis);
                return TRUE;
            }
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintMainWindow(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == ID_CHK_SPACEVIEW) {
                bool on = (SendMessageW(g_ui.chkSpaceView, BM_GETCHECK, 0, 0) == BST_CHECKED);
                EnableWindow(g_ui.chkAutoStart, on ? TRUE : FALSE);
            } else if (id == ID_BTN_ALL_FMT) {
                for (int i = 0; i < kNumFormats; ++i) SendMessageW(g_ui.chkFmt[i], BM_SETCHECK, BST_CHECKED, 0);
            } else if (id == ID_BTN_COMMON_FMT) {
                for (int i = 0; i < kNumFormats; ++i) {
                    SendMessageW(g_ui.chkFmt[i], BM_SETCHECK, kFormats[i].commonPreset ? BST_CHECKED : BST_UNCHECKED, 0);
                }
            } else if (id == ID_BTN_INSTALL) {
                AppOptions opt = CollectUiOptions();
                bool anyChecked = false;
                for (int i = 0; i < kNumFormats; ++i) if (opt.formatEnabled[i]) anyChecked = true;
                if (!anyChecked) {
                    MessageBoxW(hwnd, L"请至少勾选一种设计师文件格式。", kAppName, MB_ICONWARNING);
                    return 0;
                }
                SetCursor(LoadCursorW(nullptr, IDC_WAIT));
                std::wstring err;
                bool ok = DoInstallOrApply(opt, true, err);
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                SyncUiFromRegistry();
                if (ok) {
                    MessageBoxW(hwnd, L"Fly Picture 已成功安装并刷新缩略图缓存！\n\n现在打开任意设计文件夹即可查看极速缩略图，选中文件按「空格键」即可秒看高清全图与尺寸信息。", kAppName, MB_ICONINFORMATION);
                } else {
                    MessageBoxW(hwnd, err.c_str(), kAppName, MB_ICONERROR);
                }
            } else if (id == ID_BTN_REFRESH) {
                SetCursor(LoadCursorW(nullptr, IDC_WAIT));
                RefreshSystemThumbCache();
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                MessageBoxW(hwnd, L"已清空系统缩略图与图标缓存（无需重启资源管理器）！\n\n在当前文件夹按 F5 刷新即可重新加载全部缩略图。", kAppName, MB_ICONINFORMATION);
            } else if (id == ID_BTN_UNINSTALL) {
                int ans = MessageBoxW(hwnd,
                    L"确定要彻底卸载 Fly Picture 吗？\n\n卸载会完整还原所有用户级缩略图注册项并移除核心文件，不会影响你的设计软件或文件本身。",
                    kAppName, MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2);
                if (ans == IDYES) {
                    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
                    DoUninstallAll(true);
                    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                    SyncUiFromRegistry();
                    MessageBoxW(hwnd, L"Fly Picture 已彻底卸载并还原系统设置。", kAppName, MB_ICONINFORMATION);
                }
            }
            return 0;
        }
        case WM_DESTROY: {
            if (g_ui.fTitle) DeleteObject(g_ui.fTitle);
            if (g_ui.fSub) DeleteObject(g_ui.fSub);
            if (g_ui.fSection) DeleteObject(g_ui.fSection);
            if (g_ui.fBody) DeleteObject(g_ui.fBody);
            if (g_ui.fSmall) DeleteObject(g_ui.fSmall);
            if (g_ui.fBtnBold) DeleteObject(g_ui.fBtnBold);
            if (g_ui.brCanvas) DeleteObject(g_ui.brCanvas);
            if (g_ui.brCard) DeleteObject(g_ui.brCard);
            if (g_ui.hAppIcon) DestroyIcon(g_ui.hAppIcon);
            if (g_ui.hAppIconSmall) DestroyIcon(g_ui.hAppIconSmall);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // Enable Per-Monitor DPI v2 dynamically as fallback to manifest
    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        using PFN_SetDpiCtx = BOOL (WINAPI *)(DPI_AWARENESS_CONTEXT);
        auto pfn = reinterpret_cast<PFN_SetDpiCtx>(GetProcAddress(hU32, "SetProcessDpiAwarenessContext"));
        if (pfn) pfn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    // Headless CLI, Tray Daemon, and Standalone Preview modes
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
                if (_wcsicmp(argv[i], L"--preview") == 0) {
                    targetPath = argv[i + 1];
                    break;
                }
            }
            LocalFree(argv);
            int rc = targetPath.empty() ? 1 : FlyPreview::RunStandalonePreview(hInstance, targetPath);
            CoUninitialize();
            return rc;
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

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"FlyPictureMainWindow";
    RegisterClassExW(&wc);

    // Compute DPI-aware centered window frame (560 x 560 DIPs client area)
    UINT initDpi = 96;
    if (HDC hdc = GetDC(nullptr)) {
        initDpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
        ReleaseDC(nullptr, hdc);
    }
    int cw = MulDiv(560, static_cast<int>(initDpi), 96);
    int ch = MulDiv(608, static_cast<int>(initDpi), 96);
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

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Fly Picture — 设计师极速缩略图与按空格看图套件",
                                style, sx, sy, ww, wh, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) { CoUninitialize(); return 1; }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CoUninitialize();
    return 0;
}
