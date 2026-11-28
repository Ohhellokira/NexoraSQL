#pragma once
#include <string>
#include <vector>

namespace Settings {
    struct Data {
        int themeIndex = 0;
        float leftPanelWidth = 300.0f;
        int layoutPreset = 0;
        std::vector<std::string> recentFiles;
    };

    constexpr int kMaxRecentFiles = 10;

    Data& Get();
    void Load();
    void Save();
}
