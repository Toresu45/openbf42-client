// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "passive_vehicle_forces.hpp"
#include "object_landing_gear153.hpp"
#include "vehicle_turret.hpp"
namespace bf {
// Original c_ETPlane branch. CarEngine contributes the shared Engine update
// and curve arithmetic; propeller feedback is neither car-clamped nor tank max.
struct AircraftEngine {
    CarEngine state;
    float noEffectAtSpeed=100;
    bool autonomous=false;
    explicit AircraftEngine(const VehicleNode&);
    AircraftEngine(CarEngine initialized,float slipSpeed,bool selfStarting)
        :state(std::move(initialized)),noEffectAtSpeed(slipSpeed),autonomous(selfStarting){}
    void input(const VehicleTurretInput&,bool occupied,bool disabled,float seconds);
    // Engine flags16 forces +1 before ordinary axes, independently of input.
    void updateAutonomous(float seconds);
    PassiveVehicleForce physics(M4 world,V3 rootLinearVelocity,float waterLevel,float airDensityZeroAtHeight=1000);
};
struct AircraftInput {
    float throttle=0,yaw=0,pitch=0,roll=0;
    float value(const std::string& originalBinding) const;
};
struct AircraftControlKeys {
    bool forward=false,back=false,right=false,left=false;
    bool arrowUp=false,arrowDown=false,arrowRight=false,arrowLeft=false,freeLook=false;
};
struct AircraftControlSample {AircraftInput flight;float lookX=0,lookY=0;bool freeLook=false;};
AircraftControlSample sampleAircraftControls(const AircraftControlKeys&,float mouseX,float mouseY,
    float seconds,float mouseSensitivity,bool mouseInvert);
// Original RotationalBundle axes and authored pivot/transform, including signed
// max-speed values used by retracting landing gear. Input is already sampled.
struct AircraftRotation {
    std::array<RateVehicleAxis,3> axes;
    bool automaticReset=false,changed=false,allClipped=false;
    float lesserYawAtSpeed=0;
    V3 pivot={0,0,0};
    M4 authored=matrix_identity_float4x4;
    static AircraftRotation load(const VehicleNode&);
    M4 update(V3 input,float seconds,std::optional<V3> rootVelocity={});
    V3 angles() const{return {axes[0].angle,axes[1].angle,axes[2].angle};}
    // RotationalBundle::setState publishes current angles without integrating
    // or clearing the first normal-update flag (Camera free-look return).
    void publish();
    M4 transformation()const{return published;}
private:
    bool firstUpdate=true;
    M4 published=matrix_identity_float4x4;
};
struct AircraftLandingGear:LandingGearThresholds153 {
    AircraftRotation rotation;
    bool retract=false;
    static AircraftLandingGear load(const VehicleNode&);
    // Height is measured at this gear against max(terrain,water). Original
    // thresholds compare engine RPM, despite the property names saying Input.
    M4 update(float heightAboveSurface,float ancestorEngineRPM,float seconds,std::optional<V3> rootVelocity={},
              std::optional<bool> manualRetract={});
};
}
