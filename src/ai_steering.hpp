// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_input.hpp"
#include <array>
namespace bf {
using AiDirection=std::array<float,3>;
struct AiCameraBasis {
    AiDirection right{1,0,0},up{0,1,0},forward{0,0,1};
};
// Projection of property 5 (AITemplateControlInfo). These constructor defaults
// are original; the ordered AI declarations must supply their overrides.
struct AiInfantryControl {
    float throttleSensitivity=0,pitchSensitivity=0,rollSensitivity=0;
    float pitchScale=0,rollScale=0;
    unsigned lookVerticalControl=55,lookHorizontalControl=55;
    float cameraMinYaw=-0x1.921fb6p+1f,cameraMaxYaw=0x1.921fb6p+1f;
};
struct AiMouseLookErrors {float pitch=0,yaw=0;bool cameraLimitBlocked=false;};
float originalAiSCurve(float magnitude);
// The exact initialization source, shared with Main's published curve owner.
std::array<float,101> originalAiSCurveValues();
// The null optional-result branch used by infantry movement, not the separate
// weapon/vehicle aim-feasibility branch. Direction and camera basis are supplied
// by the original plan and AIPlayer camera; this routine does not normalize them.
// relativeCameraYaw comes from AIObjectControlInfo::getCameraRelativeRotation.
void originalAiMouseLookForMovement(const AiDirection&,const AiCameraBasis&,
    float relativeCameraYaw,const AiInfantryControl&,float angularTolerance,
    AiMouseLookErrors&,AiPlayerInput&);
struct AiInfantrySteering {bool turnBeforeMoving=false;AiMouseLookErrors look;};
AiInfantrySteering originalAiInfantryControlTowardsDirection(const AiDirection&,
    const AiCameraBasis&,float relativeCameraYaw,const AiInfantryControl&,
    float requestedSpeed,AiPlayerInput&);
struct AiInfantryMoveToPointResult {
    float distance=0;bool withinStopDistance=false;AiInfantrySteering steering;
};
// EntryInfanteryMoveTo's admitted next-point branch only. Caller must first run
// the script break condition, validate InformationID/physical info, update the
// path and obtain its next point. Completion acceptance and post-move timer /
// environment bookkeeping remain the plan owner's responsibility.
AiInfantryMoveToPointResult originalAiInfantryMoveToPoint(
    std::array<float,2> positionXZ,std::array<float,2> nextPointXZ,
    float stopDistance,float mobileMaxSpeed,const AiCameraBasis&,
    float relativeCameraYaw,const AiInfantryControl&,AiPlayerInput&);
}
