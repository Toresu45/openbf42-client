// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_object_physical.hpp"
#include "object_initialization.hpp"
#include "object_response_construction.hpp"

namespace bf {
enum class ObjectLodResponseDiagnostic {
    missingParentPhysics, missingChildPhysics, missingParentResponse,
    dirtyResponseOnNonRoot
};
struct ObjectStaticLodBindings {
    // These are actual direct IObject component lookups, not recursive queries.
    // The node resolver must reject an existing non-static node; nullptr means
    // actual absence. Static node ownership/type must come from construction,
    // never from the object's visual mesh or collision flags.
    std::function<const AiObjectPhysicsNode*(ObjectNode&)> directStaticPhysicsNode;
    std::function<StaticObjectResponse*(ObjectNode&)> directStaticResponse;
    ObjectResponseRegistry* manager=nullptr;
    // Original logging paths continue. A missing diagnostic binding is guarded
    // only when such a path is reached. Binding must not mutate world objects.
    std::function<void(ObjectLodResponseDiagnostic,ObjectNode&)> diagnostic;
};
// Binds LodObject::addChild's actual prelude to stable, constructed components.
// Copies bindings; referenced components/manager must outlive the returned
// services. Does not construct/adopt a component, initialize the child, remove
// its geometry, or implement Point/Dynamic PhysicsNode parent semantics.
ObjectLodAttachmentServices originalStaticLodAttachmentServices(ObjectStaticLodBindings);
// Normal Simple/Bundle attachment has a different prelude/order: parent node
// lookup, child node lookup, setParent, manager removal, then existing graph
// writes and root/child cache invalidation. It does not pre-query responses.
void originalAppendStaticObjectChild(ObjectNode& parent,ObjectNode& child,const ObjectStaticLodBindings&);
}
