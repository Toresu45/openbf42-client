// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
namespace bf {
struct ObjectCameraPlacementServices {
    std::function<simd::float4x4()> cameraTransformation;
    std::function<bool(ObjectNode&)> queryGeometry;
    std::function<ObjectNode*(ObjectNode&)> queryObject,queryLodObject,getChild;
    std::function<float(ObjectNode&)> boundingRadius;
};
// ObjectTemplateAdm::getMoveObjectToCameraMatrix2162c8. This is part of
// Object.create before root initialization, even when authored pose setters
// immediately follow it. Actual interface/radius operations must be supplied.
simd::float4x4 originalObjectCameraPlacement(ObjectNode&,const ObjectCameraPlacementServices&);
}
