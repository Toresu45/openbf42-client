// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_collision.hpp"
#include "soldier_skeleton_collision.hpp"
namespace bf {
// Each SkeletonCollisionMesh owns its own offset collision points. The
// BFSoldier constructor supplies the independently animated collision pose.
struct SoldierGeometry151 {
    SoldierCollisionPoints points;
    std::weak_ptr<const SkeletalPose> skeleton;
    std::shared_ptr<const SoldierCollisionBoneTable> boneTable;
    int lastBone=-1;
    V3 lastWorldDelta{};
    CollisionVertexInterface vertices;
    CollisionFaceInterface faces;
    SoldierGeometry151(){
        vertices.lodCount=[]{return 0u;};
        vertices.setLod=[](uint32_t){};
        vertices.vertexCount=[this]{return uint32_t(points.points().size());};
        faces.query=[this](const M4& world,V3 start,V3 delta,uint32_t)->std::optional<CollisionMeshHit>{
            auto pose=skeleton.lock();if(!pose||!boneTable)return {};
            auto hit=boneTable->query(*pose,world,start,delta);
            if(hit){lastBone=int(hit->face);lastWorldDelta=delta;}
            return hit;
        };
    }
};
}
