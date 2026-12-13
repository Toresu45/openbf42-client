// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <functional>
namespace bf {
class VehicleDynamics;
class VehicleCollisionGraph;
struct ObjectNode;
// Sender dispatches each actual child, including seats and any attached soldiers.
// Returns false when the equipment or its required runtime state is unsupported.
bool handleVehicleEquipmentControlMessage(VehicleCollisionGraph&,VehicleDynamics*,size_t node,
    int message,const std::function<void(ObjectNode&)>& dispatchChild);
}
