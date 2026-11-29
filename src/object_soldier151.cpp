// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_soldier151.hpp"
#include "console_arguments.hpp"
#include "soldier_geometry151.hpp"
#include <deque>
#include "console_reused_float.hpp"
namespace bf {
void ObjectSoldierLife151::updateMountedCameraShake(int trigger,bool disabled,float seconds){
    if(seconds<=0||!explicitCameraShake)return;
    if(trigger<0){
        if(disabled)explicitCameraShake->cameraShakeTransform(cameraShakeTransform,seconds);
        return;
    }
    const int state=cameraShakeStates.at(size_t(trigger));
    if(state>=0){
        explicitCameraShake->setCurrent(state);
        explicitCameraShake->cameraShakeTransform(cameraShakeTransform,seconds);
    }else cameraShakeTransform=matrix_identity_float4x4;
    explicitCameraShake->reset(0);
}
bool applyOriginalSoldierProperty151(ObjectTemplateDeclaration& definition,const std::string& property,
    const AiStartupCommand& command,std::map<std::string,std::string>& strings,
    const std::function<std::shared_ptr<const AnimationStates>()>& animations){
    auto& soldier=*definition.soldierSkeleton;
    const auto& args=command.args;
    auto count=[&](size_t minimum,size_t maximum){
        if(args.size()<minimum)throw OriginalConsoleError("Too few arguments, the min no of arguments is "+std::to_string(minimum)+"!");
        if(args.size()>maximum)throw OriginalConsoleError("Too many arguments, the max no of arguments is "+std::to_string(maximum)+"!");
    };
    auto scalar=[&](size_t n){return originalConsoleReusedFloatComponents<1>(args[n],property)[0];};
    auto integer=[&](size_t n){
        int value;std::istringstream input(args[n]);
        demand(bool(input>>value),"Unestablished soldier integer argument");return value;
    };
    auto vec=[&](size_t n){auto v=originalConsoleReusedFloatComponents<3>(args[n],property);return V3{v[0],v[1],v[2]};};
    auto spelling=property;
    if(spelling.rfind("get",0)==0||spelling.rfind("set",0)==0)spelling.erase(0,3);
    using S=ObjectSoldierSkeleton150;
    struct Field{const char* name;float S::*member;bool readable;};
    static constexpr Field fields[]={
        {"setloddistance",&S::lodDistance,false},{"setcharacterheight",&S::characterHeight,false},{"set1pfov",&S::firstPersonFov,false},
        {"setparachutedrag",&S::parachuteDrag,false},{"setparachutespeed",&S::parachuteSpeed,false},
        {"slowdownmod",&S::slowDownMod,true},{"healfactor",&S::healFactor,true},{"selfhealfactor",&S::selfHealFactor,true},
        {"repairfactor",&S::repairFactor,true},{"repairdistance",&S::repairDistance,true},
        {"disarmminesdistance",&S::disarmMinesDistance,true},{"healdistance",&S::healDistance,true}
    };
    for(const auto& f:fields){
        if((f.readable?spelling:property)!=f.name)continue;
        count(f.readable?0:1,1);if(!args.empty())soldier.*f.member=scalar(0);
        definition.propertySources[property]=command.source;return true;
    }
    static constexpr const char* icons[]={"soldierstandingicon","soldiercrouchicon","soldierproneicon",
        "controlpointicon","minimapicon","ticketicon","teamflagicon"};
    const auto icon=std::find(std::begin(icons),std::end(icons),spelling);
    if(icon!=std::end(icons)){
        count(0,1);
        if(!args.empty())soldier.icons[size_t(icon-std::begin(icons))]=originalRetainedConsoleWord(strings,spelling,args[0]);
    }else if(spelling=="center1phands"){
        count(0,1);if(!args.empty())soldier.center1pHands=vec(0);
    }else if(property=="setposecamerapos"){
        count(2,2);auto pose=integer(0);
        demand(pose>=0&&size_t(pose)<soldier.cameras.positions.size(),"Soldier pose camera index exceeds the three original slots");
        soldier.cameras.positions[size_t(pose)]=vec(1);
    }else if(property=="setturnleftrightangle"||property=="setpointupdownangle"||property=="setliepointupdownangle"){
        count(2,2);
        auto& limit=property=="setturnleftrightangle"?soldier.turnAngles:
            property=="setpointupdownangle"?soldier.pointAngles:soldier.liePointAngles;
        limit=V2{scalar(0),scalar(1)};
    }else if(property=="setisfirstpersonpart"||property=="setlodvalue"){
        count(1,1);
        demand(!definition.children.empty(),"SoldierPartInfo requires a previously added child");
        soldier.parts.resize(definition.children.size());
        if(property=="setlodvalue")soldier.parts.back().lod=scalar(0);
        else soldier.parts.back().firstPerson=integer(0);
    }else if(property=="setnametagoffset"){
        count(1,1);soldier.nameTagOffset=vec(0);
    }else if(property=="bindtoskeletonpart"){
        count(2,2);auto name=originalRetainedConsoleWord(strings,property,args[0]);
        std::replace(name.begin(),name.end(),'_',' ');
        if(soldier.skeleton){
            const int bone=soldier.skeleton->find(name);
            if(bone>=0)soldier.bindings.push_back({int(definition.children.size())-1,bone,integer(1)});
        }
    }else if(property=="setanimationstate"){
        count(2,2);const auto slot=integer(0);
        const auto& name=originalRetainedConsoleWord(strings,property,args[1]);
        demand(bool(animations),"BFSoldier default animation requires the level animation manager");
        soldier.animations=animations();
        if(soldier.animations){
            const int id=soldier.animations->find(name);
            if(id>=0&&slot>=0&&slot<2)soldier.initialStates[size_t(slot)]=id;
        }
    }else return false;
    definition.propertySources[property]=command.source;
    return true;
}
void ObjectSoldierLife151::construct(ObjectNode& object,const ObjectTemplateDeclaration& d,ObjectPcoConstruction143& control,
    const ObjectPcoServices143& services,const std::function<StandardMeshInstance*(ObjectNode&)>& geometry){
    demand(d.soldierSkeleton&&services.traversal&&services.definition&&services.camera&&geometry,
        "Soldier construction needs its actual template, camera and geometry owners");
    const auto& data=*d.soldierSkeleton;
    demand(data.inventorySize>=0&&data.inventorySize<=65536,"Soldier inventory size exceeds native allocation");
    inventory.resize(size_t(data.inventorySize));inventoryType=data.inventoryType;
    for(auto flag:{0x1000u,0x4000u,0x2000u,8u,0x20u})object.updateFlags(flag);
    if(data.skeleton){
        visual=std::make_shared<SkeletalPose>(*data.skeleton);
        collision=std::make_shared<SkeletalPose>(*data.skeleton);
    }
    // BFSoldier walks each sibling list and follows its first root's child
    // to the next depth. Only first-level children receive bind records.
    size_t depth=0;
    for(auto* root=&object;root;root=root->child(*services.traversal),++depth){
        size_t ordinal=0;
        for(auto* node=root;node;node=node->sibling,++ordinal){
            if(auto* mesh=geometry(*node)){
                if(auto& body=mesh->soldierCollision){
                    hitGeometry=body;
                    body->skeleton=collision;
                    body->boneTable=std::shared_ptr<const SoldierCollisionBoneTable>(d.soldierSkeleton,&data.collision);
                }else if(mesh->geometry.setSkeleton)mesh->geometry.setSkeleton(visual);
            }
            if(depth!=1)continue;
            if(services.definition(*node)->name=="Parachute"){
                parachute=node;node->updateFlags(1);
            }
            for(const auto& binding:data.bindings)if(binding.child==int(ordinal)){
                boundParts.emplace_back(node,binding);break;
            }
        }
    }
    control.id=0;
    std::deque<ObjectNode*> queue{&object};
    while(!queue.empty()){
        auto* node=queue.front();queue.pop_front();
        if(auto* camera=services.camera(*node)){
            if(camera->pcoId==-1){
                auto* p=node->parent;
                while(p&&p!=&object&&!services.pco(*p))p=p->parent;
                camera->pcoId=(p&&p!=&object)?services.pco(*p)->id:0;
            }
            if(camera->pcoId==0){
                auto next=std::find_if(control.cameras.begin(),control.cameras.end(),[&](auto* before){
                    return camera->definition->cameraId<services.camera(*before)->definition->cameraId;
                });
                control.cameras.insert(next,node);
            }
        }
        for(auto* child=node->child(*services.traversal);child;child=child->sibling)queue.push_back(child);
    }
    if(data.animations){
        for(unsigned i=0;i<2;++i)stateMachines[i].emplace(*data.animations,data.initialStates[i]);
        // BFSoldierTemplate::init resolves its four triggers against the active level ASM.
        static constexpr const char* triggerStates[]={"BigExplosion","FireMachineGunShake","HitShake","DieShake"};
        for(size_t i=0;i<cameraShakeStates.size();++i)cameraShakeStates[i]=data.animations->find(triggerStates[i]);
        explicitCameraShake.emplace(*data.animations);
    }
}
}
