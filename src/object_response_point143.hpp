// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_response_construction.hpp"
namespace bf {
// PointResponsePhysics constructor/interface state. Fields not initialized by
// the original constructor stay absent; this is not a replacement contact solver.
class PointObjectResponse143 {
    uint32_t groups_=0;
public:
    PointObjectResponse143();
    PointObjectResponse143(const PointObjectResponse143&)=delete;
    ResponseLink link;ObjectResponseRegistration registration;
    uint32_t references=1;
    std::optional<uint32_t> collisionChecked;
    float distance=-1;
    simd::float3 positionalAdjusts={0,0,0},contactDirection={0,0,0},surfaceSpeed={0,0,0};
    bool verticesDirty=true,facesDirty=true;
    std::vector<std::string> diagnostics;
    void setObject(ObjectNode&);
    void reset(){} // Original reset0x38f7c is empty.
    void setPermanentGrip(uint8_t){} // Original virtual0x7fab30 is empty.
    uint32_t collisionGroups()const{return groups_;}
    void addToCollisionGroup(uint32_t value){groups_|=value;}
    void removeFromCollisionGroup(uint32_t value){groups_&=~value;}
    void markGeometryDirty(){verticesDirty=true;facesDirty=true;}
    // Each original getter caches its own interface and ignores the LOD argument.
    CollisionVertexInterface* vertices(CollisionTraversalContext&);
    CollisionFaceInterface* faces(CollisionTraversalContext&);
private:
    CollisionVertexInterface* vertices_=nullptr;
    CollisionFaceInterface* faces_=nullptr;
};
void originalConstructPointResponse143(ObjectNode&,std::shared_ptr<PointObjectResponse143>&,
    const ObjectResponseConstructionInputs&,const std::function<void(ObjectNode&)>& managerAdd);
}
