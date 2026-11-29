// SPDX-License-Identifier: GPL-3.0-or-later
#include "kit_networkable152.hpp"
#include "network_bitstream.hpp"
#include "object_initialization.hpp"
#include "skeletal_animation.hpp"
#include <cstring>
#include <new>
namespace bf {
KitNetworkable152::KitNetworkable152(FreeCameraNetworkMemory& memory,ObjectNode& object,ObjectKitItem151& item,const ObjectKitTemplate151& definition)
    :VehiclePartNetworkable150(object),memory_(memory),item_(item),definition_(definition),allocation_(memory.allocateObject(0x50)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
KitNetworkable152::~KitNetworkable152(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<KitNetworkable152> KitNetworkable152::attach(ObjectNode& object,const std::string& name,
    const ObjectFreeCameraNetworkServices& services,ObjectKitItem151& item,const ObjectKitTemplate151& definition){
    if(name.empty())return {};
    demand(bool(services.infoManager),"Kit network construction requires its declaration manager");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Kit network construction requires its class registry");
    const auto factory=services.classInfo(classId);if(!factory)return {};
    demand(factory->classId==classId&&factory->factoryAddress==0x80bc1c&&services.memory,"Missing original Kit network factory or pools");
    auto result=std::unique_ptr<KitNetworkable152>(new KitNetworkable152(*services.memory,object,item,definition));
    result->state_.objectInterfacePublished=true;
    result->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    auto& seed=result->samples_->front();
    const auto& pose=object.parent?object.relativeTransform():object.worldTransform();
    for(unsigned i=0;i<3;++i)seed.position[i]=pose.columns[3][i];
    seed.owner=item.ownerId;seed.enabled=item.enabled;seed.team=item.team;
    const auto* manager=services.infoManager();demand(manager,"Kit declaration manager disappeared during initialization");
    result->state_.info=manager->getInfo(name);if(!result->state_.info)return {};
    result->state_.priority=result->state_.info->priority();return result;
}
unsigned KitNetworkable152::read(net::NetworkBitReader& bits,Sample& sample)const{
    const unsigned mask=bits.readUnsigned(4);
    if(mask&1)for(auto& axis:sample.position){
        const auto raw=bits.readUnsigned(32);std::memcpy(&axis,&raw,sizeof axis);
        demand(std::isfinite(axis),"Nonfinite remote kit position");
    }
    if(mask&2)sample.owner=int32_t(bits.readUnsigned(9))-1;
    if(mask&4)sample.enabled=bits.readBool();
    if(mask&8)sample.team=int32_t(bits.readUnsigned(4))-1;
    return mask;
}
void KitNetworkable152::validate(net::NetworkBitReader& bits)const{
    auto next=bits;Sample sample;read(next,sample);bits=next;
}
void KitNetworkable152::receive(net::NetworkBitReader& bits,float time,bool initial){
    const uint32_t count=(initial||state_.field1d||info()->predictionMode()==3)?0:state_.field24;
    const auto previous=count?state_.baselineIndex:0u;
    const auto index=count?((previous+1)&15u):0u;
    auto sample=(*samples_)[previous];auto next=bits;
    const auto mask=read(next,sample);
    if(mask&1){
        const auto& matrix=object_.parent?object_.relativeTransform():object_.worldTransform();
        auto pose=skeletonQuaternionMatrix(originalFreeCameraNetworkQuaternion(matrix));
        for(unsigned i=0;i<3;++i)pose.columns[3][i]=sample.position[i];
        if(object_.parent)originalSetObjectRelativeTransformation(object_,pose);else object_.setRootAbsoluteTransformation(pose);
    }
    if(mask&2)item_.ownerId=sample.owner;
    if((mask&4)&&item_.enabled!=sample.enabled){
        item_.enabled=sample.enabled;
        if(sample.enabled){object_.updateFlags(0,1);object_.updateFrequencyType=0;}
        else object_.updateFlags(1,0);
    }
    // Keep the wire sample even when Item::setTeam leaves the live item unchanged.
    if((mask&8)&&definition_.teamChange.value_or(false))item_.team=sample.team;
    sample.time=time;(*samples_)[index]=sample;
    state_.field30=uint32_t(bits.position());state_.field1d=0;
    if(!count)state_.field2c=0;else if(count==16)state_.field2c=(state_.field2c+1)&15;
    state_.baselineIndex=index;state_.field24=std::min(count+1,16u);bits=next;
}
}
