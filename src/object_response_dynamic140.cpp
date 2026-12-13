// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_response_dynamic140.hpp"
namespace bf {
DynamicObjectResponse140::DynamicObjectResponse140(){
    registration.classId=[]{return ObjectResponseRegistry::dynamicClass;};
    link.shouldCheck=[this](CollisionTraversalContext& context){
        demand(link.owner&&cache.owner==link.owner,"Dynamic response lacks its actual object owner");
        return shouldCheckObjectCollision(link.owner->flags,link.owner->geometry!=nullptr,cache.eligibilityCalls(context));
    };
}
void DynamicObjectResponse140::setObject(ObjectNode& object){link.owner=&object;cache.owner=&object;}
void originalConstructDynamicResponse140(ObjectNode& object,std::shared_ptr<DynamicObjectResponse140>& slot,
    const ObjectResponseConstructionInputs& inputs,const std::function<void(ObjectNode&)>& add){
    demand((inputs.knownMask&9)==9&&(inputs.physicsFlags&9)==1,"Dynamic response requires original nonpoint mobile branch");
    demand(!slot&&!object.response&&!object.collisionCache,"Dynamic response replacement is not admitted");
    slot=std::make_shared<DynamicObjectResponse140>();
    // queryInterface accepts IBase/IResponsePhysics only, so setComponent's
    // IObjectComponent prelude does not set owner. Explicit setter follows it.
    ++slot->references;object.response=&slot->link;object.collisionCache=&slot->cache;
    slot->setObject(object);
    demand(bool(inputs.readGrip)&&bool(inputs.readGroups)&&bool(add),"Dynamic response requires late property reads and manager");
    slot->setPermanentGrip(inputs.readGrip());slot->addToCollisionGroup(inputs.readGroups());add(object);
}
}
