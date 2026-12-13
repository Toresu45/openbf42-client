// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_model.hpp"
#include <functional>
#include <optional>
namespace bf {
struct SubmarineSettings {
    bool position=false;
    float oxygenUsage=0,oxygenFill=0,oxygenDamage=0;
    float periscopeMinimum=0,periscopeMaximum=0,maximumDepth=-1,depthDamage=0;
    float hudDepthModifier=0,hudDirectionModifier=0;
    static SubmarineSettings load(const VehicleNode&);
};
// PCO::handleFrameUpdate, independently of input/30 Hz normal physics.
// Damage callbacks retain GameServer ownership and run in original order.
struct VehicleSubmarine {
    SubmarineSettings settings;
    float oxygen=1,elapsed=0;
    explicit VehicleSubmarine(SubmarineSettings value={}):settings(value){}
    void frame(float seconds,bool parented,std::optional<float> physicsDepth,bool server,
        const std::function<void(float)>& hullDamage,const std::function<void(float)>& attachedSoldierDamage,
        const std::function<void(float)>& beforeDepth={});
};
// menu::Submarine state. View direction is the actual local render direction;
// currentDepth is PhysicsNode::getUnderWater, not water minus object origin.
struct SubmarineHud {
    bool shown=false,periscope=false,showDepthHud=false;
    float diveAngle=0,directionAngle=0,depth=0,maximumDepth=0,waterDepth=0,wantedDepth=0;
    int seabedDepth=100,oxygen=100;
    float firstHiddenDepth=0;
    // Returns the original request to leave the fullscreen depth map.
    bool update(const VehicleSubmarine&,float currentDepth,float wanted,const M4& controlledWorld,
        V3 viewDirection,float terrainHeight,float waterLevel);
    void hide(){shown=false;periscope=false;showDepthHud=false;}
    std::map<std::string,float> numbers() const;
};
}
