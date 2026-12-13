// SPDX-License-Identifier: GPL-3.0-or-later
#include "rotational_networkable150.hpp"
#include "network_ghost.hpp"
#include "object_initialization.hpp"
#include "scene.hpp"
#include <cmath>
#include <new>
namespace bf {
RotationalNetworkable150::RotationalNetworkable150(FreeCameraNetworkMemory& memory,ObjectNode& obj,
        ObjectRotationalConstruction149& rotation,const ObjectRotationalTemplate149& def)
    :VehiclePartNetworkable150(obj),memory_(memory),rotation_(rotation),definition_(def),
     authored_(obj.parent?obj.relativeTransform():matrix_identity_float4x4){
    allocation_=memory.allocateObject(0x54);state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
RotationalNetworkable150::~RotationalNetworkable150(){
    if(samples_){samples_->~Ring();memory_.releaseUpdate(reinterpret_cast<uint8_t*>(samples_));}
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
std::unique_ptr<RotationalNetworkable150> RotationalNetworkable150::attach(ObjectNode& obj,const std::string& name,
        const ObjectFreeCameraNetworkServices& services,ObjectRotationalConstruction149& rotation,const ObjectRotationalTemplate149& def){
    if(name.empty())return {};
    demand(bool(services.infoManager),"Rotational network initialization requires its declaration manager");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Rotational network initialization requires the class lookup");
    auto registered=services.classInfo(classId);if(!registered)return {};
    demand(registered->classId==classId&&registered->factoryAddress==0x80c6e8,"Unrecognized rotational network factory");
    demand(services.memory,"Rotational network initialization requires the shared pools");
    auto result=std::unique_ptr<RotationalNetworkable150>(new RotationalNetworkable150(*services.memory,obj,rotation,def));
    result->state_.objectInterfacePublished=true;
    static_assert(sizeof(Sample)==0x2c);
    result->samples_=new(services.memory->allocateUpdate(sizeof(Ring))) Ring{};
    auto& initial=result->samples_->front();initial.pitchExcess=rotation.excess.y;
    for(unsigned i=0;i<3;++i){
        initial.angles[i]=rotation.angles[i];initial.speeds[i]=rotation.speeds[i];
        if(def.input[i]!=55){
            result->enabled_|=1u<<i;
            if(!def.automaticReset)result->enabled_|=8u<<i;
        }
    }
    if(def.rememberExcess)result->enabled_|=64;
    auto* manager=services.infoManager();demand(manager,"Rotational declaration manager vanished during initialization");
    result->state_.info=manager->getInfo(name);if(!result->state_.info)return {};
    result->state_.priority=result->state_.info->priority();
    return result;
}
unsigned RotationalNetworkable150::read(net::NetworkBitReader& bits,Sample& sample)const{
    const auto mask=bits.readUnsigned(7);
    for(unsigned i=0;i<3;++i)if(mask&(1u<<i))sample.angles[i]=180.f*net::readNetworkSignedNormalized(bits,16);
    for(unsigned i=0;i<3;++i)if(mask&(8u<<i))
        sample.speeds[i]=(16.f*std::fabs(definition_.maximumSpeed[i]))*net::readNetworkSignedNormalized(bits,16);
    if(mask&64)sample.pitchExcess=41.f*net::readNetworkSignedNormalized(bits,16);
    for(auto& value:sample.angles)if(std::fabs(value)<.001f)value=0;
    for(auto& value:sample.speeds)if(std::fabs(value)<.001f)value=0;
    if(std::fabs(sample.pitchExcess)<.001f)sample.pitchExcess=0;
    return mask;
}
void RotationalNetworkable150::validate(net::NetworkBitReader& bits)const{Sample decoded{};read(bits,decoded);}
void RotationalNetworkable150::setPose(const std::array<float,3>& angles,const std::array<float,3>& speeds){
    for(unsigned i=0;i<3;++i){rotation_.angles[i]=angles[i];rotation_.speeds[i]=speeds[i];}
    auto transformed=originalMatrixMultiply(originalMatrixMultiply(placementTransform(definition_.pivot,V3{0,0,0}),
        placementTransform(V3{0,0,0},rotation_.angles)),authored_);
    originalSetObjectRelativeTransformation(object_,transformed);
}
void RotationalNetworkable150::receive(net::NetworkBitReader& bits,float time,bool initial){
    const auto start=bits.position();initial=initial||state_.field1d||info()->predictionMode()==3;
    const unsigned count=initial?0u:state_.field24;
    const unsigned index=count?((state_.baselineIndex+1u)&15u):0u;
    auto decoded=samples_->at(count?state_.baselineIndex:0);
    auto next=bits;const auto mask=read(next,decoded);decoded.time=time;
    state_.field30=uint32_t(start);state_.field1d=0;
    state_.field24=std::min(count+1u,16u);state_.baselineIndex=index;
    if(!count)state_.field2c=0;
    else if(count==16)state_.field2c=(state_.field2c+1u)&15u;
    samples_->at(index)=decoded;
    if(initial){
        for(unsigned i=0;i<3;++i)rotation_.field13c[i]=decoded.field20[i];
        if(mask&64)rotation_.excess.y=decoded.pitchExcess;
        setPose(decoded.angles,decoded.speeds);
    }
    bits=next;
}
void RotationalNetworkable150::predict(float time,uint32_t interpolation,uint32_t extrapolation){
    if(state_.field1d)return;
    const int mode=info()->predictionMode();
    if(mode!=0&&mode!=1)return;
    const Sample& last=samples_->at(state_.baselineIndex);
    if(mode==0){setPose(last.angles,last.speeds);return;}
    const float target=time-float(interpolation);
    const auto count=state_.field24;
    const auto first=state_.field2c;
    auto angles=last.angles,speeds=last.speeds;
    if(target>last.time){
        const float ahead=target-last.time;
        if(ahead<=float(extrapolation)){
            // Retail 0x76194 uses (oldest+count-1)&15 for its comparison
            // sample. This is the newest slot in a normally populated ring.
            const auto& compared=samples_->at((first+count-1u)&15u);
            const float duration=count>1?last.time-compared.time:0.f;
            if(duration==0&&extrapolation==0){setPose(angles,speeds);return;}
            const float ratio=ahead/(duration==0?float(extrapolation):duration);
            for(unsigned i=0;i<3;++i){
                if(count>1){
                    speeds[i]=last.speeds[i]+(last.speeds[i]-compared.speeds[i])*ratio;
                    angles[i]=last.angles[i]+(last.angles[i]-compared.angles[i])*ratio;
                }else {angles[i]=last.angles[i]+last.speeds[i]*ratio;speeds[i]=rotation_.speeds[i];}
            }
        }
    }else if(count>1&&target>=samples_->at(first).time){
        for(unsigned n=1;n<count;++n){
            const auto& newer=samples_->at((first+n)&15u);if(target>newer.time)continue;
            const auto& older=samples_->at((first+n-1u)&15u);
            const float span=newer.time-older.time;
            if(span>0&&span<500){
                const float ratio=span<=1.f?1.f:(target-older.time)/span;
                const auto blend=[ratio](float oldValue,float newValue){
                    float left=oldValue,right=newValue;
                    if(std::fabs(right-left)>180.f){
                        if(left<0)left+=360.f;
                        if(right<0)right+=360.f;
                    }
                    const float delta=(right-left)*ratio;
                    return oldValue+delta;
                };
                for(unsigned i=0;i<3;++i){
                    speeds[i]=blend(older.speeds[i],newer.speeds[i]);
                    angles[i]=blend(older.angles[i],newer.angles[i]);
                }
            }
            break;
        }
    }
    setPose(angles,speeds);
}
}
