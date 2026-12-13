// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_cover_polygon.hpp"
#include "collision_transform.hpp"
#include <utility>
namespace bf {
std::array<simd::float2,4> originalAiCoverBoundingPolygon(
    const GeometryBounds& bounds,const simd::float4x4& world){
    // 60995c..609c48 matches originalRigidInverse's transpose and negative
    // y-product/x-FMA/z-FMA translation;609d14..609dac matches the existing
    // point transform's y-product/x-FMA/z-FMA followed by separate translation.
    const auto inverse=originalRigidInverse(world);
    std::array<simd::float3,8> corners;
    for(unsigned n=0;n<8;++n)corners[n]=originalTransformPoint(inverse,simd::float3{
        (n&4)?bounds.maximum.x:bounds.minimum.x,
        (n&2)?bounds.maximum.y:bounds.minimum.y,
        (n&1)?bounds.maximum.z:bounds.minimum.z});
    std::array<float,4> heights={corners[0].y,0,0,0};
    std::array<unsigned,4> indices={0,0,0,0};
    for(unsigned i=1;i<4;++i){
        float candidate= corners[i].y;unsigned index=i;
        // Exactly3-i iterations, testing the fixed heights[i] each time,
        // even while swapping through the prefix. Not insertion sorting.
        for(unsigned j=0;j<3-i;++j)if(heights[i]>candidate){
            std::swap(heights[j],candidate);std::swap(indices[j],index);
        }
        indices[i]=i;heights[i]=candidate; // original stores i, not index.
    }
    // 609e64..609ec0 visits corners4..7 but its signed count3-i is negative
    // for every iteration, so none of its comparison/write bodies executes.
    unsigned mask=0;for(unsigned index:indices)mask|=1u<<index;
    std::array<unsigned,4> selected;
    switch(mask){
        case 0xcc:selected={7,3,2,6};break;
        case 0x55:selected={0,4,6,2};break;
        case 0xf0:selected={4,5,7,6};break;
        case 0xaa:selected={7,3,1,5};break;
        case 0x33:selected={0,4,5,1};break;
        case 0x0f:selected={2,3,1,0};break;
        default:return {}; // four original zero-initialized Vec2 values.
    }
    std::array<simd::float2,4> result;
    // vec3ToVec2XZ copies x,z. Inserting each element before the sentinel
    // appends, as proved by8d04f4 links and60a0c4's list-begin at+8.
    for(unsigned n=0;n<4;++n)result[n]={corners[selected[n]].x,corners[selected[n]].z};
    return result;
}
}
