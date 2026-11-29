// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_geometry.hpp"
#include "object_response_registry.hpp"
#include <memory>

namespace bf {
// StaticResponsePhysics owns one object pointer. The existing link and cache
// adapters expose that pointer separately; setObject keeps them synchronized.
// The component does not own its ObjectNode or detach itself on destruction.
class StaticObjectResponse {
public:
    StaticObjectResponse();
    StaticObjectResponse(const StaticObjectResponse&)=delete;
    StaticObjectResponse& operator=(const StaticObjectResponse&)=delete;
    ResponseLink link;
    CollisionGeometryCache cache;
    ObjectResponseRegistration registration;
    void setObject(ObjectNode&);
    ObjectNode* owner() const {return link.owner;}
    uint32_t classId() const {return ObjectResponseRegistry::staticClass;}
    uint32_t collisionGroups() const {return groups_;}
    void addToCollisionGroup(uint32_t value){groups_|=value;}
    void removeFromCollisionGroup(uint32_t value){groups_&=~value;}
    uint8_t permanentGrip() const {return 0;}
    void setPermanentGrip(uint8_t) {} // Original StaticResponse virtual is blr.
private:
    uint32_t groups_=0;
};

struct ObjectResponseConstructionInputs {
    uint8_t physicsFlags=0;
    uint8_t knownMask=0;
    // Original template reads occur after setComponent and explicit setObject.
    // These remain live callbacks rather than early snapshots of those fields.
    std::function<uint8_t()> readGrip;
    std::function<uint32_t()> readGroups;
};

// SimpleObjectTemplate::setResponsePhysicsComponent's initial static branch.
// Supports actual Simple/Bundle/Lod objects; the Point (bit3) and Dynamic
// (bit0) constructors and component replacement are not admitted. Bit2 is
// deliberately not a construction gate. Caller retains slot for the object's
// complete lifetime. Manager callback runs last, after attachment/grip/groups.
void originalConstructStaticObjectResponse(ObjectNode&,
    std::shared_ptr<StaticObjectResponse>& slot,
    const ObjectResponseConstructionInputs&,
    const std::function<void(ObjectNode&)>& managerAdd);
}
