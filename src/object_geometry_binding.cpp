// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_geometry_binding.hpp"
#include "binary.hpp"
namespace bf {
bool originalSetSimpleObjectGeometry(ObjectNode& object,
    std::shared_ptr<StandardMeshInstance>& ownedSlot,
    std::shared_ptr<StandardMeshInstance> replacement) {
    demand(object.geometry==(ownedSlot?&ownedSlot->geometry:nullptr),
        "Geometry replacement needs the actual retained direct-geometry owner");
    // Composite 0x7fd748 and base 0x80024c each query IObjectComponent.
    // StandardMesh::queryInterface 0x86f9bc returns null for that IID, and
    // returns this for IGeometry. Neither query changes reference ownership.
    // Keep replacement alive across release of the prior direct slot, also
    // when both refer to the same instance. No raw retail refcount is simulated.
    ownedSlot.reset();
    object.geometry=nullptr;
    ownedSlot=std::move(replacement);
    object.geometry=ownedSlot?&ownedSlot->geometry:nullptr;
    if(ownedSlot)object.updateFlags(0x00800000,0);
    else object.updateFlags(0,0x00800000);
    // These are two distinct original virtual calls; do not combine masks.
    object.updateFlags(0x00280020,0);
    // This direct slot is not a generic component-map entry. The original
    // branch does not call AI or reset response/geometry-collision caches.
    return true;
}
}
