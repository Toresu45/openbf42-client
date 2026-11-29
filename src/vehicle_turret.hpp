// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_physics.hpp"
#include "ai_player_input.hpp"
namespace bf {
// ConsoleClass196::setArgFromString (0x1864c8) reuses one float for
// successive extractions. EOF retains the previous component, e.g. 15/0/.
// Only finite slash-separated values and EOF suffixes are admitted here.
V3 originalContinuousRotationVector(const std::string&);
float originalRotationSoundSpeed(V3 speeds,V3 constantSpeeds,bool allClipped);
// Already sampled PlayerInput channels. Mouse values retain the original
// sensitivity/tick conversion; they are not clamped to a keyboard's [-1,1].
struct VehicleTurretInput {
    float throttle=0,yaw=0,pitch=0,roll=0,lookX=0,lookY=0;
    // These are float PlayerInput channels too. RotationalBundle reads the
    // enabled value, not the >.5 test used by firearm/trigger consumers.
    float fire=0,alternateFire=0;
    AiPlayerInput packet{}; // Other authored bindings retain their enabled bit and original float.
    static VehicleTurretInput sample(const AiPlayerInput&);
    static unsigned channel(const std::string& originalBinding);
    static std::optional<unsigned> namedChannel(const std::string& originalBinding);
    float value(unsigned channel) const;
    float value(const std::string& originalBinding) const;
};
// RotationalBundle component shared by stationary guns and vehicle turrets.
// The caller owns PCO input selection, original object-update order, Armor
// messages and live collision transforms. It must not route one seat's input
// into another PCO's descendants.
struct VehicleTurret {
    std::array<RateVehicleAxis,3> axes;
    std::array<unsigned,3> bindings{55,55,55};
    V3 sampled={0,0,0},excess={0,0,0},pivot={0,0,0};
    M4 authored=matrix_identity_float4x4;
    float lesserYawAtSpeed=0;
    bool automaticReset=false,rememberExcess=false,changed=false;
    static VehicleTurret load(const VehicleNode&);
    void input(const VehicleTurretInput&,bool critical=false);
    // Original message3 clears pending input, retaining angles and momentum.
    void leave(){sampled={0,0,0};}
    M4 update(float seconds,std::optional<V3> rootVelocity={});
    V3 angles() const{return {axes[0].angle,axes[1].angle,axes[2].angle};}
    V3 speeds() const{return {axes[0].speed,axes[1].speed,axes[2].speed};}
    // updateSound runs after ordinary rotation. A missing value means its
    // all-maxSpeed-zero early return skipped the call; zero means stop, and
    // positive means play then write external modifier0 without normalization.
    std::optional<float> soundModifier() const{return soundEvaluated?std::optional<float>(soundSpeed):std::nullopt;}
private:
    bool firstUpdate=true;
    bool soundEvaluated=false;
    float soundSpeed=0;
    M4 published=matrix_identity_float4x4;
};
}
