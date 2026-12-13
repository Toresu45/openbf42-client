// SPDX-License-Identifier: GPL-3.0-or-later
#include "objective_networkable161.hpp"
#include "objective161.hpp"
#include "network_ghost.hpp"
#include "object_initialization.hpp"
#include "object_simple_owner136.hpp"
#include "skeletal_animation.hpp"
#include <cstring>
#include <new>
namespace bf {
ObjectiveNetworkable161::ObjectiveNetworkable161(ObjectSimpleOwner136& owner,FreeCameraNetworkMemory& memory):
    VehiclePartNetworkable150(owner.object()),owner_(owner),memory_(memory),allocation_(memory.allocateObject(0x50)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
ObjectiveNetworkable161::~ObjectiveNetworkable161(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<ObjectiveNetworkable161> ObjectiveNetworkable161::attach(ObjectSimpleOwner136& owner,const ObjectFreeCameraNetworkServices& services){
    const auto& name=owner.definition()->networkableInfo;
    if(name.empty())return {};
    demand(services.infoManager&&services.classInfo,"Objective requires its original network managers");
    if(!services.infoManager())return {};
    const auto factory=services.classInfo(classId);if(!factory)return {};
    demand(factory->classId==classId&&factory->factoryAddress==0x80b2d8&&services.memory,"Missing original Objective network factory or pools");
    auto out=std::unique_ptr<ObjectiveNetworkable161>(new ObjectiveNetworkable161(owner,*services.memory));
    out->state_.objectInterfacePublished=true;
    static_assert(sizeof(Ring)==0x140);
    out->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    auto& seed=out->samples_->front();
    auto& object=owner.object();
    const auto& pose=object.parent?object.relativeTransform():object.worldTransform();
    for(unsigned axis=0;axis<3;++axis)seed.position[axis]=pose.columns[3][axis];
    seed.completion=owner.initialObjectiveCompletion();
    auto* manager=services.infoManager();demand(manager,"Objective network info manager disappeared during construction");
    out->state_.info=manager->getInfo(name);if(!out->state_.info)return {};
    out->state_.priority=out->state_.info->priority();return out;
}
unsigned ObjectiveNetworkable161::read(net::NetworkBitReader& bits,Sample& sample){
    const auto mask=bits.readUnsigned(2);
    if(mask&1)for(auto& axis:sample.position){
        const auto raw=bits.readUnsigned(32);std::memcpy(&axis,&raw,sizeof axis);
        demand(std::isfinite(axis),"Nonfinite remote Objective position");
    }
    if(mask&2)sample.completion=net::readNetworkSignedNormalized(bits,5);
    return mask;
}
void ObjectiveNetworkable161::validate(net::NetworkBitReader& bits)const{
    auto next=bits;Sample sample;read(next,sample);bits=next;
}
void ObjectiveNetworkable161::receive(net::NetworkBitReader& bits,float time,bool initial){
    const auto count=initial||state_.field1d?0u:state_.field24;
    const auto previous=count?state_.baselineIndex:0u;
    const auto index=count?(previous+1)&15u:0u;
    auto next=bits;auto sample=(*samples_)[previous];const auto mask=read(next,sample);
    if(mask&1){
        const auto& current=object_.parent?object_.relativeTransform():object_.worldTransform();
        auto pose=skeletonQuaternionMatrix(originalFreeCameraNetworkQuaternion(current));
        for(unsigned axis=0;axis<3;++axis)pose.columns[3][axis]=sample.position[axis];
        if(object_.parent)originalSetObjectRelativeTransformation(object_,pose);else object_.setRootAbsoluteTransformation(pose);
    }
    if(mask&2)owner_.objective()->completion=sample.completion;
    sample.time=time;(*samples_)[index]=sample;
    state_.field30=uint32_t(bits.position());state_.field1d=0;
    if(!count)state_.field2c=0;else if(count==16)state_.field2c=(state_.field2c+1)&15u;
    state_.baselineIndex=index;state_.field24=std::min(count+1,16u);bits=next;
}
}
