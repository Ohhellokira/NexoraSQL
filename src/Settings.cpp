#include "Settings.h"
#include <filesystem>
#include <fstream>
#include <string>
#include <cstdlib>

namespace fs = std::filesystem;

namespace {
    Settings::Data g_data;

    fs::path ConfigDir() {
#ifdef _WIN32
        const char* appData = std::getenv("APPDATA");
        fs::path base = appData ? fs::path(appData) : fs::current_path();
#else
        const char* xdg = std::getenv("XDG_CONFIG_HOME");
        fs::path base;
        if (xdg && *xdg) {
            base = fs::path(xdg);
        } else {
            const char* home = std::getenv("HOME");
            base = (home ? fs::path(home) : fs::current_path()) / ".config";
        }
#endif
        return base / "nexorasql";
    }

    std::string ConfigPath() {
        std::error_code ec;
        fs::path dir = ConfigDir();
        fs::create_directories(dir, ec);
        return (dir / "settings.cfg").string();
    }
}

Settings::Data& Settings::Get() { return g_data; }

void Settings::Load() {
    std::ifstream in(ConfigPath());
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "themeIndex") g_data.themeIndex = std::atoi(val.c_str());
        else if (key == "leftPanelWidth") g_data.leftPanelWidth = (float)std::atof(val.c_str());
        else if (key == "layoutPreset") g_data.layoutPreset = std::atoi(val.c_str());
        else if (key == "recentFile") g_data.recentFiles.push_back(val);
    }
}

void Settings::Save() {
    std::ofstream out(ConfigPath(), std::ios::trunc);
    if (!out) return;
    out << "themeIndex=" << g_data.themeIndex << "\n";
    out << "leftPanelWidth=" << g_data.leftPanelWidth << "\n";
    out << "layoutPreset=" << g_data.layoutPreset << "\n";
    for (auto& path : g_data.recentFiles)
        out << "recentFile=" << path << "\n";
}
