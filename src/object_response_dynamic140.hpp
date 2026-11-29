// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_response_construction.hpp"
#include "soldier_response.hpp"
namespace bf {
// Actual ordinary ResponsePhysics construction/registration. The common
// collision accumulator is shared with existing vehicle/soldier consumers;
// their caller-specific solve methods are not invoked by construction.
class DynamicObjectResponse140 {
    uint32_t groups_=0;
public:
    DynamicObjectResponse140();
    DynamicObjectResponse140(const DynamicObjectResponse140&)=delete;
    ResponseLink link;CollisionGeometryCache cache;ObjectResponseRegistration registration;
    SoldierResponse contacts{0};
    float wheelAngle=0; // ResponsePhysics +0xc0, distinct from PhysicsSpring wheel speed.
    simd::float3 positionalAdjusts={0,0,0};
    uint32_t collisionChecked=0;
    float collisionHeight=0;
    bool intersectsTerrain=false;
    uint32_t references=1;
    void setObject(ObjectNode&);
    void setPermanentGrip(uint8_t value){contacts.permanentGrip=value;}
    uint8_t permanentGrip()const{return contacts.permanentGrip;}
    uint32_t collisionGroups()const{return groups_;}
    void addToCollisionGroup(uint32_t value){groups_|=value;}
    void removeFromCollisionGroup(uint32_t value){groups_&=~value;}
};
void originalConstructDynamicResponse140(ObjectNode&,std::shared_ptr<DynamicObjectResponse140>&,
    const ObjectResponseConstructionInputs&,const std::function<void(ObjectNode&)>& managerAdd);
}
