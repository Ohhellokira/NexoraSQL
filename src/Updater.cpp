#include "Updater.h"
#include "Version.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
    std::atomic<bool> g_checked{false};
    std::mutex g_resultMutex;
    Updater::UpdateInfo g_result;

    bool FindJsonString(const std::string& json, const std::string& key, size_t fromPos,
                        std::string& out, size_t& afterPos) {
        size_t pos = json.find("\"" + key + "\"", fromPos);
        if (pos == std::string::npos) return false;
        pos = json.find(':', pos);
        if (pos == std::string::npos) return false;
        pos = json.find('"', pos);
        if (pos == std::string::npos) return false;
        size_t i = pos + 1;
        out.clear();
        while (i < json.size() && json[i] != '"') {
            if (json[i] == '\\' && i + 1 < json.size()) { out += json[i + 1]; i += 2; continue; }
            out += json[i];
            i++;
        }
        afterPos = i + 1;
        return true;
    }

    bool VersionLess(const std::string& a, const std::string& b) {
        auto parse = [](const std::string& v) {
            std::string s = (!v.empty() && (v[0] == 'v' || v[0] == 'V')) ? v.substr(1) : v;
            std::vector<int> parts;
            std::stringstream ss(s);
            std::string tok;
            while (std::getline(ss, tok, '.')) parts.push_back(atoi(tok.c_str()));
            while (parts.size() < 3) parts.push_back(0);
            return parts;
        };
        std::vector<int> pa = parse(a), pb = parse(b);
        for (size_t i = 0; i < 3; i++)
            if (pa[i] != pb[i]) return pa[i] < pb[i];
        return false;
    }

#ifdef _WIN32
    bool ParseUrl(const std::string& url, std::wstring& host, std::wstring& path, bool& https) {
        size_t schemeEnd = url.find("://");
        if (schemeEnd == std::string::npos) return false;
        https = url.compare(0, schemeEnd, "https") == 0;
        size_t hostStart = schemeEnd + 3;
        size_t pathStart = url.find('/', hostStart);
        std::string hostA = (pathStart == std::string::npos) ? url.substr(hostStart) : url.substr(hostStart, pathStart - hostStart);
        std::string pathA = (pathStart == std::string::npos) ? "/" : url.substr(pathStart);
        host.assign(hostA.begin(), hostA.end());
        path.assign(pathA.begin(), pathA.end());
        return true;
    }

    bool HttpGet(const std::string& url, const std::function<void(const char*, size_t)>& sink) {
        std::wstring host, path;
        bool https;
        if (!ParseUrl(url, host, path, https)) return false;

        HINTERNET hSession = WinHttpOpen(L"NexoraSQL-Updater/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) return false;
        HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(),
                                            https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
        HINTERNET hRequest = hConnect ? WinHttpOpenRequest(hConnect, L"GET", path.c_str(), nullptr,
                                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                            https ? WINHTTP_FLAG_SECURE : 0)
                                      : nullptr;
        bool ok = hRequest != nullptr;
        if (ok) WinHttpAddRequestHeaders(hRequest, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
        ok = ok && WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
                && WinHttpReceiveResponse(hRequest, nullptr);
        if (ok) {
            DWORD avail = 0;
            std::vector<char> buf;
            while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
                buf.resize(avail);
                DWORD read = 0;
                if (!WinHttpReadData(hRequest, buf.data(), avail, &read)) break;
                sink(buf.data(), read);
            }
        }
        if (hRequest) WinHttpCloseHandle(hRequest);
        if (hConnect) WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return ok;
    }
#else
    bool HttpGet(const std::string& url, const std::function<void(const char*, size_t)>& sink) {
        CURL* curl = curl_easy_init();
        if (!curl) return false;
        auto writeCb = +[](char* ptr, size_t size, size_t nmemb, void* userdata) -> size_t {
            auto* fn = (const std::function<void(const char*, size_t)>*)userdata;
            (*fn)(ptr, size * nmemb);
            return size * nmemb;
        };
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "NexoraSQL-Updater/1.0");
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
        CURLcode res = curl_easy_perform(curl);
        long code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
        curl_easy_cleanup(curl);
        return res == CURLE_OK && code == 200;
    }
