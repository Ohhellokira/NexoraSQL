#include "DesktopIntegration.h"
#include "../res/nexorasql_png_data.h"
#include <cstdio>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

void DesktopIntegration::Ensure() {
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    wchar_t appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData))) {
        std::wstring shortcutPath = std::wstring(appData) + L"\\Microsoft\\Windows\\Start Menu\\Programs\\NexoraSQL.lnk";
        if (!PathFileExistsW(shortcutPath.c_str()) && SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
            IShellLinkW* link = nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&link))) {
                link->SetPath(exePath);
                IPersistFile* file = nullptr;
                if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&file))) {
                    file->Save(shortcutPath.c_str(), TRUE);
                    file->Release();
                }
                link->Release();
            }
            CoUninitialize();
        }
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
#else
#include <unistd.h>
#include <sys/stat.h>
#include <cstdlib>

namespace {
    std::string CurrentExePath() {
        char buf[4096];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        return n > 0 ? std::string(buf, n) : "";
    }
}

void DesktopIntegration::Ensure() {
    std::string exe = CurrentExePath();
    const char* home = getenv("HOME");
    if (exe.empty() || !home) return;

    std::string shareDir = std::string(home) + "/.local/share";
    std::string iconDir = shareDir + "/icons";
    std::string desktopDir = shareDir + "/applications";
    mkdir(iconDir.c_str(), 0755);
    mkdir(desktopDir.c_str(), 0755);

    std::string iconPath = iconDir + "/nexorasql.png";
    FILE* iconFile = fopen(iconPath.c_str(), "wb");
    if (iconFile) {
        fwrite(kNexoraSqlPNG, 1, kNexoraSqlPNGSize, iconFile);
        fclose(iconFile);
    }

    std::string desired =
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=NexoraSQL\n"
        "Comment=SQLite database editor\n"
        "Exec=" + exe + "\n"
        "Icon=" + iconPath + "\n"
        "Categories=Development;Database;\n"
        "Terminal=false\n";

    std::string desktopPath = desktopDir + "/nexorasql.desktop";
    std::string current;
    if (FILE* f = fopen(desktopPath.c_str(), "rb")) {
        char buf[512];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) current.append(buf, n);
        fclose(f);
    }
    if (current != desired) {
        if (FILE* f = fopen(desktopPath.c_str(), "wb")) {
            fwrite(desired.data(), 1, desired.size(), f);
            fclose(f);
        }
    }
}
#endif
