// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry_bounds.hpp"
#include <functional>
#include <string>
namespace bf {
struct SoldierLadderGeometry {
    simd::float4x4 world=matrix_identity_float4x4;
    GeometryBounds bounds;
    // Original ladder queries use the live IObject transformation. Static
    // scenery retains the value above; vehicle nodes supply this getter.
    std::function<simd::float4x4()> queryWorld;
    std::function<bool()> queryAvailable;
    bool valid=true;
    SoldierLadderGeometry()=default;
    SoldierLadderGeometry(simd::float4x4 pose,GeometryBounds geometry):world(pose),bounds(geometry){}
    simd::float4x4 transformation() const{return queryWorld?queryWorld():world;}
    bool available() const{return valid&&(!queryAvailable||queryAvailable());}
};
// Unmounted ladder path recovered from BFSoldier. The caller retains geometry
// lifetime; a candidate is recorded by the normal collision callback.
struct SoldierLadder {
    const SoldierLadderGeometry* target=nullptr;
    unsigned contactMaterial=0;
    float lateral=-4711.0f;
    bool excludesLadders=false;
    void collision(const SoldierLadderGeometry*,unsigned material);
    struct Result {
        simd::float4x4 world;
        simd::float3 forward;
        float throttle;
        bool jump,entered=false,exited=false,poseWritten=false,invalidated=false;
    };
    Result input(simd::float4x4,simd::float3 cachedForward,float throttle,bool jump,
        float lookPitch,const std::string& lowerState,const std::function<float(float,float)>& groundHeight);
};
simd::float3 ladderClosestPosition(simd::float3,float& lateral,const SoldierLadderGeometry&);
}
