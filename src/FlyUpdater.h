#pragma once
// FlyUpdater.h — FlyLook v1.4.0 Native WinHTTP Update Checker & Zero-Downtime NTFS Hot-Updater
// Zero external dependencies (pure WinHTTP + Windows built-in bsdtar + atomic NTFS MoveFileEx hot-swap)

#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace FlyUpdater {

enum UpdateMsg : UINT {
    WM_APP_UPDATE_CHECK_DONE = WM_APP + 40,
    WM_APP_UPDATE_PROGRESS   = WM_APP + 41,
    WM_APP_UPDATE_APPLY_DONE = WM_APP + 42
};

enum class UpdateState {
    Idle,
    Checking,
    UpToDate,
    Available,
    Downloading,
    Applying,
    Error
};

struct UpdateCheckResult {
    bool ok = false;
    bool hasUpdate = false;
    std::wstring latestTag;     // e.g. L"v1.5.0"
    std::wstring downloadUrl;   // e.g. L"https://github.com/.../FlyLook-v1.5.0-win64.zip"
    std::wstring errMsg;
};

struct UpdateApplyResult {
    bool ok = false;
    std::wstring newTag;
    std::wstring newExePath;
    std::wstring errMsg;
};

static void ParseSemVer(const std::wstring &tag, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    const wchar_t *p = tag.c_str();
    while (*p && (*p < L'0' || *p > L'9')) ++p;
    swscanf(p, L"%d.%d.%d", &out[0], &out[1], &out[2]);
}

// Returns < 0 if a < b, 0 if equal, > 0 if a > b
static int CompareSemVer(const std::wstring &a, const std::wstring &b) {
    int va[3], vb[3];
    ParseSemVer(a, va);
    ParseSemVer(b, vb);
    for (int i = 0; i < 3; ++i) {
        if (va[i] != vb[i]) return (va[i] < vb[i]) ? -1 : 1;
    }
    return 0;
}

static std::wstring Utf8ToWide(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &out[0], n);
    return out;
}

static bool ExtractJsonStringField(const std::string &json, const char *key, std::string &out) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    ++pos;
    std::string val;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            ++pos;
        }
        val.push_back(json[pos++]);
    }
    out = std::move(val);
    return !out.empty();
}

static HINTERNET OpenFlyHttpSession() {
    HINTERNET h = WinHttpOpen(L"FlyLook-Updater/1.4.0",
                              WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h) {
        h = WinHttpOpen(L"FlyLook-Updater/1.4.0",
                        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (h) {
        DWORD opts = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(h, WINHTTP_OPTION_SECURE_PROTOCOLS, &opts, sizeof(opts));
    }
    return h;
}

static bool HttpGetText(const std::wstring &url, std::string &outBody, DWORD &outStatus, DWORD timeoutMs = 9000) {
    outBody.clear();
    outStatus = 0;

    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[1024] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = ARRAYSIZE(host);
    uc.lpszUrlPath  = path; uc.dwUrlPathLength  = ARRAYSIZE(path);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) return false;

    HINTERNET hSess = OpenFlyHttpSession();
    if (!hSess) return false;
    WinHttpSetTimeouts(hSess, static_cast<int>(timeoutMs), static_cast<int>(timeoutMs),
                       static_cast<int>(timeoutMs), static_cast<int>(timeoutMs));

    HINTERNET hConn = WinHttpConnect(hSess, host, uc.nPort, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return false; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return false; }

    WinHttpAddRequestHeaders(hReq, L"Accept: application/json, application/vnd.github+json, */*\r\nCache-Control: no-cache\r\n", static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);

    bool ok = false;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD sz = sizeof(outStatus);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &outStatus, &sz, WINHTTP_NO_HEADER_INDEX);
        if (outStatus >= 200 && outStatus < 300) {
            char buf[8192];
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                DWORD toRead = (avail < sizeof(buf)) ? avail : static_cast<DWORD>(sizeof(buf));
                DWORD got = 0;
                if (!WinHttpReadData(hReq, buf, toRead, &got) || got == 0) break;
                outBody.append(buf, got);
                if (outBody.size() > 512u * 1024u) break;
            }
            ok = !outBody.empty();
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok;
}

