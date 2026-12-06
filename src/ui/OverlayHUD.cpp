#include "ui/OverlayHUD.h"
#include "mod/ClientState.h"
#include "core/VersionAdapter.h"

#include "imgui.h"
#include "imgui_impl_opengl3.h"

#include <GLES3/gl3.h>
#include <android/input.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cmath>
#include <string>

namespace ubc::OverlayHUD {

namespace {
bool s_imguiReady = false;
float s_screenW = 1600.0f;
float s_screenH = 720.0f;

float s_mBtnX = 88.0f;
float s_mBtnY = 180.0f;
bool s_draggingM = false;
float s_dragOffsetX = 0.0f;
float s_dragOffsetY = 0.0f;
std::chrono::steady_clock::time_point s_mPressStart;
std::chrono::steady_clock::time_point s_lastMTap;
bool s_radialWheelOpen = false;
int s_draggingPinIdx = -1;

bool MatchesSearch(const char* label, const char* query) {
    if (!query || query[0] == '\0') return true;
    std::string hay(label);
    std::string needle(query);
    std::transform(hay.begin(), hay.end(), hay.begin(), ::tolower);
    std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
    return hay.find(needle) != std::string::npos;
}

void ToggleOrCreatePin(const char* id, const char* shortLabel, bool* targetFlag) {
    auto& pins = State().pinnedButtons;
    for (size_t i = 0; i < pins.size(); ++i) {
        if (pins[i].id == id) {
            pins.erase(pins.begin() + i);
            return;
        }
    }
    PinnedButton btn;
    btn.id = id;
    btn.label = shortLabel;
    btn.x = s_screenW * 0.5f + (pins.size() * 75.0f) - 100.0f;
    btn.y = s_screenH - 130.0f;
    btn.active = targetFlag ? *targetFlag : false;
    pins.push_back(btn);
}

bool* ResolvePinTarget(const std::string& id) {
    auto& s = State();
    if (id == "FLY") return &s.survivalFlight;
    if (id == "XRAY") return &s.liveXray;
    if (id == "PRINT") return &s.survivalAutoPrinter;
    if (id == "BOT") return &s.autoMiner;
    if (id == "MLG") return &s.autoMlg;
    if (id == "BED") return &s.strawBedRecon;
    if (id == "KA") return &s.killAura;
    if (id == "TOTEM") return &s.autoTotem;
    if (id == "SCAFF") return &s.scaffold;
    if (id == "CLIP") return &s.noClip;
    if (id == "TOOL") return &s.autoTool;
    if (id == "VEIN") return &s.veinMiner;
    if (id == "CAM") return &s.freeCam;
    return nullptr;
}

template <typename DrawSettingsFn>
void RenderModuleCard(const char* id, const char* pinCode, const char* title, bool* flag, bool hostOnly, DrawSettingsFn drawSettings) {
    auto& st = State();
    if (!MatchesSearch(title, st.searchQuery)) return;

    bool locked = hostOnly && !st.isHostOrLocalWorld;
    ImGui::PushID(id);
    ImGui::BeginChild("Card", ImVec2(0, 0), ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY);

    if (locked) ImGui::BeginDisabled();
    ImGui::Checkbox(title, flag);
    if (locked) {
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "[Host]");
    }

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 68.0f);
    if (ImGui::SmallButton("+Pin")) {
        ToggleOrCreatePin(id, pinCode, flag);
    }

    if (ImGui::TreeNode("Settings [v]")) {
        drawSettings();
        ImGui::TreePop();
    }

    ImGui::EndChild();
    ImGui::PopID();
}

void ApplyNeonStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 10.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.ItemSpacing = ImVec2(8, 8);
    style.FramePadding = ImVec2(8, 6);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]      = ImVec4(0.06f, 0.08f, 0.12f, 0.92f);
    colors[ImGuiCol_ChildBg]       = ImVec4(0.10f, 0.13f, 0.19f, 0.90f);
    colors[ImGuiCol_Border]        = ImVec4(0.00f, 0.85f, 0.75f, 0.45f);
    colors[ImGuiCol_FrameBg]       = ImVec4(0.15f, 0.19f, 0.27f, 1.00f);
    colors[ImGuiCol_CheckMark]     = ImVec4(0.00f, 0.95f, 0.80f, 1.00f);
    colors[ImGuiCol_SliderGrab]    = ImVec4(0.00f, 0.85f, 0.75f, 1.00f);
    colors[ImGuiCol_Button]        = ImVec4(0.14f, 0.22f, 0.32f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.00f, 0.70f, 0.65f, 1.00f);
    colors[ImGuiCol_Header]        = ImVec4(0.12f, 0.24f, 0.34f, 1.00f);
}

void DrawTopCenterPill() {
    auto& st = State();
    if (!st.topMiniPill) return;
    auto& tel = VersionAdapter::Telemetry();

    ImGui::SetNextWindowPos(ImVec2(s_screenW * 0.5f, 14.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##TopMiniPill", nullptr, flags)) {
        ImGui::TextColored(ImVec4(0.0f, 0.95f, 0.8f, 1.0f), "XYZ: %.0f, %.0f, %.0f", tel.posX, tel.posY, tel.posZ);
        ImGui::SameLine();
        ImGui::Text("| FPS: %.0f | CPS: %d", tel.currentFps, tel.currentCps);
        if (st.numericDurabilityHud) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "| Totems:%d Rkt:%d", tel.totemsCount, tel.rocketsCount);
        }
        if (st.wailaInspector) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.5f, 0.9f, 1.0f, 1.0f), "| [%s | %s]", tel.lookingAtName.c_str(), tel.bestToolName.c_str());
        }
    }
    ImGui::End();
}

void DrawTopLeftRadarOrMinimap() {
    auto& st = State();
    if (st.topLeftWidgetMode == 0 && !st.entityRadarEsp && !st.caveBiomeMinimap) return;

    ImGui::SetNextWindowPos(ImVec2(64.0f, 14.0f), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(145.0f, 145.0f), ImGuiCond_Once);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##RadarMinimap", nullptr, flags)) {
        bool isMinimap = (st.topLeftWidgetMode == 2 || st.caveBiomeMinimap);
        ImGui::TextColored(ImVec4(0.0f, 0.95f, 0.8f, 1.0f), isMinimap ? "2D CAVE MAP" : "ENTITY RADAR");
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImVec2 sz = ImGui::GetContentRegionAvail();
        ImVec2 center(p.x + sz.x * 0.5f, p.y + sz.y * 0.5f);
        float r = std::min(sz.x, sz.y) * 0.45f;

        if (isMinimap) {
            dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(18, 28, 36, 220), 6.0f);
            dl->AddRect(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(0, 220, 190, 180), 6.0f);
        } else {
            dl->AddCircleFilled(center, r, IM_COL32(14, 24, 32, 220));
            dl->AddCircle(center, r, IM_COL32(0, 220, 190, 180), 32, 1.5f);
            dl->AddCircle(center, r * 0.5f, IM_COL32(0, 220, 190, 80), 24, 1.0f);
        }
        dl->AddCircleFilled(center, 4.0f, IM_COL32(255, 255, 255, 255));
    }
    ImGui::End();
}

