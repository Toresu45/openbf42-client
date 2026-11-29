// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_camera_placement.hpp"
#include "binary.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
simd::float4x4 originalObjectCameraPlacement(ObjectNode& object,const ObjectCameraPlacementServices& s) {
    demand(bool(s.cameraTransformation)&&bool(s.queryGeometry),"Missing original camera-placement owners");
    const auto camera=s.cameraTransformation(); // Copy before all component/radius calls.
    ObjectNode* selected=nullptr;
    if(!s.queryGeometry(object)) {
        demand(bool(s.queryObject),"Missing camera-placement IObject query");
        if(auto* queried=s.queryObject(object)) {
            demand(bool(s.getChild),"Missing camera-placement child virtual");
            if(s.getChild(*queried)) {
                demand(bool(s.queryLodObject),"Missing camera-placement ILodObject query");
                auto* lod=s.queryLodObject(*queried);
                if(!lod) {
                    auto* child=s.getChild(*queried);
                    demand(child,"Original camera-placement child changed to null");
                    lod=s.queryLodObject(*child);
                }
                if(lod&&s.getChild(*lod)) {
                    auto* child=s.getChild(*lod);
                    demand(child,"Original camera-placement LOD child changed to null");
                    if(s.queryGeometry(*child))selected=child;
                }
            }
        }
    }
    demand(bool(s.boundingRadius),"Missing actual camera-placement radius getter");
    const float distance=3.f*s.boundingRadius(selected?*selected:object);
    const simd::float3 offset={camera.columns[2].x*distance,camera.columns[2].y*distance,camera.columns[2].z*distance};
    auto result=matrix_identity_float4x4;
    result.columns[3].xyz=simd::float3{camera.columns[3].x+offset.x,
        camera.columns[3].y+offset.y,camera.columns[3].z+offset.z};
    return result;
}
}
