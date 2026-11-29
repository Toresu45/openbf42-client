// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
#include "object_world_registry.hpp"
#include "object_response_construction.hpp"
#include "object_construction_tail.hpp"
#include "object_initialization.hpp"
#include "ai_object_physical.hpp"
#include "object_game_context.hpp"

namespace bf {
struct ObjectManagerCameraServices {
    // Actual shared ObjectTemplateManager createTemplate(type,name), including
    // its active-template side effects. A duplicate returns null, not old data.
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>(const std::string&,const std::string&)> createTemplate;
    ObjectIdentityRegistry* identities=nullptr;
    ObjectWorldRegistry* world=nullptr;
    ObjectResponseRegistry* responses=nullptr;
    ObjectGameContext* game=nullptr;
    std::function<bool()> aiMainPresent;
    ObjectSoundInitializationServices sound;
    const PortalMeshBindings* portals=nullptr;
    PortalManager* portalManager=nullptr;
    CollisionTraversalContext* traversal=nullptr;
};
// The lazy ObjectManager-owned Camera, not FreeCamera or a player camera.
// Admits only its freshly created default template and root constructor path.
// The original IObject transform/position and registration consumers are live;
// render interpolation, view switching and arbitrary authored Camera factories
// are not implemented here. Shares the world's one identity/registration owner.
class ObjectManagerCameraOwner {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    explicit ObjectManagerCameraOwner(ObjectManagerCameraServices);
    ObjectManagerCameraOwner(const ObjectManagerCameraOwner&)=delete;
    ObjectManagerCameraOwner& operator=(const ObjectManagerCameraOwner&)=delete;
    ObjectNode& getCamera();
    // Constructor-time resolver: allocation precedes base identity publication,
    // and the manager's lazy cached pointer is set only AFTER factory completion.
    ObjectNode* allocatedObject()const;
    ObjectNode* cachedObject()const;
    void destroyConstructed();
    void clearCache();
    StaticObjectResponse* response(ObjectNode&)const;
    const AiObjectPhysicsNode* physicsNode(ObjectNode&)const;
    const ObjectIdentityEntry* identity()const;
    const std::string& name()const;
    bool initialized()const;
};
}
