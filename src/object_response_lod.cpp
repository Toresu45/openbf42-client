// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_response_lod.hpp"
#include <unordered_set>

namespace bf {
namespace {
void diagnostic(const ObjectStaticLodBindings& b,ObjectLodResponseDiagnostic kind,ObjectNode& object) {
    demand(bool(b.diagnostic),"Missing original LOD response diagnostic binding");
    b.diagnostic(kind,object);
}
StaticObjectResponse* response(const ObjectStaticLodBindings& b,ObjectNode& object) {
    auto* value=b.directStaticResponse(object);
    if(!value) {
        demand(!object.response&&!object.collisionCache,"Unbound direct LOD response component");
        return nullptr;
    }
    demand(object.response==&value->link&&object.collisionCache==&value->cache&&
        value->owner()==&object&&value->cache.owner==&object,
        "LOD response component identity/owner mismatch");
    return value;
}
void invalidate(const ObjectStaticLodBindings& b,ObjectNode& object,StaticObjectResponse& value) {
    // IResponsePhysics +54 -> 40a14, then +3c -> 4065c. The latter is
    // setDirtyNextToCheck, not resetNextToCheck: an already-dirty head returns.
    value.cache.markDirty();
    auto& head=value.link;
    if(head.dirty)return;
    head.dirty=true;
    if(object.parent)diagnostic(b,ObjectLodResponseDiagnostic::dirtyResponseOnNonRoot,object);
    std::unordered_set<ResponseLink*> seen;
    for(auto* link=&head;link;) {
        demand(seen.insert(link).second,"Cycle in original LOD response chain");
        auto* next=link->next; // virtual +44 before +4c reset
        link->reset();
        link=next;
    }
}
}
ObjectLodAttachmentServices originalStaticLodAttachmentServices(ObjectStaticLodBindings bindings) {
    demand(bool(bindings.directStaticPhysicsNode)&&bool(bindings.directStaticResponse)&&bindings.manager,
        "LOD attachment requires actual static components and response manager");
    auto b=std::make_shared<ObjectStaticLodBindings>(std::move(bindings));
    ObjectLodAttachmentServices result;
    result.setPhysicsParent=[b](ObjectNode& child,ObjectNode& parent) {
        // 7db98 reads child first, then parent. Diagnostics occur parent first.
        const auto* childPhysics=b->directStaticPhysicsNode(child);
        const auto* parentPhysics=b->directStaticPhysicsNode(parent);
        if(!parentPhysics)diagnostic(*b,ObjectLodResponseDiagnostic::missingParentPhysics,parent);
        if(!childPhysics)diagnostic(*b,ObjectLodResponseDiagnostic::missingChildPhysics,child);
        // If present, StaticPhysicsNode::setParent 40280 is literally blr,
        // including a null parent argument. There is no retained parent write.
    };
    result.resetParentResponse=[b](ObjectNode& parent) {
        auto* value=response(*b,parent);
        if(!value)diagnostic(*b,ObjectLodResponseDiagnostic::missingParentResponse,parent);
        else invalidate(*b,parent,*value);
    };
    result.resetChildResponseIfPresent=[b](ObjectNode& child) {
        if(auto* value=response(*b,child))invalidate(*b,child,*value);
    };
    result.removeResponse=[b](ObjectNode& child){b->manager->removeObject(child);};
    return result;
}
void originalAppendStaticObjectChild(ObjectNode& parent,ObjectNode& child,const ObjectStaticLodBindings& b) {
    demand(bool(b.directStaticPhysicsNode)&&b.manager,
        "Normal static attachment requires actual PhysicsNode and response manager");
    demand(&parent!=&child&&!child.parent&&!child.sibling&&!parent.lod&&!parent.selectChild,
        "Unsupported normal static initial attachment");
    for(auto* ancestor=&parent;ancestor;ancestor=ancestor->parent)
        demand(ancestor!=&child,"Normal static object attachment cycle");
    const auto* parentPhysics=b.directStaticPhysicsNode(parent); // 7fe0c8
    const auto* childPhysics=b.directStaticPhysicsNode(child);   // 7fe0d0
    if(!parentPhysics)diagnostic(b,ObjectLodResponseDiagnostic::missingParentPhysics,parent);
    if(!childPhysics)diagnostic(b,ObjectLodResponseDiagnostic::missingChildPhysics,child);
    // Present static child setParent+14 -> 40280 (blr), including null parent.
    b.manager->removeObject(child); // 7fe1dc, before setParent and sibling writes
    parent.appendChild(child); // Existing graph then root +54/+3c, child +54
}

}
