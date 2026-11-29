// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine_networkable150.hpp"
#include "network_ghost.hpp"
#include <cmath>
#include <new>
namespace bf {
static_assert(sizeof(EngineNetworkable150::Sample)==0x28);
EngineNetworkable150::EngineNetworkable150(FreeCameraNetworkMemory& memory,ObjectNode& object,CarEngine& drive,
    ObjectRotationalConstruction149& rotation,const ObjectRotationalTemplate149& definition)
    :VehiclePartNetworkable150(object),memory_(memory),drive_(drive),rotation_(rotation),definition_(definition){
    allocation_=memory_.allocateObject(0x58);
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
EngineNetworkable150::~EngineNetworkable150(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<EngineNetworkable150> EngineNetworkable150::attach(ObjectNode& object,const std::string& name,
    const ObjectFreeCameraNetworkServices& services,CarEngine& drive,ObjectRotationalConstruction149& rotation,
    const ObjectRotationalTemplate149& definition){
    if(name.empty())return {};
    demand(bool(services.infoManager),"Engine network initialization requires its declaration manager binding");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Engine network initialization requires the original class lookup");
    auto registered=services.classInfo(classId);if(!registered)return {};
    demand(registered->classId==classId&&registered->factoryAddress==0x80b528,"Unrecognized original Engine network factory");
    demand(services.memory,"Engine network initialization requires the shared game pools");
    auto result=std::unique_ptr<EngineNetworkable150>(new EngineNetworkable150(*services.memory,object,drive,rotation,definition));
    result->state_.objectInterfacePublished=true;
    result->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    auto* manager=services.infoManager();demand(manager,"Engine declaration manager vanished during initialization");
    result->state_.info=manager->getInfo(name);if(!result->state_.info)return {};
    result->state_.priority=result->state_.info->priority();
    return result;
}
unsigned EngineNetworkable150::read(net::NetworkBitReader& bits,Sample& sample)const{
    const auto mask=bits.readUnsigned(10);
    if(mask&1)sample.running=bits.readBool();
    if(mask&2)sample.disabled=bits.readBool();
    if(mask&4)sample.braking=bits.readBool();
    if(mask&8){
        unsigned width=0;while(((1u<<width)-1u)<drive_.settings.gears+1u)++width;
        sample.gear=bits.readUnsigned(width);
        demand(sample.gear<=drive_.settings.gears,"Received engine gear exceeds the authored transmission range");
    }
    const auto angleRange=[this](unsigned axis){return 1.25f*std::max(std::fabs(definition_.minimum[axis]),std::fabs(definition_.maximum[axis]));};
    if(mask&16)sample.rollAngle=net::readNetworkSignedNormalized(bits,16)*angleRange(2);
    if(mask&32)sample.yawAngle=net::readNetworkSignedNormalized(bits,16)*angleRange(0);
    if(mask&64)sample.rollSpeed=net::readNetworkSignedNormalized(bits,16)*angleRange(2);
    if(mask&128)sample.rpm=net::readNetworkSignedNormalized(bits,12)*1.25f;
    if(mask&256)sample.turn=net::readNetworkSignedNormalized(bits,12)*1.25f;
    if(mask&512)sample.feedback=net::readNetworkSignedNormalized(bits,12)*1.25f;
    bits.readUnsigned(32); // Sender's diagnostic sequence is consumed and discarded.
    return mask;
}
void EngineNetworkable150::validate(net::NetworkBitReader& bits)const{Sample decoded;read(bits,decoded);}
void EngineNetworkable150::apply(unsigned mask,const Sample& sample){
    if(mask&1)drive_.running=sample.running;
    if(mask&2)drive_.disabled=sample.disabled;
    if(mask&4)drive_.braking=sample.braking;
    if(mask&8)drive_.gear=sample.gear;
    if(mask&48){
        rotation_.angles={sample.yawAngle,0,sample.rollAngle};
        drive_.yaw.angle=sample.yawAngle;drive_.pitch.angle=0;drive_.settings.throttle.angle=sample.rollAngle;
    }
    if(mask&64){
        rotation_.speeds={0,0,sample.rollSpeed};
        drive_.yaw.speed=drive_.pitch.speed=0;drive_.settings.throttle.speed=sample.rollSpeed;
    }
    if(mask&128)drive_.rpm=sample.rpm;
    if(mask&256)drive_.normalizedYaw=sample.turn;
    if(mask&512)drive_.feedback=sample.feedback;
}
void EngineNetworkable150::receive(net::NetworkBitReader& bits,float time,bool initial){
    const auto start=bits.position();
    const bool reset=initial||state_.field1d||info()->predictionMode()==3;
    const auto count=reset?0u:state_.field24;
    const auto index=count?((state_.baselineIndex+1)&15u):0u;
    auto decoded=samples_->at(count?state_.baselineIndex:0);
    auto next=bits;const auto mask=read(next,decoded);
    decoded.time=time;
    state_.field30=uint32_t(start);state_.field1d=0;
    state_.field24=std::min(count+1u,16u);state_.baselineIndex=index;
    if(!count)state_.field2c=0;
    else if(count==16)state_.field2c=(state_.field2c+1)&15u;
    samples_->at(index)=decoded;
    apply(mask,decoded);bits=next;
}
void EngineNetworkable150::predict(float,uint32_t,uint32_t){
    // 6ab88 reapplies the latest sample independently of time. The live
    // feedback accumulator (+0xa4) is written only by receive bit 9.
    if(!state_.field1d)apply(0x1ff,current());
}
}
