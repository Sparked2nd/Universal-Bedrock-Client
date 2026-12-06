#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace ubc {

struct PinnedButton {
    std::string id;
    std::string label;
    float x = 120.0f;
    float y = 240.0f;
    bool active = false;
};

struct ClientState {
    // Global & Auth/Guard State
    bool isHostOrLocalWorld = true;
    bool achievementGuardActive = true;
    bool sandboxMax = false;
    bool menuOpen = false;
    int activeTab = 0; // 0..8 (Tabs 1..9)
    char searchQuery[64] = {0};

    // Layer 2 HUD & Floating Controls
    bool topMiniPill = true;
    int topLeftWidgetMode = 1; // 0=Off, 1=Entity Radar, 2=2D Cave Minimap
    bool virtualL1R1 = false;
    float spyglassZoomFov = 20.0f;
    bool zooming = false;
    std::vector<PinnedButton> pinnedButtons;

    // Tab 1: Player & Combat
    bool autoTotem = false;
    bool autoArmor = false;
    bool autoEatCure = false;
    bool autoMlg = false;
    bool maceAutoSmash = false;
    bool smartEffectRebuff = false;
    bool strawBedRecon = false;
    bool hitboxShieldBreaker = false;
    bool killAura = false;
    float killAuraRange = 3.8f;
    bool fastBreak = false;
    float extendedReach = 3.0f;

    // Tab 2: Movement
    bool smartElytraGlide = false;
    bool brittleIceGuard = false;
    bool scaffold = false;
    bool stepUp = false;
    bool survivalFlight = false;
    float flySpeedH = 1.0f;
    float flySpeedV = 1.0f;
    bool noClip = false;
    bool speedJumpBoost = false;
    float speedMultiplier = 1.0f;
    bool fovLock = true;
    bool noFallWaterWalk = false;

    // Tab 3: Items & Enchants
    bool signAnvilGradient = false;
    int enchantLevelTarget = 255;

    // Tab 4: Inventory & Auto
    bool autoTool = false;
    bool autoRefillHotbarLock = false;
    bool offhandPresetsAutoTorch = false;
    int offhandPresetIndex = 0;
    bool shulkerBundlePeek = false;
    bool chestItemFinder = false;
    char chestSearchItem[64] = {0};
    bool chestQuickStack = false;
    bool bulkCraftCrafterLock = false;
    bool mendingRepairStation = false;
    bool villagerTradeSniper = false;
    int targetMaxEmeralds = 14;
    bool autoFisherReplant = false;

    // Tab 5: Build & Schematics
    bool buildCaptureWireframe = false;
    bool holographicSchematic = false;
    int schematicLayer = -1;
    bool guidedEasyPlace = false;
    bool survivalAutoPrinter = false;
    bool snapLockPlacement = false;
    bool autoMineWrongBlocks = false;
    bool creativeFastPrinter = false;

    // Tab 6: Visuals & X-Ray
    bool liveXray = false;
    bool customBlockEsp = false;
    bool abandonedCampLootEsp = false;
    bool deepFreezeHazardEsp = false;
    bool entityRadarEsp = false;
    bool caveBiomeMinimap = false;
    bool numericDurabilityHud = false;
    bool proximityAlarm = false;
    float proximityRadius = 32.0f;
    bool fullbright = false;
    float vibrantVisualsScale = 1.0f;
    bool chunkBorders = false;

    // Tab 7: Tech & Farms
    bool wailaInspector = false;
    bool lightLevelOverlay = false;
    bool despawnSphereOverlay = false;
    bool slimeChunkOverlay = false;
    bool redstoneHopperOverlay = false;
    bool sulfurCubeTracker = false;
    bool freeCam = false;
    float tickSpeedMultiplier = 1.0f;

    // Tab 8: World & Nav
    bool waypointsBeacons = false;
    bool netherPortalSync = false;
    bool deathPointVault = false;
    bool veinMiner = false;
    bool treeCapitator = false;
    bool rapidBuild = false;
    int weatherLockMode = 0;

    // Tab 9: Auto Bot (AFK)
    bool autoMiner = false;
    bool autoGoto = false;
    float gotoTarget[3] = {0.0f, 64.0f, 0.0f};
    bool deathVaultRecovery = false;
    bool autoStripMine = false;
    int stripMineY = -58;
    bool autoFarmPatrol = false;
    bool autoPenPatrol = false;
    bool botSafetyGuards = true;
};

inline ClientState& State() {
    static ClientState instance;
    return instance;
}

} // namespace ubc
