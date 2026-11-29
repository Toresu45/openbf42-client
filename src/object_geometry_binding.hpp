// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scenery_geometry.hpp"
namespace bf {
// The IGeometry branch of Simple/Bundle/Lod setComponent for an actual
// StandardMesh instance. Native shared ownership replaces the retail refs.
// The supplied slot must own the object's current direct geometry (or both
// must be empty). Lookup/createGeometry and other component classes are separate.
bool originalSetSimpleObjectGeometry(ObjectNode&,
    std::shared_ptr<StandardMeshInstance>& ownedSlot,
    std::shared_ptr<StandardMeshInstance> replacement);
}