void DrawFloatingMButtonAndRadial() {
    auto& st = State();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 center(s_mBtnX, s_mBtnY);
    float radius = 28.0f;

    ImU32 ringCol = st.menuOpen ? IM_COL32(0, 255, 195, 255) : IM_COL32(0, 195, 255, 220);
    dl->AddCircleFilled(center, radius, IM_COL32(12, 16, 24, 230));
    dl->AddCircle(center, radius, ringCol, 32, 3.0f);
    dl->AddText(ImVec2(center.x - 7.0f, center.y - 9.0f), IM_COL32(255, 255, 255, 255), "M");

    if (st.zooming) {
        dl->AddText(ImVec2(center.x - 24.0f, center.y + radius + 4.0f), IM_COL32(0, 255, 200, 255), "ZOOM");
    }

    if (s_radialWheelOpen) {
        ImGui::SetNextWindowPos(ImVec2(center.x + 42.0f, center.y - 70.0f), ImGuiCond_Always);
        if (ImGui::Begin("##RadialQuick", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::TextColored(ImVec4(0.0f, 0.95f, 0.8f, 1.0f), "QUICK WHEEL");
            if (ImGui::Button("Toggle X-Ray")) { st.liveXray = !st.liveXray; s_radialWheelOpen = false; }
            if (ImGui::Button("Auto-Totem")) { st.autoTotem = !st.autoTotem; s_radialWheelOpen = false; }
            if (ImGui::Button("Elytra Glide")) { st.smartElytraGlide = !st.smartElytraGlide; s_radialWheelOpen = false; }
            if (ImGui::Button("Straw Bed Sleep")) { st.strawBedRecon = !st.strawBedRecon; s_radialWheelOpen = false; }
        }
        ImGui::End();
    }
}

void DrawPinnedButtonsAndTriggers() {
    auto& st = State();
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    for (size_t i = 0; i < st.pinnedButtons.size(); ++i) {
        auto& btn = st.pinnedButtons[i];
        bool* target = ResolvePinTarget(btn.id);
        if (target) btn.active = *target;

        ImVec2 pMin(btn.x - 32.0f, btn.y - 18.0f);
        ImVec2 pMax(btn.x + 32.0f, btn.y + 18.0f);
        ImU32 bg = btn.active ? IM_COL32(0, 210, 170, 225) : IM_COL32(18, 22, 32, 200);
        ImU32 border = btn.active ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 200, 180, 170);

        dl->AddRectFilled(pMin, pMax, bg, 8.0f);
        dl->AddRect(pMin, pMax, border, 8.0f, 0, 2.0f);
        dl->AddText(ImVec2(btn.x - 20.0f, btn.y - 8.0f), IM_COL32(255, 255, 255, 255), btn.label.c_str());
    }

    if (st.virtualL1R1) {
        dl->AddRectFilled(ImVec2(70, 16), ImVec2(140, 52), IM_COL32(20, 28, 40, 200), 8.0f);
        dl->AddRect(ImVec2(70, 16), ImVec2(140, 52), IM_COL32(0, 220, 200, 220), 8.0f);
        dl->AddText(ImVec2(96, 26), IM_COL32(255, 255, 255, 255), "L1");

        dl->AddRectFilled(ImVec2(s_screenW - 140, 16), ImVec2(s_screenW - 70, 52), IM_COL32(20, 28, 40, 200), 8.0f);
        dl->AddRect(ImVec2(s_screenW - 140, 16), ImVec2(s_screenW - 70, 52), IM_COL32(0, 220, 200, 220), 8.0f);
        dl->AddText(ImVec2(s_screenW - 114, 26), IM_COL32(255, 255, 255, 255), "R1");
    }
}

