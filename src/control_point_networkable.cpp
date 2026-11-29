// SPDX-License-Identifier: GPL-3.0-or-later
#include "control_point_networkable.hpp"
#include "object_simple_owner136.hpp"
#include "network_bitstream.hpp"
#include <new>
namespace bf {
ControlPointNetworkable::ControlPointNetworkable(ObjectSimpleOwner136& owner,FreeCameraNetworkMemory& memory):
    VehiclePartNetworkable150(owner.object()),owner_(owner),memory_(memory){
    allocation_=memory.allocateObject(0x54);
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
ControlPointNetworkable::~ControlPointNetworkable(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<ControlPointNetworkable> ControlPointNetworkable::attach(ObjectSimpleOwner136& owner,const ObjectFreeCameraNetworkServices& services){
    const auto& name=owner.definition()->networkableInfo;
    if(name.empty())return {};
    demand(bool(services.infoManager),"ControlPoint requires its network declaration manager");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"ControlPoint requires its original network class registry");
    const auto factory=services.classInfo(classId);if(!factory)return {};
    demand(factory->classId==classId&&factory->factoryAddress==0x80b6b4&&services.memory,"Missing original ControlPoint factory or memory pools");
    auto out=std::unique_ptr<ControlPointNetworkable>(new ControlPointNetworkable(owner,*services.memory));
    const auto* point=owner.controlPoint();demand(point,"Missing constructed point for network component");
    out->state_.objectInterfacePublished=true;
    static_assert(sizeof(Ring)==0x80);
    out->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    out->samples_->front()={point->team,point->enabled};
    auto* manager=services.infoManager();demand(manager,"ControlPoint network manager vanished during construction");
    out->state_.info=manager->getInfo(name);if(!out->state_.info)return {};
    out->state_.priority=out->state_.info->priority();return out;
}
uint32_t ControlPointNetworkable::read(net::NetworkBitReader& bits,Sample& sample){
    const uint32_t mask=bits.readUnsigned(2);
    if(mask&1)sample.team=bits.readSigned(4);
    if(mask&2)sample.enabled=bits.readBool();
    return mask;
}
void ControlPointNetworkable::validate(net::NetworkBitReader& bits)const{Sample sample;read(bits,sample);}
void ControlPointNetworkable::receive(net::NetworkBitReader& bits,float,bool initial){
    auto next=bits;
    const uint32_t count=initial||state_.field1d?0:state_.field24;
    const uint32_t previous=count?state_.baselineIndex:0;
    const uint32_t index=count?(previous+1)&15:0;
    auto sample=samples_->at(previous);
    const auto mask=read(next,sample);
    if(mask&1)owner_.setControlPointTeam(sample.team);
    if(mask&2)owner_.controlPoint()->enabled=sample.enabled;
    samples_->at(index)=sample;
    state_.field30=uint32_t(bits.position());state_.field1d=0;
    if(!count)state_.field2c=0;else if(count==16)state_.field2c=(state_.field2c+1)&15;
    state_.field24=std::min(count+1,16u);state_.baselineIndex=index;bits=next;
}
}
