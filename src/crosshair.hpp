// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include "vehicle_hud_state.hpp"
#include <array>
#include <vector>
#include <optional>
namespace bf {
enum class CrosshairType : uint32_t { None=0, Icon=1, Crosshair=2, Unknown=3 };
struct CrosshairQuad {
    // Original vertex order is preserved, including reversed right/top arms.
    float x0=0,y0=0,x1=0,y1=0;
    std::array<float,4> rgba{};
};
struct CrosshairState {
    CrosshairType type=CrosshairType::None;
    bool shown=true,periscope=false,centerPoint=true;
    int scopeIndex=0;
    float radius=0,deviation=0;
};
// PlayerControlObjectTemplate defaults and the entered seat's authored values.
// This definition belongs to the occupied PCO, not its child FireArms.
struct MountedCrosshairDefinition {
    CrosshairType type=CrosshairType::None;
    std::string icon="hk.tga";
    static MountedCrosshairDefinition fromProperties(const std::map<std::string,std::string>&);
};
struct CrosshairIconDraw {
    // Original menu coordinates; present with the same UiViewport as other HUD art.
    std::array<float,4> rectangle{},rgba{},uv{0,0,1,1};
    std::string texture;
};
// Vehicle::update visits collected weapons in order, skips repeats of the
// previous template, and updates from at most two distinct successive entries.
std::optional<float> originalMountedCrosshairDeviation(const std::vector<VehicleWeaponHudSample>&);
struct CrosshairProfile {
    float menuWidth=0,menuHeight=0;
    std::array<float,4> rectangle{},centerRectangle{};
    std::array<float,4> iconRectangle{};
    std::string defaultIcon;
    float thickness=0,outlineThickness=0,colorDivisor=0;
    std::array<float,4> rgba{};
    float idleRadius=0,idleDeviation=0;
    float radiusMultiplier=0,sizeMultiplier=0;
    bool centerPoint=false,hitIndication=false;
    // Supported retail menu subset only. No fabricated fallback for other layouts.
    static CrosshairProfile fromAssets(const Bytes& menu,const std::string& menuInit,
        const std::string& rifle,const std::string& generalOptions,const std::string& serverSettings);
    static CrosshairProfile load(Vfs&,const std::string& generalOptions,const std::string& serverSettings,bool riflePreview=true);
    // Returned coordinates are physical viewport pixels, origin at top-left.
    // This is the recovered CHTCrossHair branch. Icon/scope paths remain separate.
    std::vector<CrosshairQuad> paint(const CrosshairState&,float width,float height) const;
    // Explicit HUD-only, settled M1 Garand sample. It does not create a weapon
    // or simulate movement/fire deviation. Willy has CHTNone and remains hidden.
    std::vector<CrosshairQuad> idleRiflePreview(float width,float height,bool shown,bool occupied) const;
    // Original CHTIcon menu branch. Camera mode 0/3 admits the HUD; the
    // outside-HUD flag does not hide it. None/other branches draw no icon.
    std::optional<CrosshairIconDraw> paintMounted(const MountedCrosshairDefinition&,
        const CrosshairState&,int cameraMode) const;
    // CHTCrossHair uses live FireArms deviation, not the rifle preview values.
    std::vector<CrosshairQuad> paintMountedQuads(const MountedCrosshairDefinition&,
        CrosshairState,float weaponDeviation,float width,float height,int cameraMode) const;
};
}
