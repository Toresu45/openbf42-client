// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry_bounds.hpp"
#include <array>
namespace bf {
// PlanePolygon(BoundingBox*,Mat4),0x609928, used by AITemplateCover.
// The original inversely transforms the local corners and keeps its unusual
// corner-selection loops. This is not a general convex-hull/footprint helper.
// Output is the original list's forward order, including zero/duplicate points.
std::array<simd::float2,4> originalAiCoverBoundingPolygon(
    const GeometryBounds&,const simd::float4x4& objectWorld);
}
