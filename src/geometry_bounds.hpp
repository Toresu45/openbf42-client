// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
namespace bf {
// The six serialized floats read by ref2::io::read(LocalBoundingBox).
// StandardMesh::setScale scales both corners by newScale/oldScale without reordering.
struct GeometryBounds {
    simd::float3 minimum={0,0,0},maximum={0,0,0};
    float originRadius() const;
    GeometryBounds rescaled(simd::float3 current,simd::float3 requested) const {
        auto ratio=requested/current;
        return {minimum*ratio,maximum*ratio};
    }
};
}
