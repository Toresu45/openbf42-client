// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <optional>
#include <simd/simd.h>
#include <string>
namespace bf {
struct SoldierParachuteSettings {
    float normalDrag=0,openDrag=0,forwardAcceleration=0;
    // Literal common-soldier projection, not a replacement for CON execution.
    static SoldierParachuteSettings load(const std::string&);
};
// Input-phase fall selection. A live active kit part may suppress this path;
// the caller must supply that resolved condition rather than infer it from pose.
bool soldierStartsParachuteFall(bool open,bool alreadyFalling,bool kitInhibitsFall,
    float verticalSpeed,float heightAboveTerrain);
// GameServer sends TemplateMessage18 before player input. Opening requires
// the existing fall state, so the same sample cannot first enter fall and open.
bool soldierDeploysParachute(bool requested,bool dead,bool inFallState);
bool soldierParachuteLanding(float verticalSpeed);
// Ordinary update, after camera and swimming. Closed free fall uses camera
// forward and clips only positive Y; an open canopy uses soldier forward.
std::optional<simd::float3> soldierParachuteAcceleration(const SoldierParachuteSettings&,
    bool open,bool falling,simd::float3 soldierForward,std::optional<simd::float3> cameraForward);
}
