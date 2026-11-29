// SPDX-License-Identifier: GPL-3.0-or-later
#include "spring_networkable151.hpp"
#include "network_ghost.hpp"
#include <new>
namespace bf {
SpringNetworkable151::SpringNetworkable151(FreeCameraNetworkMemory& memory,ObjectNode& object,ObjectSpring151& spring)
    :VehiclePartNetworkable150(object),memory_(memory),spring_(spring),allocation_(memory.allocateObject(0x50)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
SpringNetworkable151::~SpringNetworkable151(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<SpringNetworkable151> SpringNetworkable151::attach(ObjectNode& object,const std::string& name,
    const ObjectFreeCameraNetworkServices& services,ObjectSpring151& spring){
    if(name.empty())return {};
    demand(bool(services.infoManager),"Spring network initialization requires its declaration manager");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Spring networking requires the registered factory");
    auto factory=services.classInfo(classId);if(!factory)return {};
    demand(factory->classId==classId&&factory->factoryAddress==0x80c30c&&services.memory,"Missing original Spring network factory or pools");
    auto result=std::unique_ptr<SpringNetworkable151>(new SpringNetworkable151(*services.memory,object,spring));
    result->state_.objectInterfacePublished=true;
    result->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    // init calls updateStateMask once before binding the declared info.
    result->state_.baselineIndex=1;
    auto& seed=result->samples_->at(1);
    auto p=object.parent?object.relativeTransform().columns[3].xyz:object.worldPosition();
    auto error=spring.suspension.previousError;
    seed.position={p.x,p.y,p.z};seed.error={error.x,error.y,error.z};seed.wheelSpeed=spring.wheelSpeed;
    result->hasWheelSpeed_.set(1);
    auto* manager=services.infoManager();demand(manager,"Spring declaration manager vanished during initialization");
    result->state_.info=manager->getInfo(name);if(!result->state_.info)return {};
    result->state_.priority=result->state_.info->priority();return result;
}
bool SpringNetworkable151::read(net::NetworkBitReader& bits,Sample& value){
    if(!bits.readBool())return false;
    value.position=net::readNetworkHighCompressedVector(bits,{},.002f);
    value.error=net::readNetworkHighCompressedVector(bits,{},.002f);
    return true;
}
void SpringNetworkable151::validate(net::NetworkBitReader& bits)const{
    auto next=bits;Sample value;read(next,value);bits=next;
}
void SpringNetworkable151::receive(net::NetworkBitReader& bits,float time,bool initial){
    const bool reset=initial||state_.field1d||info()->predictionMode()==3;
    unsigned count=reset?0u:state_.field24;
    unsigned previous=count?state_.baselineIndex:0u;
    unsigned index=count?((previous+1)&15u):0u;
    auto sample=samples_->at(previous);auto next=bits;
    const bool changed=read(next,sample);
    sample.time=time;
    if(!count)state_.field2c=0;else if(count==16)state_.field2c=(state_.field2c+1)&15u;
    state_.field1d=0;state_.field30=uint32_t(bits.position());
    state_.baselineIndex=index;state_.field24=std::min(count+1u,16u);
    samples_->at(index)=sample;hasWheelSpeed_[index]=hasWheelSpeed_[previous];
    if(reset&&changed){ // globalUseSpringFix (0x8f6740) is enabled in retail.
        if(object_.parent){
            object_.relative.columns[3].xyz={sample.position[0],sample.position[1],sample.position[2]};
            object_.updatePoseFlags(0x00500020);
        }
        spring_.suspension.previousError={sample.error[0],sample.error[1],sample.error[2]};
        // The sender never transmits +0x20. On an unseeded pool slot the
        // original reads stale storage. Keep the actual wheel speed in that case.
        if(hasWheelSpeed_[index])spring_.wheelSpeed=sample.wheelSpeed;
    }
    bits=next;
}
}
