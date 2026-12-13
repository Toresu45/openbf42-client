// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_firearm_life151.hpp"
#include "object_simple_owner136.hpp"
namespace bf {
ObjectFirearmLife151& ObjectFirearmLife151::timerOwner(){
    // The four FireArms get-time methods recurse through +0x2a8 until the
    // first unlinked firearm. Reject a cyclic mod link without limiting depth.
    auto* owner=this;
    auto* fast=this;
    while(owner->linked){
        owner=owner->linked;
        fast=fast&&fast->linked?fast->linked->linked:nullptr;
        demand(fast!=owner,"Cyclic FireArms timer link");
    }
    return *owner;
}
int ObjectFirearmLife151::totalAmmo()const{
    if(source.fire.magazines==-1||(!magazines.empty()&&magazines.front()==-1))return -1;
    uint32_t sum=0;for(int n:magazines)sum+=uint32_t(n);return int32_t(sum);
}
void ObjectFirearmLife151::construct(bool hand,const ObjectSimpleServices136& services,
    const std::shared_ptr<ObjectConstructionSoundObject>& sound){
    const auto& fire=source.fire;
    soundObject=sound;projectileRandom=services.random;mountedSoundRandom=services.soldierAnimationRandom;
    magazines=originalFirearmMagazines(fire,fire.weaponLink);
    demand(!magazines.empty(),"FireArms getTotalAmmo requires an active magazine");
    initialAmmo=totalAmmo();
    demand(services.projectile.findTemplate&&services.precacheWeaponDependency,"FireArms requires the level template manager");
    const std::string* names[]={&fire.projectile,&fire.projectile2,&fire.tracer,&fire.visibleDummy,&source.visibleBarrel};
    for(size_t i=0;i<dependencies.size();++i)dependencies[i]=services.projectile.findTemplate(*names[i]);
    for(auto index:{0,1,2,4,3})if(dependencies[index])services.precacheWeaponDependency(dependencies[index]);
    if(dependencies[0]&&!dependencies[0]->pco&&!dependencies[0]->networkableInfo.empty()){
        demand(bool(services.effects.hasGameServer),"FireArms projectile pool requires a server lookup");
        demand(!services.effects.hasGameServer(),"FireArms server projectile pool requires its authoritative object owner");
    }
    fireDelay=fire.fireDelay;
    if(sound){demand(bool(sound->stop),"FireArms requires its constructed sound object");sound->stop();}
    firePeriod=1.f/fire.roundsPerSecond;deviation=fire.minimumDeviation;
    demand(services.random,"FireArms tracer construction requires the shared random stream");
    tracerCountdown=originalFirearmTracerInterval(fire,*services.random);
    if(hand){
        handHeld=true;messageLocked=true;itemType=source.itemType;
        demand(bool(services.exactTime),"HandFireArms requires the application exact-time clock");
        constructedAt=float(services.exactTime());disabledAt=constructedAt;
    }
}
void ObjectFirearmLife151::initialize(ObjectNode& object,const ObjectSimpleServices136& services){
    const auto& muzzles=source.fire.muzzles;
    auto createParts=[&](std::vector<ObjectNode*>& parts,const std::shared_ptr<const ObjectTemplateDeclaration>& definition,bool dummy){
        if(!definition||!parts.empty())return;
        const size_t count=muzzles.empty()&&dummy?1:muzzles.size();
        if(!count)return;
        const auto& hierarchy=services.bundleChildren;
        demand(services.createWeaponChild&&hierarchy.addChild&&hierarchy.setRelative&&hierarchy.initialize,
            "Visible firearm children require the actual object factory and hierarchy");
        for(size_t i=0;i<count;++i){
            auto* child=services.createWeaponChild(definition);if(!child)continue;
            parts.push_back(child);hierarchy.addChild(object,*child);
            auto pose=matrix_identity_float4x4;
            if(!muzzles.empty())pose.columns[3].xyz=muzzles[i].position;
            hierarchy.setRelative(*child,pose);hierarchy.initialize(*child);
            if(dummy)child->updateFlags(2);
        }
    };
    createParts(dummies,dependencies[3],true);createParts(barrels,dependencies[4],false);
    if(handHeld)for(auto* child=object.child(*services.traversal);child;child=child->sibling){
        if(child->templateClass==0x9494){secondary=child;break;}
    }
}
}