void DrawSidebarMenu() {
    auto& st = State();
    if (!st.menuOpen) return;

    float sidebarW = std::max(360.0f, s_screenW * 0.42f);
    ImGui::SetNextWindowPos(ImVec2(s_screenW - sidebarW - 12.0f, 12.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(sidebarW, s_screenH - 24.0f), ImGuiCond_Always);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("##UBCSidebar", nullptr, flags)) {
        ImGui::End();
        return;
    }

    ImGui::TextColored(ImVec4(0.15f, 1.0f, 0.45f, 1.0f), "[Achievements: Protected]");
    ImGui::SameLine();
    if (ImGui::Checkbox("SANDBOX MAX", &st.sandboxMax) && st.sandboxMax) {
        st.enchantLevelTarget = 32767;
    }
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 28.0f);
    if (ImGui::Button("X")) st.menuOpen = false;

    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##SearchModules", "Search all 74 modules...", st.searchQuery, sizeof(st.searchQuery));

    const char* tabNames[9] = {
        "1.Combat", "2.Move", "3.Items",
        "4.Inv", "5.Build", "6.Visuals",
        "7.Tech", "8.World", "9.Bot"
    };

    for (int i = 0; i < 9; ++i) {
        if (i > 0 && (i % 5 != 0)) ImGui::SameLine();
        bool selected = (st.activeTab == i);
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.72f, 0.65f, 1.0f));
        if (ImGui::SmallButton(tabNames[i])) st.activeTab = i;
        if (selected) ImGui::PopStyleColor();
    }
    ImGui::Separator();

    ImGui::BeginChild("##ModuleScroll", ImVec2(0, 0), false);

    if (st.activeTab == 0) {
        RenderModuleCard("TOTEM", "TOTEM", "Auto-Totem", &st.autoTotem, false, [&]() { ImGui::Text("Auto-equips Totem to off-hand on pop/low HP."); });
        RenderModuleCard("ARMOR", "ARMOR", "Auto-Armor", &st.autoArmor, false, [&]() { ImGui::Text("Equips highest protection pieces automatically."); });
        RenderModuleCard("EATCURE", "EAT", "Auto-Eat & Auto-Cure", &st.autoEatCure, false, [&]() { ImGui::Text("Eats food & drinks Milk/Honey for Poison/Freezing."); });
        RenderModuleCard("MLG", "MLG", "1-Tap Auto-MLG Water/Snow Clutch", &st.autoMlg, false, [&]() { ImGui::Text("Center-snaps Water/Powder Snow/Hay before impact."); });
        RenderModuleCard("MACE", "MACE", "Wind Burst Mace Auto-Smash", &st.maceAutoSmash, false, [&]() { ImGui::Text("Swaps to Mace on lethal fall (ignores Boats/Minecarts)."); });
        RenderModuleCard("REBUFF", "BUFF", "Smart Effect Timer & Auto-Rebuff", &st.smartEffectRebuff, false, [&]() { ImGui::Text("Re-drinks Fire Res / Night Vision under 10s."); });
        RenderModuleCard("BED", "BED", "Straw Bed Recon Auto-Sleep", &st.strawBedRecon, false, [&]() { ImGui::Text("Places 26.60 Straw Bed at dusk & picks back up."); });
        RenderModuleCard("SHIELD", "AXE", "Hitbox Visualizer & Shield-Breaker", &st.hitboxShieldBreaker, false, [&]() { ImGui::Text("3D hitboxes + Axe swap to disable shields."); });
        RenderModuleCard("KA", "KA", "KillAura (Hostile Filter)", &st.killAura, false, [&]() { ImGui::SliderFloat("Range", &st.killAuraRange, 2.5f, 6.0f); });
        RenderModuleCard("FBREAK", "MINE", "Fast-Break", &st.fastBreak, false, [&]() { ImGui::Text("Reduces block-breaking cooldown delay."); });
        RenderModuleCard("REACH", "REACH", "Extended Reach", &st.extendedReach, true, [&]() { ImGui::SliderFloat("Blocks", &st.extendedReach, 3.0f, 12.0f); });
    } else if (st.activeTab == 1) {
        RenderModuleCard("ELYTRA", "GLIDE", "Smart Elytra Glide & Auto-Chestplate", &st.smartElytraGlide, false, [&]() { ImGui::Text("Holds 40-deg angle & swaps Chestplate on land."); });
        RenderModuleCard("ICEGRD", "ICE", "Brittle Ice & Crevasse Floor Guard", &st.brittleIceGuard, false, [&]() { ImGui::Text("Warns on 26.70 Brittle Ice & equips Silk Touch."); });
        RenderModuleCard("SCAFF", "SCAFF", "Scaffold / Auto-Bridge", &st.scaffold, false, [&]() { ImGui::Text("Places blocks beneath feet automatically."); });
        RenderModuleCard("STEP", "STEP", "Step-Up (1-Block Ledge)", &st.stepUp, false, [&]() { ImGui::Text("Walk up full blocks without jumping."); });
        RenderModuleCard("FLY", "FLY", "Survival Flight", &st.survivalFlight, true, [&]() {
            ImGui::SliderFloat("H-Speed", &st.flySpeedH, 0.5f, 5.0f);
            ImGui::SliderFloat("V-Speed", &st.flySpeedV, 0.5f, 5.0f);
        });
        RenderModuleCard("CLIP", "CLIP", "No-Clip / Phase", &st.noClip, true, [&]() { ImGui::Text("Fly cleanly through solid blocks."); });
        RenderModuleCard("SPEED", "SPD", "Speed & Jump Multipliers", &st.speedJumpBoost, true, [&]() {
            ImGui::SliderFloat("Multiplier", &st.speedMultiplier, 1.0f, 5.0f);
            ImGui::Checkbox("FOV Lock", &st.fovLock);
        });
        RenderModuleCard("NOFALL", "SAFE", "No-Fall & Water-Walk", &st.noFallWaterWalk, true, [&]() { ImGui::Text("Cancels fall damage & walks on liquids."); });
    } else if (st.activeTab == 2) {
        RenderModuleCard("GRAD", "RGB", "Sign, Anvil & Name Tag Gradient Formatter", &st.signAnvilGradient, false, [&]() { ImGui::Text("Adds Bedrock section-sign neon toolbar."); });
        bool dummy = false;
        RenderModuleCard("ENCH", "32K", "Enchants Editor (1 to 32,767)", &dummy, true, [&]() {
            ImGui::SliderInt("Target Level", &st.enchantLevelTarget, 1, st.sandboxMax ? 32767 : 255);
        });
    } else if (st.activeTab == 3) {
        RenderModuleCard("TOOL", "TOOL", "Auto-Tool (Silk/Fortune/Weapon)", &st.autoTool, false, [&]() { ImGui::Text("Auto-selects fastest valid tool."); });
        RenderModuleCard("REFILL", "LOCK", "Auto-Refill & Hotbar Lock", &st.autoRefillHotbarLock, false, [&]() { ImGui::Text("Refills hotbar stacks from inventory/Shulkers."); });
        RenderModuleCard("OFFH", "DUAL", "Off-Hand Dual-Wield Presets & Auto-Torch", &st.offhandPresetsAutoTorch, false, [&]() {
            ImGui::Combo("Preset", &st.offhandPresetIndex, "Builder\0Log Stripper\0Caving\0");
        });
        RenderModuleCard("SHULK", "PEEK", "Shulker Box & Bundle Grid Peek", &st.shulkerBundlePeek, false, [&]() { ImGui::Text("Preview container slots on highlight."); });
        RenderModuleCard("CHESTF", "FIND", "Chest & Storage Item Finder", &st.chestItemFinder, false, [&]() {
            ImGui::InputTextWithHint("##ChestFind", "Item name...", st.chestSearchItem, sizeof(st.chestSearchItem));
        });
        RenderModuleCard("QSTACK", "SORT", "1-Click Chest Quick-Stack & Restock", &st.chestQuickStack, false, [&]() { ImGui::Text("Deposit matching stacks in 1 tap."); });
        RenderModuleCard("BCRAFT", "CRAFT", "1-Tap Bulk Craft & Crafter Slot Lock", &st.bulkCraftCrafterLock, false, [&]() { ImGui::Text("Craft stacks of rockets/blocks instantly."); });
        RenderModuleCard("MEND", "MEND", "Mending XP Auto-Repair Station", &st.mendingRepairStation, false, [&]() { ImGui::Text("Rotates damaged Mending gear into hands."); });
        RenderModuleCard("TRADE", "SNIPE", "Villager Trade Sniper & Lock", &st.villagerTradeSniper, false, [&]() {
            ImGui::SliderInt("Max Emeralds", &st.targetMaxEmeralds, 1, 64);
        });
        RenderModuleCard("FISH", "AFK", "Auto-Fisher, Auto-Replant & Touch Macro", &st.autoFisherReplant, false, [&]() { ImGui::Text("Auto-reels fish & replants harvested crops."); });
    } else if (st.activeTab == 4) {
        RenderModuleCard("CAP", "CAP", "Build Capture & Schematic Saver", &st.buildCaptureWireframe, false, [&]() { ImGui::Text("Save Pos1-Pos2 as .mcstructure / .schem."); });
        RenderModuleCard("HOLO", "HOLO", "Holographic Schematics", &st.holographicSchematic, false, [&]() {
            ImGui::SliderInt("Layer (-1=All)", &st.schematicLayer, -1, 128);
        });
        RenderModuleCard("EASYPL", "EASY", "Survival Manual Guided Easy-Place", &st.guidedEasyPlace, false, [&]() { ImGui::Text("Picks block & locks facing on ghost look."); });
        RenderModuleCard("PRINT", "PRINT", "Survival Auto-Place Printer", &st.survivalAutoPrinter, false, [&]() { ImGui::Text("Places blueprint blocks within normal reach."); });
        RenderModuleCard("SNAPLK", "SNAP", "Snap-Lock Placement (Trapdoors/Pistons)", &st.snapLockPlacement, false, [&]() { ImGui::Text("Locks exact block-facing angles on touch."); });
        RenderModuleCard("MINWRG", "FIX", "Auto-Mine Wrong Blocks", &st.autoMineWrongBlocks, false, [&]() { ImGui::Text("Clears misplaced blocks in hologram."); });
        RenderModuleCard("CPRINT", "FAST", "Creative Infinite Auto-Place Printer", &st.creativeFastPrinter, true, [&]() { ImGui::Text("High-speed blueprint printing."); });
    } else if (st.activeTab == 5) {
        RenderModuleCard("XRAY", "XRAY", "Built-In Live 1-Click X-Ray", &st.liveXray, false, [&]() { ImGui::Text("Neon outlines for Diamonds, Debris, Sulfur, Chests."); });
        RenderModuleCard("BESP", "ESP", "Native 3D Wireframe Block ESP", &st.customBlockEsp, false, [&]() { ImGui::Text("Custom block ID wireframe highlighter."); });
        RenderModuleCard("CAMP", "LOOT", "Abandoned Camp & Buried Loot ESP", &st.abandonedCampLootEsp, false, [&]() { ImGui::Text("26.60 Abandoned Camps, Trial Chambers, Treasure."); });
        RenderModuleCard("DFREEZ", "HAZ", "Deep Freeze Hazard Highlighter", &st.deepFreezeHazardEsp, false, [&]() { ImGui::Text("Highlights Ice Crystals, Frostbite, Icicles."); });
        RenderModuleCard("EESP", "RADAR", "Entity & Mob Radar + 3D ESP", &st.entityRadarEsp, false, [&]() { ImGui::Text("Shows players, bosses, mobs & items."); });
        RenderModuleCard("MMAP", "MAP", "2D Top-Down Terrain & Cave Minimap", &st.caveBiomeMinimap, false, [&]() { ImGui::Text("Live surface, cave, Sulfur & Slime Chunk map."); });
        RenderModuleCard("DURHUD", "DUR", "Exact Numeric Durability & Supply Counter", &st.numericDurabilityHud, false, [&]() { ImGui::Text("Exact armor/tool numbers & <10% flash."); });
        RenderModuleCard("ALARM", "PING", "Proximity & Base Perimeter Alarm", &st.proximityAlarm, false, [&]() {
            ImGui::SliderFloat("Radius", &st.proximityRadius, 8.0f, 128.0f);
        });
        RenderModuleCard("FBRITE", "BRIGHT", "True Fullbright & Environment Tools", &st.fullbright, false, [&]() {
            ImGui::SliderFloat("Vibrant Scale", &st.vibrantVisualsScale, 0.0f, 1.5f);
            ImGui::Checkbox("Chunk Borders", &st.chunkBorders);
        });
    } else if (st.activeTab == 6) {
        RenderModuleCard("WAILA", "WAILA", "WAILA Block & Mob Inspector", &st.wailaInspector, false, [&]() { ImGui::Text("Displays block name, best tool & crop stage."); });
        RenderModuleCard("LIGHT", "LIGHT", "Spawn-Proof Light Level Overlay (0-7)", &st.lightLevelOverlay, false, [&]() { ImGui::Text("Shows 0 (spawnable) vs 1-7 (safe) numbers."); });
        RenderModuleCard("SPHERE", "FARM", "Mob Farm Despawn Sphere (24 / 128)", &st.despawnSphereOverlay, false, [&]() { ImGui::Text("Renders 24-block & 128-block wireframe spheres."); });
        RenderModuleCard("SLIME", "SLIME", "Slime Chunk Radar & Floor Grid", &st.slimeChunkOverlay, false, [&]() { ImGui::Text("Bedrock seed-independent Slime Chunk grid."); });
        RenderModuleCard("REDST", "WIRE", "Redstone Signal & Hopper Direction Overlay", &st.redstoneHopperOverlay, false, [&]() { ImGui::Text("0-15 power numbers & directional arrows."); });
        RenderModuleCard("SULFUR", "CUBE", "Sulfur Cube Archetype & Feeder Tracker", &st.sulfurCubeTracker, false, [&]() { ImGui::Text("Shows absorbed block badge above Sulfur Cubes."); });
        RenderModuleCard("CAM", "CAM", "FreeCam & Cinematic Path Recorder", &st.freeCam, false, [&]() { ImGui::Text("Detach camera while body stays safely parked."); });
        RenderModuleCard("TICK", "TICK", "Tick Speed Controller", &st.tickSpeedMultiplier, true, [&]() {
            ImGui::SliderFloat("Speed", &st.tickSpeedMultiplier, 0.0f, 10.0f);
        });
    } else if (st.activeTab == 7) {
        RenderModuleCard("WAYPT", "WAY", "Waypoints & Distance Beacons", &st.waypointsBeacons, false, [&]() { ImGui::Text("Save named beacons & Death-Points."); });
        RenderModuleCard("NETHER", "8:1", "Nether 8:1 Portal Sync", &st.netherPortalSync, false, [&]() { ImGui::Text("Auto-converts Overworld <-> Nether coords."); });
        RenderModuleCard("DEATH", "VAULT", "Death-Point Vault (5-Min Timer)", &st.deathPointVault, false, [&]() { ImGui::Text("Saves death XYZ with live despawn countdown."); });
        RenderModuleCard("VEIN", "VEIN", "VeinMiner", &st.veinMiner, false, [&]() { ImGui::Text("Breaks connected ore veins automatically."); });
        RenderModuleCard("TREE", "TREE", "TreeCapitator", &st.treeCapitator, false, [&]() { ImGui::Text("Fells entire trees by chopping base log."); });
        RenderModuleCard("RBUILD", "LINE", "Rapid Build", &st.rapidBuild, false, [&]() { ImGui::Text("Places straight lines & walls rapidly."); });
    } else if (st.activeTab == 8) {
        RenderModuleCard("BOT", "BOT", "AFK Target Block & Tree Auto-Miner", &st.autoMiner, false, [&]() { ImGui::Text("3D A* pathfinding miner for ores & trees."); });
        RenderModuleCard("GOTO", "GOTO", "Auto-Goto (Coordinates or Waypoint)", &st.autoGoto, false, [&]() {
            ImGui::InputFloat3("Target XYZ", st.gotoTarget);
        });
        RenderModuleCard("RECOV", "RECOV", "Death-Vault Auto-Recovery Route", &st.deathVaultRecovery, false, [&]() { ImGui::Text("Pathfinds to death items & re-equips gear."); });
        RenderModuleCard("STRIP", "STRIP", "Auto-Strip Mine (Y=-58 / Y=15)", &st.autoStripMine, false, [&]() {
            ImGui::SliderInt("Target Y", &st.stripMineY, -58, 32);
        });
        RenderModuleCard("FARMP", "CROP", "Auto-Harvest & Replant Farm Patrol", &st.autoFarmPatrol, false, [&]() { ImGui::Text("Patrols & replants mature crops."); });
        RenderModuleCard("PENP", "PEN", "Auto-Breed & Auto-Shear Pen Patrol", &st.autoPenPatrol, false, [&]() { ImGui::Text("Breeds livestock & shears sheep in pens."); });
        RenderModuleCard("GUARD", "SAFE", "AFK & Deep Freeze Safety Guards", &st.botSafetyGuards, false, [&]() { ImGui::Text("Avoids lava, gravel, Brittle Ice, Icicles & Sulfur."); });
    }

    ImGui::EndChild();
    ImGui::End();
}

} // namespace

