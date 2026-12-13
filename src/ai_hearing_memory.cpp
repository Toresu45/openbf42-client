// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_hearing_memory.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float elapsed(double now,float previous){return float(now-double(previous));}
const AiMobileProperty& properties(const AiHearingMobile& mobile){
    demand(bool(mobile.objectTemplate),"Hearing requires actual AIObjectMobile template");return mobile.objectTemplate();
}
}
bool originalAiSoundPerception(const AiHearingInformation& emitter,const AiHearingServices& services){
    demand(bool(services.currentInformation),"Hearing requires current Information resolution");
    const auto* own=services.currentInformation();demand(own,"Hearing current Information is unavailable");
    float maximumProbability=.15f,minimumProbability=.01f,movementFactor=0;
    if(own->mobile){
        maximumProbability=properties(*own->mobile).hearingProbability[1];
        minimumProbability=properties(*own->mobile).hearingProbability[0];
        const float maximumSpeed=properties(*own->mobile).maxSpeed;
        demand(bool(own->mobile->speedMagnitude),"Hearing requires actual listener Mobile speed");
        const float ratio=own->mobile->speedMagnitude()/maximumSpeed;
        // 6fcc80..90 selects MAX(1,ratio), including the unordered branch.
        // It is not a clamped speed fraction; changing it reverses behavior.
        movementFactor=1.f>=ratio?1.f:ratio;
    }
    demand(own->position&&emitter.actualObjectPosition,"Hearing requires observed listener and actual emitter positions");
    const auto a=own->position();const auto b=emitter.actualObjectPosition();
    const float y=a.y-b.y,x=a.x-b.x,z=a.z-b.z;
    const float distance=float(std::sqrt(double(std::fma(z,z,std::fma(x,x,y*y)))));
    const auto threshold=[&](float radius){
        const float t=distance/radius;
        const float interpolation=std::fma(minimumProbability,1.f-t,maximumProbability*t);
        // Original fsub/fmul here are DOUBLE, following single interpolation.
        return double(interpolation)*(1.-double(movementFactor));
    };
    if(emitter.lastFiredWeapon){
        const auto weapon=emitter.lastFiredWeapon();
        if(weapon){
            demand(weapon->timeOfFiring&&services.aiTime,"Hearing requires actual weapon firing time and AI timer");
            const float firedAt=weapon->timeOfFiring();
            // bge skips the weapon branch; an unordered comparison does not.
            if(!(elapsed(services.aiTime(),firedAt)>=3.f)){
                demand(bool(weapon->soundSphereRadius),"Hearing requires actual IWeapon sound radius");
                const float radius=weapon->soundSphereRadius();
                if(distance<=radius){
                    const double probability=threshold(radius);
                    demand(bool(services.sharedUniform),"Hearing requires shared ref2::Rand stream");
                    const float uniform=services.sharedUniform();
                    // 6fce94 is bge, unlike the ordered LT movement result.
                    if(!(probability>=double(uniform)))return true;
                }
            }
        }
    }
    if(!emitter.mobile)return false;
    if(emitter.types&0x400000u){
        demand(bool(emitter.actualSoldierPose),"Hearing requires actual emitter soldier pose");
        const int pose=emitter.actualSoldierPose();if(pose<4&&pose>=2)return false;
    }
    demand(bool(emitter.mobile->soundSphereRadius),"Hearing requires actual emitter Mobile sound radius");
    if(!(distance<=emitter.mobile->soundSphereRadius()))return false;
    // Admission used current radius; interpolation uses AUTHORED maximum.
    const double probability=threshold(properties(*emitter.mobile).soundSphereRadius[1]);
    demand(bool(services.sharedUniform),"Hearing requires shared ref2::Rand stream");
    return probability<double(services.sharedUniform());
}
bool AiBotHearingMemory::soundEmitter(uint32_t handle,const AiHearingServices& services){
    demand(services.aiTime&&services.lastFireTime,"Sound event requires AI timer and actual last-fire state");
    const double now=services.aiTime();if(elapsed(now,services.lastFireTime())<3.f)return false;
    demand(bool(services.resolve),"Sound event requires actual Information generation lookup");
    const auto* info=services.resolve(handle);if(!info)return false;
    demand(info->handle==handle,"Sound event resolved a different Information generation");
    if(!info->mobile)return false;
    auto inserted=records_.emplace(handle,nullptr);if(!inserted.second)return false;
    try {
        if(!originalAiSoundPerception(*info,services)){records_.erase(inserted.first);return false;}
        demand(info->actualObjectPosition&&info->setConfidenceTime,"Sound event requires actual position/confidence observation");
        auto record=std::make_unique<AiSoundEmittingObject>();record->information=handle;
        record->position=info->actualObjectPosition();record->heard=true;
        record->time=float(services.aiTime());
        info->setConfidenceTime(services.aiTime(),.5f);
        const float queued=float(services.aiTime());
        queue_.push_back({queued,record.get()});inserted.first->second=std::move(record);
    }catch(...){records_.erase(inserted.first);throw;}
    return true;
}
size_t AiBotHearingMemory::update(double budget,const AiHearingServices& services){
    demand(services.cpuTime&&services.aiTime&&services.lastFireTime,"Hearing update requires original CPU/AI timers and last-fire state");
    const double deadline=budget+services.cpuTime();const size_t initialCount=queue_.size();
    const double now=services.aiTime();const bool suppressed=elapsed(now,services.lastFireTime())<3.f;
    size_t processed=0;
    for(;processed<initialCount;++processed){
        if(!(deadline>services.cpuTime()))break;
        demand(bool(services.resolve),"Hearing update requires actual Information generation lookup");
        // Keep detached storage until completion so rejected native providers
        // do not corrupt the queue. Retail removes/reallocates its list node.
        std::list<Entry> detached;detached.splice(detached.end(),queue_,queue_.begin());
        auto* record=detached.front().record;const uint32_t handle=record->information;
        try {
            const auto* info=services.resolve(handle);
            if(!info){records_.erase(handle);continue;}
            demand(info->handle==handle,"Hearing update resolved a different Information generation");
            bool retained=true;
            if(!suppressed&&originalAiSoundPerception(*info,services)){
                demand(info->actualObjectPosition&&info->setConfidenceTime,"Hearing update requires actual position/confidence observation");
                record->heard=true;record->time=float(services.aiTime());
                record->position=info->actualObjectPosition();
                info->setConfidenceTime(services.aiTime(),.5f);
            }else if(record->heard){
                record->heard=false;record->time=float(services.aiTime());
            }else retained=elapsed(services.aiTime(),record->time)<=30.f;
            if(retained){detached.front().time=float(services.aiTime());queue_.splice(queue_.end(),detached);}
            else records_.erase(handle);
        }catch(...){queue_.splice(queue_.begin(),detached);throw;}
    }
    published_.clear();published_.reserve(queue_.size());
    for(const auto& entry:queue_)published_.push_back(entry.record);
    return processed;
}
const AiSoundEmittingObject* AiBotHearingMemory::find(uint32_t h)const{
    const auto found=records_.find(h);return found==records_.end()?nullptr:found->second.get();
}
std::vector<uint32_t> AiBotHearingMemory::revisitOrder()const{
    std::vector<uint32_t> result;result.reserve(queue_.size());for(const auto& entry:queue_)result.push_back(entry.record->information);return result;
}
std::vector<float> AiBotHearingMemory::revisitTimes()const{
    std::vector<float> result;result.reserve(queue_.size());for(const auto& entry:queue_)result.push_back(entry.time);return result;
}
}
