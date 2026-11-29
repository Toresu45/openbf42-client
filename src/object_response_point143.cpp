// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_response_point143.hpp"
#include "object_collision_mesh.hpp"
namespace bf {
PointObjectResponse143::PointObjectResponse143(){
    registration.classId=[]{return ObjectResponseRegistry::pointClass;};
    link.shouldCheck=[](CollisionTraversalContext&){return true;};
    link.getNextOverride=[](CollisionTraversalContext&)->ResponseLink*{return nullptr;};
    link.markDirtyOverride=[]{};
    link.resetOverride=[this]{diagnostics.push_back("PointResponsePhysics shouldn't use resetNextToCheck");};
    link.setNextOverride=[this](ResponseLink*){diagnostics.push_back("PointResponsePhysics shouldn't use setNextToCheck");};
}
void PointObjectResponse143::setObject(ObjectNode& object){link.owner=&object;}
CollisionVertexInterface* PointObjectResponse143::vertices(CollisionTraversalContext& traversal){
    if(verticesDirty){
        vertices_=originalObjectCollisionMesh(*link.owner,traversal).mesh;
        verticesDirty=false;
    }
    return vertices_;
}
CollisionFaceInterface* PointObjectResponse143::faces(CollisionTraversalContext& traversal){
    if(facesDirty){
        auto* geometry=objectQueryGeometry(*link.owner,traversal);
        faces_=geometry?geometry->faces:nullptr;
        facesDirty=false;
    }
    return faces_;
}
void originalConstructPointResponse143(ObjectNode& object,std::shared_ptr<PointObjectResponse143>& slot,
    const ObjectResponseConstructionInputs& inputs,const std::function<void(ObjectNode&)>& add){
    demand((inputs.knownMask&8)&&bool(inputs.physicsFlags&8),"Point response requires original point branch");
    demand(!slot&&!object.response&&!object.collisionCache&&!object.markResponseGeometryDirty,"Point response replacement is not admitted");
    slot=std::make_shared<PointObjectResponse143>();++slot->references;object.response=&slot->link;
    slot->setObject(object);object.markResponseGeometryDirty=[owner=slot.get()]{owner->markGeometryDirty();};
    demand(bool(inputs.readGrip)&&bool(inputs.readGroups)&&bool(add),"Point response requires late property reads and manager");
    slot->setPermanentGrip(inputs.readGrip());slot->addToCollisionGroup(inputs.readGroups());add(object);
}
}
