// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_collision.hpp"
#include "soldier_template_geometry.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace bf {
namespace {
// 0x3249dc..0x324cc8 assigns these in this order. All receive material 0x29
// at 0x324cd0..0x324cec. checkVsTerrain restricts soldiers to the first five.
const std::array<simd::float3,17> basePoints={{
    {0,-1,0},
    {-0.2f,-0.6f,-0.2f},{-0.2f,-0.6f,0.2f},
    {0.2f,-0.6f,0.2f},{0.2f,-0.6f,-0.2f},
    {-0.2f,0,-0.4f},{-0.4f,0,-0.2f},{-0.4f,0,0.2f},
    {-0.2f,0,0.4f},{0.2f,0,0.4f},{0.4f,0,0.2f},
    {0.4f,0,-0.2f},{0.2f,0,-0.4f},
    {0,0.8f,-0.4f},{0,0.8f,0.4f},{0.4f,0.8f,0},{-0.4f,0.8f,0}
}};
}
SoldierCollisionPoints::SoldierCollisionPoints() {
    for(unsigned i=0;i<points_.size();++i)points_[i]={basePoints[i],41};
}
const SoldierTemplateGeometry& originalSoldierTemplateGeometry(){
    static const auto geometry=[] {
        SoldierTemplateGeometry result{{basePoints.front(),basePoints.front()},0};
        // computeBoundingValues 0x324e60: neutral template points, Y product
        // then fused X/Z, double sqrt rounded before the radius comparison.
        for(auto p:basePoints){
            result.bounds.minimum=simd::min(result.bounds.minimum,p);
            result.bounds.maximum=simd::max(result.bounds.maximum,p);
            const float square=std::fma(p.z,p.z,std::fma(p.x,p.x,p.y*p.y));
            result.radius=std::max(result.radius,float(std::sqrt(double(square))));
        }
        return result;
    }();
    return geometry;
}
bool SoldierCollisionPoints::setOffset(simd::float3 offset) {
    for(unsigned i=0;i<3;++i)if(!std::isfinite(offset[i]))throw std::invalid_argument("Non-finite collision offset");
    // 0x3247d8..0x324824 compares against the last ACCEPTED offset.
    auto delta=offset_-offset;
    float squared=std::fma(delta.x,delta.x,delta.y*delta.y);
    squared=std::fma(delta.z,delta.z,squared);
    if(squared<0.10000000149011612f)return false;
    offset_=offset;
    // 0x32484c..0x32489c reconstructs positions from the template, not from
    // already shifted vertices. Material IDs are left untouched.
    for(unsigned i=0;i<points_.size();++i)points_[i].position=basePoints[i]+offset_;
    return true;
}
}
