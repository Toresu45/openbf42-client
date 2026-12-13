// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_geometry.hpp"
namespace bf {
// world::getCollisionMesh returns the collision interface, independently of
// a response cache. Keep its supplying geometry for the vector interface query.
struct ObjectCollisionMesh {
    CollisionVertexInterface* mesh=nullptr;
    GeometryBinding* geometry=nullptr;
    CollisionFaceInterface* vectorCollider()const;
};
ObjectCollisionMesh originalObjectCollisionMesh(ObjectNode&,CollisionTraversalContext&);
}