// Fallback when GitHub API is rate-limited: follow redirect of /releases/latest -> /releases/tag/vX.Y.Z
static bool FetchLatestTagViaRedirect(std::wstring &outTag) {
    HINTERNET hSess = OpenFlyHttpSession();
    if (!hSess) return false;
    WinHttpSetTimeouts(hSess, 8000, 8000, 8000, 8000);
    HINTERNET hConn = WinHttpConnect(hSess, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return false; }

    HINTERNET hReq = WinHttpOpenRequest(hConn, L"HEAD", L"/lyf19961203-dev/FlyLook/releases/latest",
                                        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return false; }

    DWORD noRedir = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(hReq, WINHTTP_OPTION_DISABLE_FEATURE, &noRedir, sizeof(noRedir));

    bool ok = false;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, nullptr)) {
        wchar_t loc[512] = {};
        DWORD cb = sizeof(loc);
        if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc, &cb, WINHTTP_NO_HEADER_INDEX)) {
            std::wstring s(loc);
            size_t p = s.find(L"/releases/tag/");
            if (p != std::wstring::npos) {
                outTag = s.substr(p + 14);
                size_t q = outTag.find_first_of(L"?#/");
                if (q != std::wstring::npos) outTag.resize(q);
                ok = !outTag.empty();
            }
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok;
}

static bool HttpDownloadFileWithProgress(const std::wstring &url, const std::wstring &dstPath,
                                         HWND notifyWnd, DWORD timeoutMs = 15000) {
    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[1536] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = ARRAYSIZE(host);
    uc.lpszUrlPath  = path; uc.dwUrlPathLength  = ARRAYSIZE(path);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) return false;

    HINTERNET hSess = OpenFlyHttpSession();
    if (!hSess) return false;
    WinHttpSetTimeouts(hSess, static_cast<int>(timeoutMs), static_cast<int>(timeoutMs),
                       static_cast<int>(timeoutMs), static_cast<int>(timeoutMs));

    HINTERNET hConn = WinHttpConnect(hSess, host, uc.nPort, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return false; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return false; }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    bool ok = false;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
        if (status >= 200 && status < 300) {
            wchar_t clBuf[64] = {};
            DWORD clCb = sizeof(clBuf);
            uint64_t totalBytes = 0;
            if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                                    clBuf, &clCb, WINHTTP_NO_HEADER_INDEX)) {
                totalBytes = _wcstoui64(clBuf, nullptr, 10);
            }

            HANDLE hf = CreateFileW(dstPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hf != INVALID_HANDLE_VALUE) {
                std::vector<uint8_t> buf(32768);
                uint64_t doneBytes = 0;
                int lastPct = -1;
                DWORD avail = 0;
                bool writeErr = false;
                while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                    DWORD toRead = (avail < buf.size()) ? avail : static_cast<DWORD>(buf.size());
                    DWORD got = 0;
                    if (!WinHttpReadData(hReq, buf.data(), toRead, &got) || got == 0) break;
                    DWORD written = 0;
                    if (!WriteFile(hf, buf.data(), got, &written, nullptr) || written != got) { writeErr = true; break; }
                    doneBytes += got;
                    if (notifyWnd && IsWindow(notifyWnd)) {
                        int pct = (totalBytes > 0)
                                    ? static_cast<int>(std::min<uint64_t>(99, (doneBytes * 100ull) / totalBytes))
                                    : static_cast<int>(std::min<uint64_t>(95, doneBytes / 4096ull));
                        if (pct != lastPct) {
                            lastPct = pct;
                            PostMessageW(notifyWnd, WM_APP_UPDATE_PROGRESS, static_cast<WPARAM>(pct), 0);
                        }
                    }
                }
                CloseHandle(hf);
                if (!writeErr && doneBytes >= 64u * 1024u) {
                    // Verify ZIP magic bytes (PK\x03\x04)
                    HANDLE hChk = CreateFileW(dstPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (hChk != INVALID_HANDLE_VALUE) {
                        uint8_t sig[4] = {};
                        DWORD rd = 0;
                        ReadFile(hChk, sig, 4, &rd, nullptr);
                        CloseHandle(hChk);
                        ok = (rd == 4 && sig[0] == 'P' && sig[1] == 'K' && sig[2] == 3 && sig[3] == 4);
                    }
                }
                if (!ok) DeleteFileW(dstPath.c_str());
            }
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok;
}

