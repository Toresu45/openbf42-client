// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_transform.hpp"
#include "soldier_spotting.hpp"
#include "spawn_menu.hpp"
namespace bf {
struct ArtilleryHudInput {
    simd::float4x4 weapon=matrix_identity_float4x4,controlled=matrix_identity_float4x4;
    simd::float4x4 camera=matrix_identity_float4x4,root=matrix_identity_float4x4;
    float xScale=0,yScaleBelow=0,yMin=0,yMax=0,rotate=0;
    std::optional<ScoutCameraPlacement> marker;
};
// Values remain in the original serialized menu bindings. This preserves
// authored initial old-shot/angle values until the original setter runs.
void updateArtilleryDirectionHud(std::map<std::string,float>&,const std::optional<ArtilleryHudInput>&);
void rememberArtilleryDirectionHud(std::map<std::string,float>&);
float originalArtilleryMapAngle(simd::float3 cameraEye,simd::float3 controlledPosition);
void bindArtilleryCameraHud(SpawnMenuView&,int timer,const std::string& localizedScout,const std::string& scoutName);
struct ArtilleryMapMarker {
    uint64_t identity=0;
    simd::float3 position={0,0,0},forward={0,0,0};
    bool selected=false;
};
std::vector<ArtilleryMapMarker> artilleryMapMarkers(const std::vector<ScoutCamera>&,int localTeam,uint64_t selected);
}
