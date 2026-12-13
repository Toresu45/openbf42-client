// SPDX-License-Identifier: GPL-3.0-or-later
#include "firearm_networkable151.hpp"
#include "network_bitstream.hpp"
#include <new>
namespace bf {
FirearmNetworkable151::FirearmNetworkable151(FreeCameraNetworkMemory& memory,ObjectNode& object,ObjectFirearmLife151& weapon)
    :VehiclePartNetworkable150(object),memory_(memory),weapon_(weapon),allocation_(memory.allocateObject(0x54)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
FirearmNetworkable151::~FirearmNetworkable151(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<FirearmNetworkable151> FirearmNetworkable151::attach(ObjectNode& object,const std::string& name,
    const ObjectFreeCameraNetworkServices& services,ObjectFirearmLife151& weapon){
    if(name.empty())return {};
    demand(bool(services.infoManager),"FireArms network initialization needs the declaration manager");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"FireArms network initialization needs the class registry");
    const auto factory=services.classInfo(classId);if(!factory)return {};
    demand(factory->classId==classId&&factory->factoryAddress==0x80b840&&services.memory,"Missing original FireArms network factory or pools");
    auto result=std::unique_ptr<FirearmNetworkable151>(new FirearmNetworkable151(*services.memory,object,weapon));
    result->state_.objectInterfacePublished=true;
    result->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    auto& seed=result->samples_->front();seed.active=weapon.magazines.empty()?0:weapon.magazines.front();
    seed.count=weapon.source.fire.magazines==-1?-1:int32_t(weapon.magazines.size());
    auto* info=services.infoManager();demand(info,"FireArms declaration manager disappeared during init");
    result->state_.info=info->getInfo(name);if(!result->state_.info)return {};
    result->state_.priority=result->state_.info->priority();return result;
}
uint32_t FirearmNetworkable151::read(net::NetworkBitReader& bits,Sample& sample)const{
    const auto& weapon=weapon_.linked?*weapon_.linked:weapon_;
    const auto& d=weapon.source.fire;
    auto readValue=[&](int maximum){
        // readUnsigned(0, templateValue+1), then subtract one. The width
        // includes the original extra representable value for power-of-two ranges.
        const uint32_t span=uint32_t(maximum)+2u;
        unsigned width=0;while(((uint64_t(1)<<width)-1)<span)++width;
        const uint32_t raw=bits.readUnsigned(width);
        return int32_t(raw-1u);
    };
    const uint32_t mask=bits.readUnsigned(2);
    if(mask&1)sample.active=readValue(d.magazineSize);
    if(mask&2){
        sample.count=readValue(d.magazines);
        if(d.magazines!=-1)demand(sample.count>=0&&int64_t(sample.count)<=int64_t(d.magazines)+1,
            "Invalid remote FireArms magazine count");
    }
    return mask;
}
void FirearmNetworkable151::validate(net::NetworkBitReader& bits)const{
    auto next=bits;Sample sample;read(next,sample);bits=next;
}
void FirearmNetworkable151::receive(net::NetworkBitReader& bits,float,bool initial){
    auto& weapon=weapon_.linked?*weapon_.linked:weapon_;
    const uint32_t count=(initial||state_.field1d)?0:state_.field24;
    const uint32_t previous=count?state_.baselineIndex:0;
    const uint32_t index=count?((previous+1)&15u):0;
    Sample sample=(*samples_)[previous];auto next=bits;auto mask=read(next,sample);
    if((mask&2)&&weapon.source.fire.magazines!=-1)weapon.magazines.resize(size_t(sample.count),weapon.source.fire.magazineSize);
    if((mask&1)&&weapon.source.fire.magazineSize!=-1&&sample.count>0){
        demand(!weapon.magazines.empty(),"FireArms received active rounds without a magazine");
        weapon.magazines.front()=sample.active;
        if(sample.active<1)weapon.emptyMagazine=true;else weapon.loadedMagazine=true;
    }
    state_.field1d=0;state_.field30=uint32_t(bits.position());
    if(!count)state_.field2c=0;else if(count==16)state_.field2c=(state_.field2c+1)&15;
    state_.field24=std::min(count+1,16u);state_.baselineIndex=index;(*samples_)[index]=sample;bits=next;
}
}
