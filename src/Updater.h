#pragma once
#include <string>

namespace Updater {
    struct UpdateInfo {
        bool available = false;
        std::string latestVersion;
        std::string downloadUrl;
        std::string assetName;
    };

    void CheckForUpdateAsync();
    bool Checked();
    const UpdateInfo& Result();

    bool DownloadAndApply(const UpdateInfo& info, std::string& outError);
}
