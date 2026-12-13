// SPDX-License-Identifier: GPL-3.0-or-later
#include "tracked_vehicle_engine.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
CarEngineSettings settings(const VehicleNode& n) {
    demand(n.type=="engine"&&canonical(n.properties.at("setenginetype"))=="c_ettank","Expected original tracked engine");
    demand(n.parent>=0,"Tracked engine requires its original parent");
    return CarEngineSettings::fromTemplate(n);
}
}
TrackedVehicleEngine::TrackedVehicleEngine(const VehicleNode& n):drive(settings(n)) {
    // c_ETTank == 6: feedbackLoop clamps via shared bit2, then selects the
    // extremum via bit4. These two original tests are not exclusive branches.
    drive.configure(n);
    drive.feedbackType=6;
}
}
