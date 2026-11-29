// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_vehicle_body175.hpp"
#include "collision_geometry.hpp"
#include "collision_transform.hpp"
#include "player.hpp"
#include "terrain.hpp"
#include <algorithm>
#include <limits>
namespace bf {
VehicleRootPhysics readRemoteVehicleBody175(ObjectNode& root,const DynamicPhysicsConstruction140& source){
    VehicleRootPhysics body;body.linear=source.linear;body.linear.position=root.worldPosition();
    body.angular={source.rotationalSpeed,source.rotationalAcceleration,source.centerOfMassOffset};
    body.sleepiness=source.sleepiness;return body;
}
void storeRemoteVehicleBody175(DynamicPhysicsConstruction140& destination,const VehicleRootPhysics& body){
    destination.linear=body.linear;destination.rotationalSpeed=body.angular.velocity;
    destination.rotationalAcceleration=body.angular.acceleration;destination.sleepiness=body.sleepiness;
}
std::optional<GeometryBounds> remoteVehiclePhysicsBounds175(ObjectNode& node,CollisionTraversalContext& traversal){
    auto* geometry=node.geometry;
    if(!geometry&&node.registeredGeometry)geometry=node.registeredGeometry->geometry;
    if(!geometry)geometry=objectQueryGeometry(node,traversal);
    return geometry&&geometry->localBounds?std::optional<GeometryBounds>(geometry->localBounds()):std::nullopt;
}
std::optional<float> remoteVehicleTerrainVertexFloor(ObjectNode& root,CollisionTraversalContext& traversal){
    float bottom=std::numeric_limits<float>::infinity();
    auto visit=[&](const auto& self,ObjectNode& node)->void{
        if(node.flags&1)return;
        if((node.flags&0x200)&&node.collisionCache){
            auto* source=node.collisionCache->getVertices(0,traversal);
            const auto* vertices=source&&source->selectedVertices?source->selectedVertices():nullptr;
            if(vertices)for(const auto& vertex:*vertices)
                bottom=std::min(bottom,originalTransformPoint(node.worldTransform(),vertex.position).y);
        }
        for(auto* child=node.child(traversal);child;child=child->sibling)self(self,*child);
    };
    visit(visit,root);
    if(!std::isfinite(bottom))return {};
    return bottom;
}
bool remoteVehicleAboveTerrain175(const Terrain& t,V3 low,V3 high,float lowestY){
    if(t.side<2||t.side>4096||(t.side&(t.side-1))||t.heightSamples.size()!=size_t(t.side)*t.side||
        !(t.worldSize>=t.side&&t.worldSize<=100000&&t.worldSize==std::floor(t.worldSize))||
        !(t.yScale>0&&t.yScale<=1000)||!std::isfinite(lowestY)||!(lowestY>t.seaFloorLevel))return false;
    // PatchTerrain uses a truncated cell coordinate and a masked height-map
    // index (2e7d64, 305ef4), including across the edges of the playable map.
    const float inverse=1.f/float(uint32_t(t.worldSize)/t.side);
    auto cellRange=[&](float a,float b,int64_t& first,int64_t& count){
        const float start=a*inverse,end=b*inverse;
        if(!(start<=end&&double(start)>=-2147483648.&&double(end)<=2147483646.))return false;
        first=int32_t(start);count=std::min<int64_t>(t.side,int64_t(int32_t(end))-first+2);return true;
    };
    int64_t xStart,zStart,width,depth;
    if(!cellRange(low.x,high.x,xStart,width)||!cellRange(low.z,high.z,zStart,depth))return false;
    const auto mask=t.side-1;const float scale=t.yScale*.00390625f;
    int minimum=std::numeric_limits<uint16_t>::max(),maximum=0;
    for(int64_t z=zStart;z<zStart+depth;++z){
        const auto row=size_t(uint32_t(z)&mask)*t.side;
        for(int64_t x=xStart;x<xStart+width;++x){
            const int height=t.heightSamples[row+(uint32_t(x)&mask)];
            if(lowestY<=float(height)*scale)return false;
            minimum=std::min(minimum,height);maximum=std::max(maximum,height);
        }
    }
    // Within a cell the faceted height is a convex combination. Below zero,
    // truncation lets either local fraction reach -1. Across all four triangle
    // branches the sum of the negative weights has magnitude at most two.
    const int upper=low.x<0||low.z<0?maximum+2*(maximum-minimum):maximum;
    return lowestY>float(upper)*scale;
}
void integrateRemoteVehicleBody175(ObjectNode& root,DynamicPhysicsConstruction140& physics,VehicleRootPhysics& body,
        CollisionTraversalContext& traversal,float dt,uint8_t frames,V3 wind){
    const VehicleRootPhysics::Parameters parameters{Player::gravity,physics.gravityModifier,physics.drag,physics.mass,
        physics.underwater,wind,physics.inertiaModifier,{},frames};
    const auto& m=root.worldTransform();
    body.update({m.columns[0].xyz,m.columns[1].xyz,m.columns[2].xyz},parameters,dt,
        [&](V3 position){root.setPhysicsPosition(position);},
        [&](simd::float3x3 rotation){
            for(unsigned i=0;i<3;++i)root.world.columns[i].xyz=rotation.columns[i];
            root.updatePoseFlags(0x00500020);
        },[&]{return remoteVehiclePhysicsBounds175(root,traversal);},(root.flags&0x04000000)!=0);
    storeRemoteVehicleBody175(physics,body);
}
}
