// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry_bounds.hpp"
namespace bf {
struct SoldierTemplateGeometry {GeometryBounds bounds;float radius;};
// SkeletonCollisionMesh instance bounds/radius point back to the template.
const SoldierTemplateGeometry& originalSoldierTemplateGeometry();
}
