#pragma once
#include <filesystem>

namespace ubc::FileTools {
    void EnsureExportButtonUnhiderPack(const std::filesystem::path& comMojangDir);
    bool SanitizeLevelDatAchievements(const std::filesystem::path& levelDatPath);
    void RunStartupStorageTasks();
}
