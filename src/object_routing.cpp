// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_routing.hpp"
#include "collision_geometry.hpp"
namespace bf {
namespace {
ObjectNode& owner(GridUpdateEntry& e) {
    demand(e.object&&e.object->owner,"Missing routed grid object");return *e.object->owner;
}
float radius(GridUpdateEntry& e) {
    demand(bool(e.object->radius),"Missing routed object radius operation");return e.object->radius();
}
}
ObjectGridRouting::ObjectGridRouting(GridUpdateSchedule& s,BinSphereGrid& cb,QuadSphereGrid& cq,
    BinSphereGrid& ob,QuadSphereGrid& oq):schedule(s),collisionBinary(cb),collisionQuad(cq),otherBinary(ob),otherQuad(oq){}
ObjectGridRouting::Route ObjectGridRouting::route(uint32_t flags) {
    bool collision=flags&0x200;
    if(flags&ObjectNode::quadMember)return {nullptr,collision?&collisionQuad:&otherQuad};
    return {collision?&collisionBinary:&otherBinary,nullptr};
}
void ObjectGridRouting::add(GridUpdateEntry& e) {
    auto& node=owner(e);uint32_t flags=node.flags;
    bool quad=schedule.initialized||(flags&8);
    auto target=route(quad?flags|ObjectNode::quadMember:flags&~ObjectNode::quadMember);
    node.updateCollisionFlags(quad?ObjectNode::quadMember:0,quad?0:ObjectNode::quadMember);
    if(!quad&&node.geometry&&node.geometry->queryScale) {
        auto scale=node.geometry->queryScale();
        if(scale&&!(scale->x==1&&scale->y==1&&scale->z==1))node.updateCollisionFlags(ObjectNode::boundsDirty);
    }
    // Copy translation BEFORE the live radius read, which may invalidate state.
    auto position=node.worldPosition();float r=radius(e);
    e.handle=target.quad?reinterpret_cast<uintptr_t>(target.quad->create(*e.object,position,r)):
        reinterpret_cast<uintptr_t>(target.binary->create(*e.object,position,r));
}
void ObjectGridRouting::update(GridUpdateEntry& e) {
    auto& node=owner(e);auto old=e.handle;auto target=route(node.flags);
    auto position=node.worldPosition();float r=radius(e);
    if(target.quad) {
        auto result=target.quad->update(reinterpret_cast<QuadSphereGrid::Handle>(old),position,r);
        e.handle=result.unchanged?old:reinterpret_cast<uintptr_t>(result.handle);
    } else e.handle=reinterpret_cast<uintptr_t>(target.binary->update(reinterpret_cast<BinSphereGrid::Handle>(old),position,r));
}
void ObjectGridRouting::remove(GridUpdateEntry& e) {
    if(!e.handle)return;
    auto& node=owner(e);auto target=route(node.flags);
    if(target.quad) {
        target.quad->destroy(reinterpret_cast<QuadSphereGrid::Handle>(e.handle));
        node.updateCollisionFlags(0,ObjectNode::quadMember);
    } else target.binary->destroy(reinterpret_cast<BinSphereGrid::Handle>(e.handle));
    e.handle=0;
}
void ObjectGridRouting::registerObject(GridUpdateEntry& e) {
    auto& node=owner(e);
    auto& all=(node.flags&0x200)?collisionObjects:otherObjects;all.emplace(e.id,&e);
    if(node.flags&8) {
        auto& movers=(node.flags&0x200)?schedule.collisionMovers:schedule.otherMovers;movers.emplace(e.id,&e);
    }
}
void ObjectGridRouting::unregisterObject(GridUpdateEntry& e) {
    remove(e);auto& node=owner(e);
    auto& all=(node.flags&0x200)?collisionObjects:otherObjects;all.erase(e.id);
    if(node.flags&8) {
        auto& movers=(node.flags&0x200)?schedule.collisionMovers:schedule.otherMovers;movers.erase(e.id);
    }
}
void ObjectGridRouting::bindFlagRouting(GridUpdateEntry& e) {
    auto& node=owner(e);
    node.refreshGrid=[this,&e](ObjectNode& n){demand(&n==&owner(e),"Grid binding owner changed");schedule.refresh(e);};
    node.flagCalls.addGrid=[this,&e](ObjectNode& n){demand(&n==&owner(e),"Grid binding owner changed");registerObject(e);};
    node.flagCalls.removeGrid=[this,&e](ObjectNode& n){demand(&n==&owner(e),"Grid binding owner changed");unregisterObject(e);};
}
GridUpdateCalls ObjectGridRouting::calls() {
    GridUpdateCalls out;
    out.clearFlags=[](auto& e,uint32_t mask){owner(e).updateCollisionFlags(0,mask);};
    out.add=[this](auto& e){add(e);};out.update=[this](auto& e){update(e);};out.remove=[this](auto& e){remove(e);};
    out.optimizeBinary=[this]{collisionBinary.optimize();};return out;
}
}
