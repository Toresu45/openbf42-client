// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_spawner_hold.hpp"
#include <cmath>
#include <unordered_map>
#pragma STDC FP_CONTRACT OFF
namespace bf {
ObjectSpawnerHoldAction ObjectSpawnerHold::frame(const Inputs& in) {
    if(!in.frameEnabled||!in.server||!in.active||in.remaining==0||!holding||!in.childExists)
        return ObjectSpawnerHoldAction::None;
    // 0x1515b4..0x1515cc: first authored Engine, its actual PhysicsEngine RPM;
    // no occupied/input/running test. fcmpo/bge uses the ordered >= branch.
    if(in.childDestroyed||!in.firstEngineRPM||std::fabs(*in.firstEngineRPM)>=.10000000149011612f){
        holding=false;return ObjectSpawnerHoldAction::Release;
    }
    return ObjectSpawnerHoldAction::Hold;
}
void resetSpawnerHeldRoot(VehicleRootPhysics& body) {
    // 0x34948..0x349ac clears +10..54 and friction count +64. Position and
    // sleepiness survive. Child component state and contacts are not reset.
    body.linear.velocity={0,0,0};body.angular.velocity={0,0,0};
    body.linear.acceleration={0,0,0};body.angular.acceleration={0,0,0};
    body.linear.friction={0,0,0};body.linear.rotationalFriction={0,0,0};
    body.linear.frictionCount=0;
}
void VehicleSpawnerHolds::bind(const std::vector<VehicleDynamics*>& bodies) {
    records.clear();omittedParents=0;
    std::unordered_map<const VehicleSpawnerPlacement*,size_t> identities;
    for(size_t i=0;i<bodies.size();++i)if(const auto& p=bodies[i]->graph.model.spawnPlacement)
        demand(identities.emplace(p.get(),i).second,"Duplicate spawned-object identity");
    for(size_t i=0;i<bodies.size();++i){
        const auto& p=bodies[i]->graph.model.spawnPlacement;
        if(!p||!p->holdObject)continue;
        Record record{i,{},{},{true}};
        if(p->parent){
            auto found=identities.find(p->parent.get());
            // Existing reduced test catalogues intentionally remove other
            // assemblies. Never bind a stale vector index to another object.
            if(found==identities.end()){++omittedParents;continue;}
            record.parent=found->second;
            demand(p->parentNode<bodies[*record.parent]->graph.nodes.size(),"ObjectSpawner parent node is missing");
        }
        // The finalized graph is authored depth-first preorder. This matches
        // getEngineFromChildsAndSiblings's raw child, then sibling search.
        for(size_t n=0;n<bodies[i]->graph.model.nodes.size();++n)
            if(bodies[i]->graph.model.nodes[n].type=="engine"){record.engine=n;break;}
        records.push_back(record);
    }
}
void VehicleSpawnerHolds::add(const std::vector<VehicleDynamics*>& bodies,size_t child,std::optional<size_t> parent) {
    const auto& p=bodies.at(child)->graph.model.spawnPlacement;if(!p||!p->holdObject)return;
    Record record{child,parent,{},{true}};
    if(parent)demand(p->parentNode<bodies.at(*parent)->graph.nodes.size(),"ObjectSpawner parent node is missing");
    for(size_t n=0;n<bodies[child]->graph.model.nodes.size();++n)
        if(bodies[child]->graph.model.nodes[n].type=="engine"){record.engine=n;break;}
    records.push_back(record);
}
void VehicleSpawnerHolds::frame(const std::vector<VehicleDynamics*>& bodies,const std::function<bool(size_t)>& admitted) {
    for(auto& record:records){
        if(admitted&&!admitted(record.child))continue;
        frameRecord(bodies,record,false);
    }
}
bool VehicleSpawnerHolds::frameSpawnedObject(const std::vector<VehicleDynamics*>& bodies,size_t child) {
    for(auto& record:records)if(record.child==child){frameRecord(bodies,record,true);return record.state.holding;}
    return false;
}
void VehicleSpawnerHolds::frameRecord(const std::vector<VehicleDynamics*>& bodies,Record& record,bool frameAdmitted) {
    auto& child=*bodies.at(record.child);const auto& p=*child.graph.model.spawnPlacement;
    auto* parent=record.parent?bodies.at(*record.parent):nullptr;
    // The original manager excludes disabled/removed spawners. Their
    // attachment parent is retained here rather than added to collision.
    bool enabled=!parent||(!parent->removed()&&!(parent->graph.nodes[p.parentNode]->object.flags&1));
    ObjectSpawnerHold::Inputs inputs;
    inputs.frameEnabled=enabled;inputs.active=frameAdmitted||p.active;inputs.remaining=frameAdmitted?-1:p.remaining;
    inputs.childExists=!child.removed();inputs.childDestroyed=child.destroyed();
    if(record.state.holding&&enabled&&inputs.childExists&&!inputs.childDestroyed&&record.engine)
        inputs.firstEngineRPM=child.engineState(*record.engine).rpm;
    auto action=record.state.frame(inputs);
    if(action==ObjectSpawnerHoldAction::None)return;
    auto& root=child.graph.nodes.front()->object;
    // The tangent-speed query uses the child's OLD position, before the
    // held pose is restored, on both the hold and the release branches.
    V3 speed={0,0,0};
    if(parent)speed=rootTangentSpeed(root.worldPosition(),parent->graph.nodes.front()->object.worldPosition(),
        parent->body.linear.velocity,parent->body.angular.velocity);
    if(action==ObjectSpawnerHoldAction::Hold){
        resetSpawnerHeldRoot(child.body);child.body.linear.velocity=speed;
        auto pose=parent?originalMatrixMultiply(p.relative,parent->graph.nodes[p.parentNode]->object.worldTransform()):p.relative;
        pose.columns[3].xyz+=p.spawnOffset;
        root.world=pose;root.updatePoseFlags(0x00500020);
        child.body.linear.position=root.worldPosition();
    }else{
        // Release does not reset forces or snap the pose. The original
        // sets sleepiness zero, then assigns the inherited tangent speed.
        child.body.sleepiness=0;child.body.linear.velocity=speed;
    }
}

// ObjectSpawner::dropSpawnedObject (0x152638) only clears the hold byte.
void VehicleSpawnerHolds::dropSpawnedObject(size_t child){
    for(auto& record:records)if(record.child==child){record.state.holding=false;return;}
}
bool VehicleSpawnerHolds::holding(size_t model) const {
    for(const auto& record:records)if(record.child==model)return record.state.holding;
    return false;
}
}
