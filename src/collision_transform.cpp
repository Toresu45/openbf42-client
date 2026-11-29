// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision_transform.hpp"
#include <cmath>
// Do not contract operations except where the PPC instruction is fused.
#pragma STDC FP_CONTRACT OFF
namespace bf {
simd::float3 originalTransformDirection(const simd::float4x4& m,simd::float3 v) {
    simd::float3 out;
    for(unsigned i=0;i<3;++i) {
        float y=m.columns[1][i]*v.y;
        out[i]=std::fma(m.columns[2][i],v.z,std::fma(m.columns[0][i],v.x,y));
    }
    return out;
}
simd::float3 originalTransformPoint(const simd::float4x4& m,simd::float3 v) {
    return originalTransformDirection(m,v)+m.columns[3].xyz;
}
simd::float4x4 originalRigidInverse(const simd::float4x4& m) {
    simd::float4x4 out=matrix_identity_float4x4;
    for(unsigned i=0;i<3;++i) {
        for(unsigned j=0;j<3;++j)out.columns[i][j]=m.columns[j][i];
        float y=m.columns[i].y*m.columns[3].y;
        out.columns[3][i]=-std::fma(m.columns[i].z,m.columns[3].z,std::fma(m.columns[i].x,m.columns[3].x,y));
    }
    return out;
}
simd::float4x4 originalMatrixMultiply(const simd::float4x4& first,const simd::float4x4& second) {
    simd::float4x4 out=matrix_identity_float4x4;
    for(unsigned i=0;i<4;++i)out.columns[i].xyz=originalTransformDirection(second,first.columns[i].xyz);
    out.columns[3].xyz+=second.columns[3].xyz;
    return out;
}
simd::float4x4 treeCollisionTransform(const simd::float4x4& object,simd::float3 scale) {
    auto rotation=object;rotation.columns[3].xyz=simd::float3{0,0,0};
    auto scaling=matrix_identity_float4x4;
    // The original multiplies the identity's zero components too.
    for(unsigned col=0;col<4;++col)for(unsigned row=0;row<3;++row)scaling.columns[col][row]*=scale[row];
    auto result=originalMatrixMultiply(scaling,rotation);
    result.columns[3].xyz=object.columns[3].xyz;return result;
}
std::optional<CollisionMeshHit> queryCollisionMeshWorld(const CollisionMeshData& mesh,
    const simd::float4x4& matrix,simd::float3 start,simd::float3 direction,
    uint32_t materialFilter,std::optional<simd::float3> scale) {
    for(unsigned col=0;col<4;++col)for(unsigned row=0;row<3;++row)
        demand(std::isfinite(matrix.columns[col][row]),"Nonfinite collision transform");
    auto inverse=originalRigidInverse(matrix);
    // Subtraction BEFORE multiplication is observable at float precision.
    auto localStart=originalTransformDirection(inverse,start-matrix.columns[3].xyz);
    auto localDirection=originalTransformDirection(inverse,direction);
    if(scale) {
        for(unsigned i=0;i<3;++i)demand(std::isfinite((*scale)[i])&&(*scale)[i]!=0,"Invalid collision geometry scale");
        localStart/=*scale;localDirection/=*scale;
    }
    auto hit=queryCollisionMeshLocal(mesh,localStart,localDirection,materialFilter);
    if(hit) {
        if(scale){hit->point*=*scale;hit->normal*=*scale;}
        hit->point=originalTransformPoint(matrix,hit->point);
        hit->normal=originalTransformDirection(matrix,hit->normal);
    }
    return hit;
}
bool selectResponseCollisionLod(uint32_t count,uint32_t request,uint32_t& selected) {
    count&=255;request&=255;if(!count)return false;
    selected=count>request?request:0;return true;
}
uint8_t objectFaceCollisionLod(float radius,bool soldier) {return radius<4.0f||soldier?1:0;}
const CollisionMeshData* selectedCollisionMesh(const std::vector<CollisionMeshData>& meshes,uint32_t selected) {
    if(meshes.empty())return nullptr;
    demand(selected<meshes.size(),"Collision selection outside template entries");
    return &meshes[selected];
}
}
