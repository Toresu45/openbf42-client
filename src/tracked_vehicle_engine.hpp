// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_turret.hpp"
namespace bf {
// Engine::handleUpdate's authored controls and c_ETTank
// differential. It supplies wheel requests, never direct chassis velocities.
// Caller owns engine start/stop/critical messages, PCO input ownership, object
// update ordering and the collision feedback collected after this update.
struct TrackedVehicleEngine {
    explicit TrackedVehicleEngine(const VehicleNode&);
    CarEngine drive;
    void input(const VehicleTurretInput& in){drive.sampleInput(in);}
    void clearInput(){drive.clearInput();}
    void update(float seconds){drive.updateControls(seconds);}
    // Relative X belongs to the individual Spring PhysicsNode (+0x34 virtual),
    // not its world position or the chassis/track ancestor's coordinate.
    float differentialRPM(float wheelRelativeX) const{return drive.differentialRPM(wheelRelativeX);}
};
}
