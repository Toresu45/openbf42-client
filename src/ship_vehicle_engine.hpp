// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "passive_vehicle_forces.hpp"
#include "vehicle_turret.hpp"
namespace bf {
// Recovered c_ETShip (flags9) and c_ETTorpedo (flags25) Engine/PhysicsEngine.
// The latter has the same immersed propeller branch plus Engine's autonomous
// constructor start and unconditional +1 throttle sample at ordinary update.
// Caller supplies running/disabled from Engine messages, samples input before
// object update, then wakes the root from the OLD RPM before physics(). Apply
// its force at point, and only then publish RPM to Engine visual consumers.
// Steering belongs to authored Wing objects; this never rotates an engine.
struct ShipVehicleEngine {
    explicit ShipVehicleEngine(const VehicleNode&);
    ShipVehicleEngine(CarEngine initialized,float slipSpeed,bool selfStarting)
        :state(std::move(initialized)),noEffectAtSpeed(slipSpeed),autonomous(selfStarting){}
    CarEngine state; // Shared storage/constructor curves, not car feedback.
    float noEffectAtSpeed=100;
    bool autonomous=false;
    void input(const VehicleTurretInput& controls){state.sampleInput(controls);}
    // RotationalBundle message3 is separate from Engine message5 (running=0).
    void clearInput(){state.clearInput();}
    void update(float seconds);
    PassiveVehicleForce physics(M4 engineWorld,V3 rootLinearVelocity,float waterLevel,
        float airDensityZeroAtHeight=1000);
};
}