#endif

    bool HttpGetString(const std::string& url, std::string& outBody) {
        return HttpGet(url, [&outBody](const char* data, size_t len) { outBody.append(data, len); });
    }

    bool HttpDownloadToFile(const std::string& url, const std::string& outPath) {
        FILE* f = fopen(outPath.c_str(), "wb");
        if (!f) return false;
        bool ok = HttpGet(url, [f](const char* data, size_t len) { fwrite(data, 1, len, f); });
        fclose(f);
        if (!ok) remove(outPath.c_str());
        return ok;
    }

#ifdef _WIN32
    std::string CurrentExePath() {
        wchar_t buf[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        int len = WideCharToMultiByte(CP_UTF8, 0, buf, (int)n, nullptr, 0, nullptr, nullptr);
        std::string out(len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, buf, (int)n, out.data(), len, nullptr, nullptr);
        return out;
    }
#else
    std::string CurrentExePath() {
        char buf[4096];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (n <= 0) return "";
        buf[n] = '\0';
        return buf;
    }
#endif
}

void Updater::CheckForUpdateAsync() {
    std::thread([]() {
        UpdateInfo info;
        std::string body;
        std::string url = std::string("https://api.github.com/repos/") + NEXORASQL_REPO + "/releases/latest";
        if (HttpGetString(url, body)) {
            std::string tag;
            size_t pos;
            if (FindJsonString(body, "tag_name", 0, tag, pos) && VersionLess(NEXORASQL_VERSION, tag)) {
#ifdef _WIN32
                const char* wantSubstr = "windows";
#else
                const char* wantSubstr = "linux";
#endif
                size_t searchPos = 0;
                std::string name, assetUrl;
                while (FindJsonString(body, "name", searchPos, name, pos)) {
                    searchPos = pos;
                    if (name.find(wantSubstr) != std::string::npos) {
                        size_t urlPos;
                        if (FindJsonString(body, "browser_download_url", pos, assetUrl, urlPos)) {
                            info.available = true;
                            info.latestVersion = (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) ? tag.substr(1) : tag;
                            info.downloadUrl = assetUrl;
                            info.assetName = name;
                        }
                        break;
                    }
                }
            }
        }
        {
            std::lock_guard<std::mutex> lock(g_resultMutex);
            g_result = info;
        }
        g_checked.store(true);
    }).detach();
}

bool Updater::Checked() { return g_checked.load(); }

const Updater::UpdateInfo& Updater::Result() {
    std::lock_guard<std::mutex> lock(g_resultMutex);
    return g_result;
}

bool Updater::DownloadAndApply(const UpdateInfo& info, std::string& outError) {
    std::string exePath = CurrentExePath();
    if (exePath.empty()) { outError = "Couldn't locate the running executable"; return false; }

    std::string newPath = exePath + ".new";
    if (!HttpDownloadToFile(info.downloadUrl, newPath)) {
        outError = "Download failed";
        return false;
    }

#ifdef _WIN32
    std::string oldPath = exePath + ".old";
    remove(oldPath.c_str());
    if (rename(exePath.c_str(), oldPath.c_str()) != 0) {
        outError = "Couldn't move the running executable aside";
        remove(newPath.c_str());
        return false;
    }
    if (rename(newPath.c_str(), exePath.c_str()) != 0) {
        rename(oldPath.c_str(), exePath.c_str());
        outError = "Couldn't install the new executable";
        return false;
    }
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessA(exePath.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    exit(0);
#else
    chmod(newPath.c_str(), 0755);
    if (rename(newPath.c_str(), exePath.c_str()) != 0) {
        outError = "Couldn't install the new executable";
        remove(newPath.c_str());
        return false;
    }
    execl(exePath.c_str(), exePath.c_str(), (char*)nullptr);
    outError = "Updated, but couldn't relaunch automatically";
    return false;
#endif
}
