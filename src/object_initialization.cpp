// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_initialization.hpp"
#include "collision_geometry.hpp"
#include "portal_mesh.hpp"
namespace bf {
void originalInitializeSimpleObject(ObjectNode& object,const ObjectInitializationServices& services) {
    object.initFromTemplate();
    // BPlayerObject checks the live template after base initialization.
    if(object.objectTemplate) {
        demand(bool(services.networkableInfo),"Missing actual networkable template declaration");
        if(!services.networkableInfo(object).empty()) {
            demand(bool(services.createNetworkable),"Missing original networkable component factory");
            services.createNetworkable(object);
        }
    }
    demand(bool(services.queryPlayerControl),"Missing actual IPlayerControlObject query");
    if(!services.queryPlayerControl(object)) {
        demand(bool(services.directAiInit),"Missing actual direct AI component binding");
        if(auto initialize=services.directAiInit(object))initialize();
    }
    demand(bool(services.gamePortalGate),"Missing original game portal-init gate");
    const bool portalGate=services.gamePortalGate();
    if(portalGate&&!object.parent) {
        demand(services.portals&&services.portalManager&&services.traversal,
            "Missing actual portal initialization owners");
        services.portals->initializeSector(*services.portalManager,object,true,*services.traversal);
    }
    demand(bool(services.queryWeaponInit),"Missing actual IWeapon component query");
    if(auto initialize=services.queryWeaponInit(object))initialize();
}
void originalInitializeBundleChildren(ObjectNode& parent,size_t count,
    const ObjectBundleInitializationServices& services) {
    for(size_t index=0;index<count;++index) {
        demand(bool(services.resolveTemplate),"Missing original child template resolver");
        auto factory=services.resolveTemplate(index);
        if(!factory) {
            demand(bool(services.missingTemplate),"Missing original child-template diagnostic");
            services.missingTemplate(index);
            continue;
        }
        demand(bool(factory->createObject),"Missing original child object factory");
        auto created=factory->createObject();
        demand(bool(created.queryObject),"Missing created object's IObject query");
        auto* child=created.queryObject();
        demand(child,"Child factory did not return an IObject");
        demand(bool(services.setChildId),"Missing original child-id setter");
        // PPC extsb truncates the running ordinal to its low signed byte.
        const auto byte=static_cast<unsigned>(index&0xffu);
        services.setChildId(*child,static_cast<int8_t>(byte<128?int(byte):int(byte)-256));
        demand(bool(services.addChild),"Missing original child attachment");
        services.addChild(parent,*child);
        demand(bool(services.childRelative)&&bool(services.setRelative),
            "Missing actual authored child transformation");
        const auto relative=services.childRelative(index);
        services.setRelative(*child,relative);
        demand(bool(services.initialize),"Missing original child initialization");
        services.initialize(*child);
    }
}
void originalSetObjectRelativeTransformation(ObjectNode& object,const simd::float4x4& relative) {
    if(!object.parent)return;
    object.relative=relative;
    object.updatePoseFlags(0x00500020);
    // Simple/Bundle/Lod IPlayerObject parentBoundingRadiusWasUpdated is the
    // recovered no-op 0x7fc0f8; other derived virtual implementations excluded.
}
void originalSetObjectParent(ObjectNode& object,ObjectNode* parent) {
    if(object.parent==parent)return;
    demand(!object.parent&&parent,"Original initial-parent adapter cannot reparent or detach");
    demand(parent!=&object,"Object cannot be its own parent");
    for(auto* ancestor=parent;ancestor;ancestor=ancestor->parent)
        demand(ancestor!=&object,"Object attachment cycle");
    object.parent=parent;
    object.sibling=nullptr;
    object.flags&=~ObjectNode::rootFlag;
    // Native relative-matrix storage replaces the original pool allocation.
    // No matrix value is invented here: addChild writes identity subsequently.
    object.resetCachedRoots();
}
void originalAttachLodChild(ObjectNode& parent,ObjectNode& child,
    const ObjectLodAttachmentServices& services) {
    demand(parent.lod&&!parent.selectChild&&!parent.firstChild,
        "Original LOD attachment requires an actual LOD array owner");
    demand(!child.parent&&!child.sibling&&&parent!=&child,
        "Original LOD initial attachment requires an unattached child");
    demand(bool(services.setPhysicsParent),"Missing original LOD PhysicsNode attachment");
    services.setPhysicsParent(child,parent);
    demand(bool(services.resetParentResponse),"Missing original LOD parent ResponsePhysics reset");
    services.resetParentResponse(parent);
    demand(bool(services.resetChildResponseIfPresent),"Missing actual LOD child ResponsePhysics binding");
    services.resetChildResponseIfPresent(child);
    demand(bool(services.removeResponse),"Missing original ResponsePhysicsManager removal");
    services.removeResponse(child);
    originalSetObjectParent(child,&parent);
    parent.flags|=0x01000000;
    parent.lod->children.push_back(&child);
    if(parent.flags&8)child.updateFlags(0x10);
    if(child.flags&0x800) {
        demand(bool(child.flagCalls.removeGrid),"Missing original LOD child grid removal");
        child.flagCalls.removeGrid(child);
    }
    child.updateFlags(0,ObjectNode::absoluteMode);
    originalSetObjectRelativeTransformation(child,matrix_identity_float4x4);
    parent.updateCollisionFlags(0x00280020);
}
}
