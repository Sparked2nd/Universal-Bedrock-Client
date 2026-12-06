#pragma once
#include <cstdint>
#include <string>

namespace ubc::VersionAdapter {

struct GameTelemetry {
    float posX = 0.0f;
    float posY = 64.0f;
    float posZ = 0.0f;
    float currentFps = 60.0f;
    int currentCps = 0;
    int totemsCount = 0;
    int rocketsCount = 0;
    int pearlsCount = 0;
    std::string lookingAtName = "Grass Block";
    std::string bestToolName = "Shovel";
    std::string detectedMcVersion = "1.21.80+ / 26.x";
};

void Init();
GameTelemetry& Telemetry();
void RecordTapForCps();
uintptr_t GetMinecraftBase();

} // namespace ubc::VersionAdapter
