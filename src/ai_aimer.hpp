// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene.hpp"
#include <optional>
#include <limits>
namespace bf {
// Original degree-trimmed stationary polynomial solver, constant coefficient first.
std::vector<float> originalAiAimerStationaryRoots(std::array<float,4>);
// Original Aimer state/trajectory solver. All positions and velocities are
// relative to the launch point. Timer arguments retain the IAITimer double
// register until an original single-precision instruction rounds it.
class AiAimer {
    V3 position_{},velocity_{};
    float sampleTime_=0,lastSampleTime_=0;
    uint32_t samples_=0;
    std::optional<float> verticalExtreme_; // constructor leaves +7c unwritten
public:
    float drag=0,gravity=0,speed=1;
    bool addTargetSample(V3 position,V3 velocity,double time);
    V3 predictedTargetPosition(double time)const;
    V3 impactPosition(V3 direction,double elapsed)const;
    // Closest nonnegative stationary point of the original relative trajectory.
    // False preserves outputs; callers must not consume an unwritten time.
    bool nearestImpactPoint(V3 direction,V3& impact,float& elapsed)const;
    // False may update predicted/verticalExtreme, but preserves direction and
    // impactTime except for the original final length-test failure. impactTime
    // is the absolute timestamp (queryTime+flight), NOT a flight duration.
    bool firingDirection(double queryTime,float quality,bool highArc,
        V3& direction,V3& predicted,float* impactTime=nullptr);
    uint32_t sampleCount()const{return samples_;}
    float sampleTime()const{return sampleTime_;}
    const std::optional<float>& verticalExtreme()const{return verticalExtreme_;}
};
}

#include "ai_infantry_fire.hpp"
#include "ai_infantry_fire_target.hpp"
#include "ai_mobile_runtime.hpp"
namespace bf {
// Actual ordinary infantry providers. Target lookup may return a genuinely
// observed Known generation; aiming uses its AI object's CURRENT transform
// for the stored local sight point, while direct fallback reads Information
// position. These are intentionally different original getters.
class AiServerVehiclePositions;
// BFEnvironment::hasIndirectLineOfFire0x67172c. One environment owns the
// retained solver; every query keeps its sample throttling, including queries
// from different bots in the same AI update.
struct AiIndirectLineServices {
    std::function<double()> time;
    std::function<float()> gravity;
    std::function<V3()> weaponPosition;
    std::function<bool(V3,V3,const std::array<ObjectNode*,3>&,bool,float,bool)> collideLine;
};
bool originalAiHasIndirectLineOfFire(AiAimer&,const AiWeaponTemplate&,V3 from,V3 to,
    const std::array<ObjectNode*,3>& excluded,const AiIndirectLineServices&);
struct AiAimServices {
    AiLiveInformationWorld* information=nullptr;
    AiSoldierArmament* armament=nullptr;
    AiSoldierControl* control=nullptr;
    AiSoldierMobile* mobile=nullptr;
    std::function<uint32_t()> currentHandle;
    std::function<const AiFireTargetInformation*(uint32_t)> resolve;
    std::function<bool(uint32_t)> primaryObject;
    std::function<uint32_t(uint32_t)> primaryHandle;
    std::function<const AiSpottedObject*(uint32_t)> spotted;
    std::function<double()> time;
    std::function<float()> gravity;
    // BAPAAimAt::correctAim mutates the actual per-bot FireCorrectionData.
    std::function<V3()> correctAim;
    // Entry's notification must apply FireCorrectionData byte6 internally.
    // Direct fallback still records direction when enabled. An absent ballistic
    // prediction leaves the per-bot predicted point at its last defined value.
    std::function<void(V3 direction,std::optional<V3> predictedWorld)> recordAim;
    std::function<void(float)> setHadPrecisionTime;
    AiServerVehiclePositions* station=nullptr;
};
class AiInfantryAimPlan:public AiPlanStatement {
    const std::optional<V3> fixedPoint_;
    AiAimServices services_;
    uint64_t controls_;
    std::optional<M4> aimerWorld_;
    V3 direction_{},predicted_{};
    std::optional<float> impactTime_;
    bool valid_=false;
    bool aim(V3&,const M4&,const AiWeaponTemplate&,V3 origin,V3 velocity);
protected:
    AiInfantryAimPlan(AiAimServices,uint32_t,V3,AiFireCondition,uint64_t,int,bool,std::optional<V3>);
public:
    const uint32_t target;
    const V3 offset;
    const bool allowUnspotted;
    AiFireCondition stop;
    AiAimer aimer;
    AiMouseLookErrors errors;
    unsigned id()const override{return 6;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
    bool valid()const{return valid_;}
    V3 lastDirection()const{return direction_;}
    V3 predictedPosition()const{return predicted_;}
    const std::optional<float>& impactTime()const{return impactTime_;}
    const std::optional<M4>& aimerTransformation()const{return aimerWorld_;}
    V3 impactPosition(double elapsed)const;
    const AiAimServices& services()const{return services_;}
};
class AiAimAtObjectPlan final:public AiInfantryAimPlan {
public:
    AiAimAtObjectPlan(AiAimServices,uint32_t target,V3 offset,AiFireCondition stop,
        uint64_t controls,int behavior,bool allowUnspotted=false);
};
class AiAimAtPointPlan final:public AiInfantryAimPlan {
public:
    AiAimAtPointPlan(AiAimServices,uint32_t precisionTarget,V3 point,AiFireCondition stop,uint64_t controls,int behavior);
};
// Shared mutable condition identity, matching BAPCConPrecision. The single-shot
// branch waits until its error stops improving; it is not an angle threshold.
class AiAimPrecision {
    std::shared_ptr<AiInfantryAimPlan> aim_;
    float previous_=std::numeric_limits<float>::max();
public:
    AiAimPrecision(std::shared_ptr<AiInfantryAimPlan>,float radius,bool singleShot);
    const float radiusSquared;
    const bool singleShot;
    bool evaluate();
    float previousErrorSquared()const{return previous_;}
};
AiFireCondition originalAiAimPrecision(std::shared_ptr<AiInfantryAimPlan>,float radius,bool singleShot);
class AiLookAtObjectPlan final:public AiPlanStatement {
    AiAimServices services_;
    uint64_t controls_;
public:
    AiLookAtObjectPlan(AiAimServices,uint32_t target,float tolerance,AiFireCondition stop,
        uint64_t controls,int behavior);
    const uint32_t target;const float tolerance;
    AiFireCondition stop;
    float yawError=0;
    V3 previousCameraForward={};
    const AiAimServices& services()const{return services_;}
    unsigned id()const override;
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
};
bool originalAiInfantryAimEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
void originalAiRegisterInfantryAimEntries(AiPlanInterpreter&,unsigned lod);
}