struct CheckArgs {
    HWND targetWnd = nullptr;
    std::wstring currentVersion;
};

static DWORD WINAPI CheckUpdateThreadProc(LPVOID param) {
    auto *args = static_cast<CheckArgs *>(param);
    if (!args) return 0;

    auto *res = new UpdateCheckResult();
    std::string body;
    DWORD status = 0;

    // 1. Primary (100% China-direct, zero VPN): GitHub Pages version.json manifest
    std::wstring manifestUrl = L"https://lyf19961203-dev.github.io/FlyLook/version.json?t=" + std::to_wstring(GetTickCount64() / 60000ull);
    if (HttpGetText(manifestUrl, body, status, 6500)) {
        std::string verUtf8, dlUtf8;
        if (ExtractJsonStringField(body, "version", verUtf8)) {
            res->latestTag = Utf8ToWide(verUtf8);
            if (ExtractJsonStringField(body, "download_url", dlUtf8) && !dlUtf8.empty()) {
                res->downloadUrl = Utf8ToWide(dlUtf8);
            } else {
                res->downloadUrl = L"https://lyf19961203-dev.github.io/FlyLook/downloads/FlyLook-" +
                                   res->latestTag + L"-win64.zip";
            }
            res->ok = true;
            res->hasUpdate = (CompareSemVer(args->currentVersion, res->latestTag) < 0);
        }
    }

    // 2. Fallback: GitHub API
    if (!res->ok && HttpGetText(L"https://api.github.com/repos/lyf19961203-dev/FlyLook/releases/latest", body, status, 7000)) {
        std::string tagUtf8, dlUtf8;
        if (ExtractJsonStringField(body, "tag_name", tagUtf8)) {
            res->latestTag = Utf8ToWide(tagUtf8);
            res->downloadUrl = L"https://lyf19961203-dev.github.io/FlyLook/downloads/FlyLook-" +
                               res->latestTag + L"-win64.zip";
            res->ok = true;
            res->hasUpdate = (CompareSemVer(args->currentVersion, res->latestTag) < 0);
        }
    }

    // 3. Fallback: GitHub web redirect (no API rate limit)
    if (!res->ok) {
        std::wstring tag;
        if (FetchLatestTagViaRedirect(tag)) {
            res->latestTag = tag;
            res->downloadUrl = L"https://lyf19961203-dev.github.io/FlyLook/downloads/FlyLook-" +
                               tag + L"-win64.zip";
            res->ok = true;
            res->hasUpdate = (CompareSemVer(args->currentVersion, res->latestTag) < 0);
        } else {
            res->errMsg = L"网络请求超时，请检查网络连接后重试";
        }
    }

    HWND wnd = args->targetWnd;
    delete args;
    if (!wnd || !IsWindow(wnd) || !PostMessageW(wnd, WM_APP_UPDATE_CHECK_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
    }
    return 0;
}

static void StartCheckUpdateAsync(HWND targetWnd, const std::wstring &currentVersion) {
    auto *args = new CheckArgs();
    args->targetWnd = targetWnd;
    args->currentVersion = currentVersion;
    HANDLE ht = CreateThread(nullptr, 0, CheckUpdateThreadProc, args, 0, nullptr);
    if (ht) CloseHandle(ht);
    else delete args;
}

static void DeleteDirectoryRecursive(const std::wstring &dir) {
    WIN32_FIND_DATAW fd = {};
    HANDLE hf = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring sub = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) DeleteDirectoryRecursive(sub);
            else DeleteFileW(sub.c_str());
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    RemoveDirectoryW(dir.c_str());
}

struct ApplyArgs {
    HWND targetWnd = nullptr;
    std::wstring installDir;
    std::wstring newTag;
    std::wstring downloadUrl;
};

