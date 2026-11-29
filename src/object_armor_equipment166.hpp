// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace bf {
class ArmorState;
struct ObjectNode;
struct CollisionTraversalContext;
struct ObjectSpring151;
struct PassiveVehicleWing;
struct PassiveVehicleFloater;
struct ObjectEngineState;
struct ObjectFirearmLife151;

// True when the derived handler consumes the notification without calling Bundle.
bool originalHandleLeafArmorMessage166(unsigned message,const ArmorState* nearest,ObjectNode&,
    const CollisionTraversalContext&,std::array<uint8_t,2>& destroyedBytes,bool hasPhysics,
    ObjectSpring151*,PassiveVehicleWing*,PassiveVehicleFloater*);
// Engine processes these messages after its inherited RotationalBundle handler.
void originalHandleEngineArmorMessage166(ObjectEngineState&,unsigned message,
    const ArmorState* nearest,bool occupiedNearestPco);
bool originalFirearmPassesArmorMessage166(ObjectFirearmLife151&);
}
