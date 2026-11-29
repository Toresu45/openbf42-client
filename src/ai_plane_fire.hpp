// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_plane_control.hpp"
#include "ai_aimer.hpp"
#include "ai_plan_conditions.hpp"
#include "ai_fire_conditions.hpp"
#include "ai_infantry_change.hpp"
namespace bf {
// BAPAMoveTo3dDirection/EntryPlaneMoveToDirection. The heading form resolves
// its original default initializer once before the registered entry (Mac UB repair).
class AiPlaneDirectionPlan final:public AiPlanStatement {
    AiPlaneMotionServices motion_;
    AiPlanCondition stop_;
    uint64_t controls_;
    std::optional<float> headingDistance_;
    void initializeHeading(const AiPlaneFlightFrame&);
public:
    V3 point{},direction{};
    const float clearance;
    M4 previousPose;
    unsigned phase=0;
    AiPlaneDirectionPlan(AiPlaneMotionServices,V3 point,V3 direction,float clearance,AiPlanCondition,uint64_t,int);
    AiPlaneDirectionPlan(AiPlaneMotionServices,float distance,float clearance,AiPlanCondition,uint64_t,int);
    unsigned id()const override{return 8;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
};
float originalAiUpdateAngle(float error,float deltaAngle,float output,float gain,float prediction,float scale,double delta);
bool originalAiPlaneDirectionEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
// BAPAMoveTo3dObject keeps the target generation and whether it had a Mobile
// plug-in at construction. Position estimates are read on each execution.
class AiPlaneObjectPlan final:public AiPlanStatement {
    AiPlaneMotionServices motion_;
    std::function<const AiFireTargetInformation*(uint32_t)> resolve_;
    AiPlanCondition stop_;
    uint64_t controls_;
    bool mobile_;
    V3 point_{};
public:
    const uint32_t target;
    const float radius,maximumSpeed,fallbackSpeed,clearance;
    float previousSpeed=0;
    M4 previousPose;
    AiPlaneObjectPlan(AiPlaneMotionServices,std::function<const AiFireTargetInformation*(uint32_t)>,
        uint32_t,float radius,float maximumSpeed,float fallbackSpeed,float clearance,
        AiPlanCondition,uint64_t,int);
    unsigned id()const override{return 9;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
};
// BAPAAimAtObject3d has its own sample semantics: no infantry correction,
// unspotted targets use Information position, and the flight entry can steer
// toward the target while its ballistic solution is invalid.
class AiPlaneAimPlan final:public AiPlanStatement {
    AiAimServices services_;
    AiPlaneMotionServices motion_;
    AiPlanCondition stop_;
    uint64_t controls_;
    bool valid_=false;
    std::optional<M4> launch_;
    V3 direction_{},predicted_{};
    std::optional<float> impact_;
    bool sample(V3&,const M4&,V3 origin,V3 velocity,const AiWeaponTemplate&,float quality,bool highArc);
public:
    AiPlaneAimPlan(AiAimServices,AiPlaneMotionServices,uint32_t,V3 offset,
        AiPlanCondition,uint64_t,int,float clearance,float distance);
    const uint32_t target;
    const V3 offset;
    const float clearance,distance;
    AiAimer aimer;
    AiMouseLookErrors errors;
    M4 previousPose;
    unsigned id()const override{return 6;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
    bool valid()const{return valid_;}
    V3 lastDirection()const{return direction_;}
    V3 predictedPosition()const{return predicted_;}
    const std::optional<float>& impactTime()const{return impact_;}
    V3 impactPosition(double elapsed)const;
    bool nearestImpactPosition(V3&,float&)const;
    V3 predictedPosition(float elapsed)const;
    const AiAimServices& services()const{return services_;}
};
class AiPlanePrecision {
    std::shared_ptr<AiPlaneAimPlan> aim_;
    float previous_=std::numeric_limits<float>::max();
public:
    AiPlanePrecision(std::shared_ptr<AiPlaneAimPlan>,float radius,bool singleShot);
    const float radiusSquared;
    const bool singleShot;
    bool evaluate();
    float previousErrorSquared()const{return previous_;}
};
AiPlanCondition originalAiPlanePrecision(std::shared_ptr<AiPlaneAimPlan>,float radius,bool singleShot);
class AiPlaneBombPrecision {
    std::shared_ptr<AiPlaneAimPlan> aim_;
    float previous_=std::numeric_limits<float>::max(),nearestPrevious_=std::numeric_limits<float>::max();
public:
    AiPlaneBombPrecision(std::shared_ptr<AiPlaneAimPlan>,float radius,bool singleShot);
    const float radiusSquared;
    const bool singleShot;
    bool evaluate();
};
AiPlanCondition originalAiPlaneBombPrecision(std::shared_ptr<AiPlaneAimPlan>,float radius,bool singleShot);
// Returns the original finite map-edge result, otherwise the caller uses the
// recovered heading initializer (explicit invalid-output repair).
std::optional<V3> originalAiPlaneBombEscape(const AiPlaneFlightFrame&,float mapSize);

bool originalAiPlaneObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiPlaneAimEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
struct AiPlaneFireGenerator {
    bool initiated=false,flag14=false,flag15=false;
    uint32_t target=UINT32_MAX;
    int weapon=-1;
};
struct AiPlaneFireServices {
    AiFireTargetServices urgency;
    AiChangeObjects objects;
    AiPlaneMotionServices motion;
    AiFireConditionServices conditions;
    AiConditionObjects conditionObjects;
    std::function<std::vector<uint32_t>()> enemyObjects;
    std::function<bool(V3)> validPosition;
    std::function<std::pair<V3,V3>(uint32_t)> targetBounds;
    std::function<std::optional<int>(uint32_t)> targetLod;
    std::function<std::pair<float,float>()> mapSize;
    std::function<void()> clearContext,resetLookAndActions;
};
// Personal and environment scans feed the shared aircraft attack factory.
float originalAiPlaneFireUrgency(AiFireTargetState&,AiPlaneFireGenerator&,uint8_t behavior,
    bool reevaluate,float weight,const AiPlaneFireServices&);
int originalAiPlaneChooseWeapon(const AiPlaneFireServices&,int preferred,int strengthType);
std::shared_ptr<AiPlanStatement> originalAiPlaneFirePlan(AiPlaneFireGenerator&,int behavior,
    AiBotPlanState&,const AiPlaneFireServices&);
std::shared_ptr<AiDecisionBehavior> originalAiPlaneFireBehavior(const AiBehaviorDeclaration&,AiPlaneFireServices);
}