static DWORD WINAPI ApplyHotUpdateThreadProc(LPVOID param) {
    auto *args = static_cast<ApplyArgs *>(param);
    if (!args) return 0;

    auto *res = new UpdateApplyResult();
    res->newTag = args->newTag;

    std::wstring updDir   = args->installDir + L"\\update_stage";
    std::wstring zipPath  = updDir + L"\\FlyLook-update.zip";
    std::wstring extDir   = updDir + L"\\files";
    CreateDirectoryW(args->installDir.c_str(), nullptr);
    DeleteDirectoryRecursive(updDir);
    CreateDirectoryW(updDir.c_str(), nullptr);
    CreateDirectoryW(extDir.c_str(), nullptr);

    // 1. Download ZIP (China-direct GitHub Pages CDN first, China proxy second, GitHub Releases fallback)
    std::wstring ghDirect = L"https://github.com/lyf19961203-dev/FlyLook/releases/download/" +
                            args->newTag + L"/FlyLook-" + args->newTag + L"-win64.zip";
    std::vector<std::wstring> urls;
    auto pushUnique = [&](const std::wstring &u) {
        if (u.empty()) return;
        for (const auto &e : urls) if (e == u) return;
        urls.push_back(u);
    };
    pushUnique(args->downloadUrl);
    pushUnique(L"https://lyf19961203-dev.github.io/FlyLook/downloads/FlyLook-" + args->newTag + L"-win64.zip");
    pushUnique(L"https://lyf19961203-dev.github.io/FlyLook/downloads/FlyLook-latest-win64.zip");
    pushUnique(L"https://gh-proxy.com/" + ghDirect);
    pushUnique(ghDirect);

    bool dlOk = false;
    for (size_t i = 0; i < urls.size() && !dlOk; ++i) {
        dlOk = HttpDownloadFileWithProgress(urls[i], zipPath, args->targetWnd, 15000);
    }

    if (!dlOk) {
        res->errMsg = L"下载更新包失败，请检查网络或稍后重试";
    } else {
        if (args->targetWnd && IsWindow(args->targetWnd)) {
            PostMessageW(args->targetWnd, WM_APP_UPDATE_PROGRESS, 100, 1); // 1 = extracting & swapping
        }
        // 2. Extract ZIP via Windows built-in System32\tar.exe (< 50 ms, zero PowerShell delay!)
        wchar_t sysDir[MAX_PATH] = {};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        std::wstring tarCmd = L"\"" + std::wstring(sysDir) + L"\\tar.exe\" -xf \"" + zipPath + L"\" -C \"" + extDir + L"\"";
        STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> cmdBuf(tarCmd.begin(), tarCmd.end()); cmdBuf.push_back(L'\0');
        if (CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 15000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }

        std::wstring newExe = extDir + L"\\FlyLook.exe";
        std::wstring newDll = extDir + L"\\FlyLook.dll";
        if (GetFileAttributesW(newExe.c_str()) == INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(newDll.c_str()) == INVALID_FILE_ATTRIBUTES) {
            res->errMsg = L"更新包解压不完整，未找到新版核心文件";
        } else {
            // 3. Atomic zero-UAC NTFS hot-swap (rename locked DLL/EXE -> .old_<tick>, drop in new binaries!)
            FlyPreview::StopTrayDaemon();
            KillProcessesByName(L"dllhost.exe");
            Sleep(250);

            std::wstring dstDll = args->installDir + L"\\FlyLook.dll";
            std::wstring dstExe = args->installDir + L"\\FlyLook.exe";
            bool swapOk = CopyWithSafeReplace(newDll, dstDll) && CopyWithSafeReplace(newExe, dstExe);
            if (!swapOk) {
                res->errMsg = L"热替换文件失败，请关闭占用窗口后重试";
            } else {
                res->ok = true;
                res->newExePath = dstExe;
            }
        }
    }

    DeleteDirectoryRecursive(updDir);

    HWND wnd = args->targetWnd;
    delete args;
    if (!wnd || !IsWindow(wnd) || !PostMessageW(wnd, WM_APP_UPDATE_APPLY_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
    }
    return 0;
}

static void StartApplyHotUpdateAsync(HWND targetWnd, const std::wstring &installDir,
                                     const std::wstring &newTag, const std::wstring &downloadUrl) {
    auto *args = new ApplyArgs();
    args->targetWnd = targetWnd;
    args->installDir = installDir;
    args->newTag = newTag;
    args->downloadUrl = downloadUrl;
    HANDLE ht = CreateThread(nullptr, 0, ApplyHotUpdateThreadProc, args, 0, nullptr);
    if (ht) CloseHandle(ht);
    else delete args;
}

// ============================================================================
// On-Demand Standalone PDFium Engine Downloader (for stripped Windows 10 / LTSC)
// Downloads Apache-2.0 pdfium.dll (~3.8 MB ZIP) into %LocalAppData%\FlyLook\
// Zero UAC, zero OS modifications, survives all future FlyLook hot-updates!
// ============================================================================

struct PdfiumDlArgs {
    HWND notifyWnd = nullptr;
    UINT doneMsg = 0;
    std::wstring installDir;
    std::wstring exeDir;
};

static volatile LONG g_pdfiumDlBusy = 0;

static DWORD WINAPI DownloadPdfiumThreadProc(LPVOID param) {
    auto *args = static_cast<PdfiumDlArgs *>(param);
    if (!args) return 0;

    bool ok = false;
    wchar_t tmpRoot[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tmpRoot) > 0) {
        std::wstring workDir = std::wstring(tmpRoot) + L"FlyLookPdfium_" + std::to_wstring(GetTickCount64());
        std::wstring zipPath = workDir + L"\\pdfium-win64.zip";
        std::wstring extDir  = workDir + L"\\ext";
        CreateDirectoryW(workDir.c_str(), nullptr);
        CreateDirectoryW(extDir.c_str(), nullptr);

        const std::wstring urls[3] = {
            L"https://lyf19961203-dev.github.io/FlyLook/downloads/pdfium-win64.zip",
            L"https://gh-proxy.com/https://raw.githubusercontent.com/lyf19961203-dev/FlyLook/main/docs/downloads/pdfium-win64.zip",
            L"https://raw.githubusercontent.com/lyf19961203-dev/FlyLook/main/docs/downloads/pdfium-win64.zip"
        };
        bool dlOk = false;
        for (int i = 0; i < 3 && !dlOk; ++i) {
            dlOk = HttpDownloadFileWithProgress(urls[i], zipPath, nullptr, 35000);
        }

        if (dlOk) {
            wchar_t sysDir[MAX_PATH] = {};
            GetSystemDirectoryW(sysDir, MAX_PATH);
            std::wstring tarCmd = L"\"" + std::wstring(sysDir) + L"\\tar.exe\" -xf \"" + zipPath + L"\" -C \"" + extDir + L"\"";
            STARTUPINFOW si = {}; si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};
            std::vector<wchar_t> cmdBuf(tarCmd.begin(), tarCmd.end()); cmdBuf.push_back(L'\0');
            if (CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, 20000);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }

            std::wstring srcDll = extDir + L"\\pdfium.dll";
            if (GetFileAttributesW(srcDll.c_str()) != INVALID_FILE_ATTRIBUTES) {
                CreateDirectoryW(args->installDir.c_str(), nullptr);
                std::wstring dst1 = args->installDir + L"\\pdfium.dll";
                bool c1 = CopyWithSafeReplace(srcDll, dst1);
                bool c2 = false;
                if (!args->exeDir.empty() && _wcsicmp(args->exeDir.c_str(), args->installDir.c_str()) != 0) {
                    c2 = CopyWithSafeReplace(srcDll, args->exeDir + L"\\pdfium.dll");
                }
                ok = (c1 || c2);
            }
        }
        DeleteDirectoryRecursive(workDir);
    }

    HWND wnd = args->notifyWnd;
    UINT msg = args->doneMsg;
    delete args;
    InterlockedExchange(&g_pdfiumDlBusy, 0);
    if (wnd && IsWindow(wnd)) {
        PostMessageW(wnd, msg, ok ? 1 : 0, 0);
    }
    return 0;
}

static bool StartDownloadPdfiumAsync(HWND notifyWnd, UINT doneMsg,
                                     const std::wstring &installDir, const std::wstring &exeDir) {
    if (InterlockedCompareExchange(&g_pdfiumDlBusy, 1, 0) != 0) return false;
    auto *args = new PdfiumDlArgs();
    args->notifyWnd = notifyWnd;
    args->doneMsg = doneMsg;
    args->installDir = installDir;
    args->exeDir = exeDir;
    HANDLE ht = CreateThread(nullptr, 0, DownloadPdfiumThreadProc, args, 0, nullptr);
    if (ht) {
        CloseHandle(ht);
        return true;
    }
    delete args;
    InterlockedExchange(&g_pdfiumDlBusy, 0);
    return false;
}

} // namespace FlyUpdater