void Init() {}

void RenderFrame(EGLDisplay dpy, EGLSurface surface) {
    EGLint w = 0, h = 0;
    eglQuerySurface(dpy, surface, EGL_WIDTH, &w);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &h);
    if (w <= 0 || h <= 0) return;

    s_screenW = static_cast<float>(w);
    s_screenH = static_cast<float>(h);

    if (!s_imguiReady) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        ApplyNeonStyle();
        ImGui_ImplOpenGL3_Init("#version 300 es");
        s_imguiReady = true;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(s_screenW, s_screenH);
    io.FontGlobalScale = std::clamp(s_screenH / 460.0f, 1.35f, 2.3f);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    DrawTopCenterPill();
    DrawTopLeftRadarOrMinimap();
    DrawPinnedButtonsAndTriggers();
    DrawFloatingMButtonAndRadial();
    DrawSidebarMenu();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool OnTouchEvent(int32_t action, float x, float y) {
    if (!s_imguiReady) return false;
    auto& st = State();
    auto now = std::chrono::steady_clock::now();

    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);

    float distM = std::hypot(x - s_mBtnX, y - s_mBtnY);

    if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        io.AddMouseButtonEvent(0, true);
        if (distM <= 34.0f) {
            s_draggingM = true;
            s_dragOffsetX = x - s_mBtnX;
            s_dragOffsetY = y - s_mBtnY;
            s_mPressStart = now;
            return true;
        }
        for (size_t i = 0; i < st.pinnedButtons.size(); ++i) {
            auto& btn = st.pinnedButtons[i];
            if (std::abs(x - btn.x) <= 36.0f && std::abs(y - btn.y) <= 22.0f) {
                s_draggingPinIdx = static_cast<int>(i);
                return true;
            }
        }
    } else if (action == AMOTION_EVENT_ACTION_MOVE) {
        if (s_draggingM) {
            s_mBtnX = std::clamp(x - s_dragOffsetX, 40.0f, s_screenW - 40.0f);
            s_mBtnY = std::clamp(y - s_dragOffsetY, 40.0f, s_screenH - 40.0f);
            if (std::chrono::duration<float>(now - s_mPressStart).count() > 0.35f) {
                st.zooming = true;
            }
            return true;
        }
        if (s_draggingPinIdx >= 0 && s_draggingPinIdx < static_cast<int>(st.pinnedButtons.size())) {
            st.pinnedButtons[s_draggingPinIdx].x = std::clamp(x, 40.0f, s_screenW - 40.0f);
            st.pinnedButtons[s_draggingPinIdx].y = std::clamp(y, 40.0f, s_screenH - 40.0f);
            return true;
        }
    } else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP) {
        io.AddMouseButtonEvent(0, false);
        if (s_draggingM) {
            float heldSec = std::chrono::duration<float>(now - s_mPressStart).count();
            s_draggingM = false;
            if (st.zooming) {
                st.zooming = false;
            } else if (heldSec < 0.28f) {
                float sinceLastTap = std::chrono::duration<float>(now - s_lastMTap).count();
                if (sinceLastTap < 0.32f) {
                    s_radialWheelOpen = !s_radialWheelOpen;
                } else {
                    st.menuOpen = !st.menuOpen;
                    s_radialWheelOpen = false;
                }
                s_lastMTap = now;
            }
            return true;
        }
        if (s_draggingPinIdx >= 0 && s_draggingPinIdx < static_cast<int>(st.pinnedButtons.size())) {
            auto& btn = st.pinnedButtons[s_draggingPinIdx];
            bool* target = ResolvePinTarget(btn.id);
            if (target) {
                *target = !(*target);
                btn.active = *target;
            }
            s_draggingPinIdx = -1;
            return true;
        }
    }

    return st.menuOpen || s_radialWheelOpen || io.WantCaptureMouse;
}

} // namespace ubc::OverlayHUD
