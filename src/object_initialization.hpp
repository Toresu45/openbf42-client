// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include <string>
namespace bf {
class PortalMeshBindings;
class PortalManager;

// Actual interface/component owners supply these bindings. An empty returned
// operation means the queried component is absent; an absent query is an error.
// This adapter does not construct components or infer absence from class names.
struct ObjectInitializationServices {
    std::function<std::string(ObjectNode&)> networkableInfo;
    std::function<void(ObjectNode&)> createNetworkable;
    std::function<bool(ObjectNode&)> queryPlayerControl;
    std::function<std::function<void()>(ObjectNode&)> directAiInit;
    std::function<bool()> gamePortalGate;
    const PortalMeshBindings* portals=nullptr;
    PortalManager* portalManager=nullptr;
    CollisionTraversalContext* traversal=nullptr;
    std::function<std::function<void()>(ObjectNode&)> queryWeaponInit;
};
// SimpleObject::init is also the actual IObject init entry for Bundle/LodObject.
void originalInitializeSimpleObject(ObjectNode&,const ObjectInitializationServices&);

struct ObjectCreatedInterface {
    std::function<ObjectNode*()> queryObject;
};
struct ObjectChildFactory {
    std::function<ObjectCreatedInterface()> createObject;
};
struct ObjectBundleInitializationServices {
    // Resolution includes the original shared variant selector when needed.
    // nullopt is the original missing-template diagnostic-and-continue path.
    std::function<std::optional<ObjectChildFactory>(size_t)> resolveTemplate;
    std::function<void(size_t)> missingTemplate;
    std::function<void(ObjectNode&,int8_t)> setChildId;
    std::function<void(ObjectNode&,ObjectNode&)> addChild;
    std::function<simd::float4x4(size_t)> childRelative;
    std::function<void(ObjectNode&,const simd::float4x4&)> setRelative;
    std::function<void(ObjectNode&)> initialize;
};
// Captures the authored child count once. Each child is constructed (including
// its nested children), attached, posed and initialized before the next child.
void originalInitializeBundleChildren(ObjectNode&,size_t,
    const ObjectBundleInitializationServices&);

// Recovered Simple/Bundle/Lod IObject setRelativeTransformation and initial
// setParent graph operations. Reparenting/detachment is not admitted here.
// The attachment's PhysicsNode/ResponsePhysics prelude is a separate required
// provider boundary, not implemented by these graph writes.
void originalSetObjectRelativeTransformation(ObjectNode&,const simd::float4x4&);
void originalSetObjectParent(ObjectNode&,ObjectNode*);
struct ObjectLodAttachmentServices {
    std::function<void(ObjectNode&,ObjectNode&)> setPhysicsParent;
    std::function<void(ObjectNode&)> resetParentResponse;
    std::function<void(ObjectNode&)> resetChildResponseIfPresent;
    std::function<void(ObjectNode&)> removeResponse;
};
void originalAttachLodChild(ObjectNode&,ObjectNode&,const ObjectLodAttachmentServices&);
}
