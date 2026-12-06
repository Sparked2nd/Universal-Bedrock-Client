#include "core/FileTools.h"
#include <fstream>
#include <vector>
#include <string>
#include <cstring>

namespace fs = std::filesystem;

namespace ubc::FileTools {

void EnsureExportButtonUnhiderPack(const fs::path& comMojangDir) {
    std::error_code ec;
    fs::path packDir = comMojangDir / "resource_packs" / "UBC_ExportUnhider";
    fs::create_directories(packDir / "ui" / "settings_sections", ec);
    if (ec) return;

    std::ofstream manifest(packDir / "manifest.json");
    manifest << R"({
  "format_version": 2,
  "header": {
    "name": "UBC Export World Unhider",
    "description": "Unlocks the Export World button in World Settings",
    "uuid": "9c4a1e10-7b2d-4f88-a112-001122334455",
    "version": [1, 0, 0],
    "min_engine_version": [1, 21, 80]
  },
  "modules": [{
    "type": "resources",
    "uuid": "9c4a1e10-7b2d-4f88-a112-001122334456",
    "version": [1, 0, 0]
  }]
})";

    std::ofstream uiDefs(packDir / "ui" / "_ui_defs.json");
    uiDefs << R"({ "ui_defs": ["ui/settings_sections/world_section.json"] })";

    std::ofstream worldSection(packDir / "ui" / "settings_sections" / "world_section.json");
    worldSection << R"({
  "namespace": "world_section",
  "game_section": {
    "modifications": [{
      "array_name": "controls",
      "operation": "insert_back",
      "value": [{
        "export_world_button@settings_common.action_button": {
          "$pressed_button_name": "button.menu_export_world",
          "$button_text": "Export World (.mcworld)",
          "ignored": false
        }
      }]
    }]
  }
})";
}

bool SanitizeLevelDatAchievements(const fs::path& levelDatPath) {
    std::error_code ec;
    if (!fs::exists(levelDatPath, ec)) return false;

    std::ifstream in(levelDatPath, std::ios::binary);
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(in)), {});
    in.close();
    if (buf.size() < 16) return false;

    const std::vector<std::string> protectedTags = {
        "cheatsEnabled",
        "commandsEnabled",
        "hasBeenLoadedInCreative"
    };

    bool modified = false;
    for (const auto& tag : protectedTags) {
        for (size_t i = 3; i + tag.size() + 1 < buf.size(); ++i) {
            if (buf[i - 3] == 0x01 &&
                buf[i - 2] == 0x00 &&
                buf[i - 1] == static_cast<uint8_t>(tag.size()) &&
                std::memcmp(&buf[i], tag.data(), tag.size()) == 0) {
                size_t valIdx = i + tag.size();
                if (buf[valIdx] != 0x00) {
                    buf[valIdx] = 0x00;
                    modified = true;
                }
            }
        }
    }

    if (modified) {
        std::ofstream out(levelDatPath, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(buf.data()), buf.size());
    }
    return modified;
}

void RunStartupStorageTasks() {
    std::error_code ec;
    fs::path mojangRoot = "/storage/emulated/0/Android/data/com.mojang.minecraftpe/files/games/com.mojang";
    if (!fs::exists(mojangRoot, ec)) return;

    EnsureExportButtonUnhiderPack(mojangRoot);

    fs::path worldsDir = mojangRoot / "minecraftWorlds";
    if (fs::exists(worldsDir, ec)) {
        for (const auto& entry : fs::directory_iterator(worldsDir, ec)) {
            if (entry.is_directory(ec)) {
                SanitizeLevelDatAchievements(entry.path() / "level.dat");
            }
        }
    }
}

} // namespace ubc::FileTools
