#pragma once
#include <string>
#include <vector>

namespace Settings {
    struct PinnedTable {
        std::string dbPath;
        std::string table;
    };

    struct Data {
        int themeIndex = 0;
        float leftPanelWidth = 300.0f;
        int layoutPreset = 0;
        bool silentUpdates = true;
        std::vector<std::string> recentFiles;
        std::vector<PinnedTable> pinnedTables;
    };

    constexpr int kMaxRecentFiles = 10;

    Data& Get();
    void Load();
    void Save();

    bool IsPinned(const std::string& dbPath, const std::string& table);
    void TogglePinned(const std::string& dbPath, const std::string& table);
}
