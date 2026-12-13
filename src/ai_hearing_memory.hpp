// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
#include <simd/simd.h>
#include <functional>
#include <list>
namespace bf {
// Concrete Information component boundaries, not a substituted can-hear
// predicate. Template reads refer to the actual AIObjectMobile declaration;
// speed/radius belong to the resolved Real or Known Mobile Information.
struct AiHearingMobile {
    std::function<const AiMobileProperty&()> objectTemplate;
    std::function<float()> speedMagnitude,soundSphereRadius;
};
struct AiHearingWeapon {
    std::function<float()> timeOfFiring,soundSphereRadius;
};
struct AiHearingInformation {
    uint32_t handle=UINT32_MAX,types=0;
    const AiHearingMobile* mobile=nullptr;
    std::function<simd::float3()> position,actualObjectPosition;
    std::function<int()> actualSoldierPose; // AI poses 1 standing, 2 crouched, 3 prone
    // Absent callback means absent Armament Information. A present callback
    // may return no last-fired weapon, as the original IPIArmament may do.
    std::function<std::optional<AiHearingWeapon>()> lastFiredWeapon;
    // Information virtual+0x10; must use the actual confidence overload.
    std::function<void(double,float)> setConfidenceTime;
};
struct AiHearingServices {
    std::function<const AiHearingInformation*(uint32_t)> resolve;
    std::function<const AiHearingInformation*()> currentInformation;
    std::function<double()> aiTime,cpuTime;
    std::function<float()> lastFireTime; // BotMain+148, actual event_firing state
    std::function<float()> sharedUniform; // shared ref2::Rand; never private/reseeded
};
// BotMain::soundPerceptionCalculation0x6fcb4c. Listener Information position
// and emitter ACTUAL object position are deliberately different providers.
bool originalAiSoundPerception(const AiHearingInformation& emitter,const AiHearingServices&);
struct AiSoundEmittingObject {
    uint32_t information=UINT32_MAX;
    simd::float3 position{};
    bool heard=false;
    float time=0;
};
class AiBotHearingMemory {
    struct Entry {float time;AiSoundEmittingObject* record;};
    std::map<uint32_t,std::unique_ptr<AiSoundEmittingObject>> records_;
    std::list<Entry> queue_;
    std::vector<const AiSoundEmittingObject*> published_;
public:
    AiBotHearingMemory()=default;
    AiBotHearingMemory(const AiBotHearingMemory&)=delete;
    AiBotHearingMemory& operator=(const AiBotHearingMemory&)=delete;
    // Original event_soundEmitter0x6fd040. Returns whether it created a record
    // for diagnostics; repeated events do not refresh or requeue that record.
    bool soundEmitter(uint32_t,const AiHearingServices&);
    // Original updateHearingMemory0x6fd82c. Strict double CPU deadline, initial
    // queue-size ceiling and insertion-order rotation. Returned count is only
    // diagnostic. BotManager event broadcasting/scheduling remains external.
    size_t update(double budget,const AiHearingServices&);
    const AiSoundEmittingObject* find(uint32_t)const;
    size_t size()const{return records_.size();}
    std::vector<uint32_t> revisitOrder()const;
    std::vector<float> revisitTimes()const;
    // Rebuilt after EACH update, including zero budget; not updated by event.
    // Pointers remain valid until a later update removes the corresponding
    // record. Includes lost records until original expiry/removal.
    const std::vector<const AiSoundEmittingObject*>& published()const{return published_;}
};
}
