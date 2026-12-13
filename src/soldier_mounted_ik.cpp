// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_mounted_ik.hpp"
#include "collision_transform.hpp"
namespace bf {
SkeletalPose::IkTarget mountedSoldierIkTarget(V3 position,const M4& rotation,
    const M4& targetWorld,const M4& soldierWorld){
    const auto inverse=originalRigidInverse(soldierWorld);
    // Position is transformed twice, not through a precomposed matrix;
    // 0xc5a8c..5bc4 preserves that distinct float rounding.
    const auto target=originalTransformPoint(inverse,originalTransformPoint(targetWorld,position));
    const auto relative=originalMatrixMultiply(targetWorld,inverse);
    return {target,originalMatrixMultiply(rotation,relative)};
}
MountedSoldierIkBindings::MountedSoldierIkBindings(const VehicleModel& model,const VehicleWeaponCatalog& catalog){
    VehicleModelIndex index(model);
    visualOrder.resize(model.nodes.size());afterSubtree.resize(model.nodes.size());
    std::vector<std::vector<size_t>> children(model.nodes.size());
    for(size_t n=1;n<model.nodes.size();++n)children.at(size_t(model.nodes[n].parent)).push_back(n);
    size_t ordinal=0;std::function<void(size_t)> walk=[&](size_t n){
        visualOrder[n]=ordinal++;for(auto child:children[n])walk(child);afterSubtree[n]=ordinal;
    };if(!model.nodes.empty())walk(0);
    for(size_t n=0;n<model.nodes.size();++n){
        const auto& node=model.nodes[n];const auto weapon=catalog.weapons.find(node.name);
        const auto* source=&node.skeletonIKDeclarations;
        if(source->empty()&&weapon!=catalog.weapons.end())source=&weapon->second.skeletonIKDeclarations;
        if(source->empty())continue;
        const auto owner=index.controlOwner(n);if(!owner)continue; // Original ancestor search fails.
        std::vector<SkeletonIKDeclaration> declarations;
        for(auto d:*source){
            // The weapon catalogue also resolves effects.con. Its rigid
            // child metadata supplements the same source ordinal; it does
            // not substitute a weapon-origin target or another child.
            if(!d.rigidChildRelative&&weapon!=catalog.weapons.end())
                for(const auto& candidate:weapon->second.skeletonIKDeclarations)
                    if(candidate.childIndex==d.childIndex&&candidate.rigidChildRelative){d.rigidChildRelative=candidate.rigidChildRelative;break;}
            auto found=std::find_if(declarations.begin(),declarations.end(),[&](const auto& prior){return canonical(prior.bone)==canonical(d.bone);});
            if(found==declarations.end())declarations.push_back(d);
            else {found->position=d.position;found->rotation=d.rotation;} // Keep first childIndex.
        }
        for(const auto& d:declarations){
            size_t target=n;
            std::optional<M4> targetRelative;
            if(d.childIndex>=0){
                target=model.nodes.size();
                for(size_t child=0;child<model.nodes.size();++child)
                    if(model.nodes[child].parent==int(n)&&model.nodes[child].authoredChildIndex==d.childIndex){
                        demand(target==model.nodes.size(),"Duplicate authored vehicle child ordinal");target=child;
                    }
                if(target==model.nodes.size()){
                    if(d.rigidChildRelative){target=n;targetRelative=d.rigidChildRelative;}
                    else {issues.push_back((d.source.empty()?node.source:d.source)+":"+std::to_string(d.line)+": "+node.name+" IK "+d.bone+" targets omitted authored child "+std::to_string(d.childIndex));continue;}
                }
            }
            bindings.push_back({n,target,*owner,d.bone,d.position,placementTransform(V3{0,0,0},d.rotation),targetRelative});
        }
    }
}
size_t MountedSoldierIkBindings::update(const ApplyTarget& apply,std::optional<size_t> control,size_t attachment,Phase phase,
    const M4& soldierWorld,const std::function<M4(size_t)>& nodeWorld,
    const std::function<bool(size_t)>& admitted) const{
    if(!control)return 0;
    demand(attachment<afterSubtree.size(),"Mounted IK attachment outside model");
    demand(bool(nodeWorld)&&bool(admitted)&&bool(apply),"Mounted IK requires transforms, visual admission and skeleton");
    size_t applied=0;
    for(const auto& binding:bindings)if(binding.controlNode==*control&&
        (visualOrder[binding.weaponNode]<afterSubtree[attachment])==(phase==Phase::BeforeBody)&&admitted(binding.weaponNode)){
        auto targetWorld=nodeWorld(binding.targetNode);
        if(binding.targetRelative)targetWorld=originalMatrixMultiply(*binding.targetRelative,targetWorld);
        applied+=apply(binding.bone,mountedSoldierIkTarget(binding.position,binding.rotation,targetWorld,soldierWorld));
    }
    return applied;
}
}
