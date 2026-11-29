// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include "ai_goto_waypoint.hpp"
#include "ai_startup.hpp"
#include "ai_bot_morale.hpp"
#include <map>
namespace bf {
struct AiUrgencyCurve {
    enum Kind {Constant,Linear,XInverse} kind=Constant;
    std::array<float,4> values{};
    float calculate(float time)const;
};
struct AiBehaviorDeclaration {
    uint8_t id=0,priority=0;
    uint32_t parallelMask=0;
    std::string name,urgencyGenerator,planGenerator;
    std::shared_ptr<const AiUrgencyCurve> curve;
    std::shared_ptr<const std::vector<float>> inhibitors;
    AiStartupSource source;
};
// Consumes the already ordered startup console; vehicle lookup is shared with
// AiInterpreterSetup. Retaining a declaration is not admitting its factory.
class AiBehaviorRegistry {
    int count_=-1;
    // setNBehaviours writes the settings int, then publishes its low byte to
    // BotMain::mu8NBehaviours. Constructors consume these distinct producers.
    uint8_t botBehaviorCount_=0;
    std::map<std::string,int> names_;
    std::vector<std::string> reverseNames_;
    std::map<std::string,std::shared_ptr<std::vector<float>>> modifiers_;
    std::shared_ptr<std::vector<float>> active_,basic_;
    std::map<int,std::shared_ptr<std::vector<float>>> personalities_;
    std::map<std::string,std::shared_ptr<AiUrgencyCurve>> curves_;
    std::map<int,std::map<int,AiBehaviorDeclaration>> vehicles_;
    std::map<int,int> defaults_;
    std::function<int(const std::string&)> vehicle_;
    std::function<void(int,const AiBehaviorDeclaration&)> constructed_;
public:
    explicit AiBehaviorRegistry(std::function<int(const std::string&)>,
        std::function<void(int,const AiBehaviorDeclaration&)> constructed={});
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    int behaviorCount()const{return count_;}
    uint8_t botBehaviorCount()const{return botBehaviorCount_;}
    int behavior(const std::string&)const;
    const std::map<int,AiBehaviorDeclaration>& vehicle(int)const;
    int defaultBehavior(int)const;
    std::shared_ptr<const std::vector<float>> modifiers(const std::string&)const;
    std::shared_ptr<const std::vector<float>> basicWeights()const{return basic_;}
    std::shared_ptr<const std::vector<float>> personality(int)const;
};
// Each instance is one bot's original array entry, not global shared urgency.
// Only recovered concrete factories may implement these virtual consumers.
class AiDecisionBehavior {
protected:
    virtual bool initiated()const=0;
    virtual std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState&)=0;
public:
    explicit AiDecisionBehavior(AiBehaviorDeclaration);
    virtual ~AiDecisionBehavior()=default;
    const AiBehaviorDeclaration definition;
    float urgency=0,activeUrgency=1e-5f;
    bool changed=true;
    virtual void calculate(bool reevaluate,float weight)=0;
    virtual void reset()=0;
    // BotMain::updateBot tests the behavior's actual generator pointer at +0xc.
    // Preflight specific missing native actions before committing a client plan.
    virtual const char* missingPlanProvider()const{return nullptr;}
    // An unrecovered evaluation has no score to compare with the other rows.
    virtual const char* missingUrgencyProvider()const{return nullptr;}
    virtual bool hasPlanGenerator()const{return true;}
    virtual void resetGenerator()=0;
    virtual void forceInitiated()=0;
    // Original base isAplicable0x8e0c48. Concrete factory overrides must retain
    // their actual override; an absent factory is never an inapplicable one.
    virtual bool applicable(const AiLiveInformation&)const{return true;}
    bool quotientChanged(float lower=.87f,float upper=1.15f)const;
    std::shared_ptr<AiPlanStatement> generatePlan(AiBotPlanState&);
};
struct AiIdleBehaviorServices {std::function<void()> clearContext,clearDebugger;};
std::shared_ptr<AiDecisionBehavior> originalAiInfantryIdleBehavior(
    const AiBehaviorDeclaration&,AiIdleBehaviorServices);
std::shared_ptr<AiDecisionBehavior> originalAiInfantryGotoBehavior(
    const AiBehaviorDeclaration&,std::shared_ptr<AiMoveToWaypoints>,
    AiGotoWaypointUrgencyServices,AiGotoWaypointPlanServices);
std::shared_ptr<AiDecisionBehavior> originalAiInfantryGotoBehavior(
    const AiBehaviorDeclaration&,AiBotWaypoints&,
    AiGotoWaypointUrgencyServices,AiGotoWaypointPlanServices);
std::shared_ptr<AiDecisionBehavior> originalAiVehicleGotoBehavior(const AiBehaviorDeclaration&,AiBotWaypoints&,
    AiGotoWaypointUrgencyServices,AiGotoWaypointPlanServices);
struct AiBotInclinations {
    float movement=0,fire=0,pendingMovement=1,pendingFire=1;
    void step();
};
struct AiDecisionMemory {
    int behavior=0;std::optional<double> changedAt;
    uint32_t target=0xffffffffu;float orderedFactor=1;uint32_t field0c=1;
    // BotMemory::reset does not overwrite the retained timestamp at+10.
    void reset(){behavior=0;target=0xffffffffu;orderedFactor=1;field0c=1;}
};
// Additional BotMain services for a live player whose controlled object may
// change between decisions. A missing AI object and a sentinel generation
// returned by an existing AI object are distinct in the retail comparison.
struct AiDecisionEquipmentServices {
    std::function<std::optional<uint32_t>()> controlledHandle;
    std::function<bool(bool*)> updateVehicle;
    std::function<bool(uint32_t)> published;
    std::function<void()> refreshBehaviors,notifyStrategy;
};
struct AiBotDecisionServices {
    std::function<double()> budgetTime,gameTime;
    // Used by fixtures and encounters with stable equipment.
    std::function<const AiLiveInformation*()> currentEquipment;
    std::function<void()> resetAllControls;
};
using AiDecisionSlot=std::optional<std::shared_ptr<AiDecisionBehavior>>;
struct AiBotDecisionBindings {
    std::vector<AiDecisionSlot>& behaviors;
    std::vector<AiDecisionSlot>& generators;
    int& generatorCount;
    AiBotWeightArray& weights;
    std::shared_ptr<AiDecisionBehavior>& chosen;
    uint32_t& equipment;
    AiDecisionMemory& memory;
    AiBotInclinations& inclinations;
    bool& invalidatePending;
};
struct AiBotDecisionStorage {
    explicit AiBotDecisionStorage(std::vector<float>);
    std::vector<AiDecisionSlot> behaviors,generators;
    int generatorCount=0;
    AiBotWeightArray weights;
    std::shared_ptr<AiDecisionBehavior> chosen;
    uint32_t equipment=UINT32_MAX;
    AiDecisionMemory memory;
    AiBotInclinations inclinations;
    bool invalidatePending=false;
    AiBotDecisionBindings binding();
};
class AiBotDecisions {
    std::unique_ptr<AiBotDecisionStorage> owned_;
    std::vector<AiDecisionSlot>& behaviors_;
    std::vector<AiDecisionSlot>& generators_;
    int& generatorCount_;
    std::vector<std::list<uint16_t>> bins_;
    AiBotWeightArray& weights_;
    std::shared_ptr<AiDecisionBehavior>& chosen_;
    uint32_t& equipment_;
    bool deferredLastDecision_=false;
    bool temporaryEquipmentPlan_=false; // BotMain+59
    unsigned choosePlan(double,AiBotPlanState&,const AiBotDecisionServices&,int previous);
    explicit AiBotDecisions(std::unique_ptr<AiBotDecisionStorage>);
    const std::shared_ptr<AiDecisionBehavior>& behavior(unsigned)const;
    const std::shared_ptr<AiDecisionBehavior>& generator(unsigned)const;
public:
    explicit AiBotDecisions(std::vector<float> actualBotWeights);
    explicit AiBotDecisions(AiBotDecisionBindings);
    // Optional listen-client policy. Strict recovery probes retain retail selection.
    std::function<void(const std::string&,const char*)> reportDeferredPlan;
    // calculateMods updates the existing array; it does not reset contexts,
    // priority queues, the selected behavior or the current plan.
    void setWeights(std::vector<float> actualBotWeights);
    AiDecisionMemory& memory;
    AiBotInclinations& inclinations;
    bool& invalidatePending;
    // Original addBehaviour does not immediately remove stale queue IDs and
    // does not move an existing ID when replacing its priority.
    void add(unsigned slot,std::shared_ptr<AiDecisionBehavior>);
    // UrgencyMerger::reset walks the same array in slot order. It neither
    // clears the chosen generator nor rebuilds the aging priority queues.
    void resetSelector();
    const auto& bins()const{return bins_;}
    const auto& behaviors()const{return behaviors_;}
    const auto& chosen()const{return chosen_;}
    const AiBotWeightArray& weightStorage()const{return weights_;}
    void bindStableEquipment(const AiLiveInformation&);
    // BotMain +a0, accessed by original virtuals +d0/+d4. The recovered
    // equipment refresh and decision dispatcher must share this one value.
    uint32_t currentEquipmentHandle()const{return equipment_;}
    void setCurrentEquipmentHandle(uint32_t handle){equipment_=handle;}
    bool updateEquipmentRequested=false; // BotMain+58, set by BAPSTUpdateVehicle
    unsigned decide(double budget,AiBotPlanState&,const AiBotDecisionServices&,const AiDecisionEquipmentServices&);
    // The stable-equipment decision body, including original float grouping,
    // budget rotation, merger and plan replacement. Equipment transitions fail
    // closed, not silently treated as infantry. Missing factories stay absent.
    unsigned decideStableEquipment(double budget,AiBotPlanState&,const AiBotDecisionServices&);
    AiBotDefaultBehavior defaultBehavior(unsigned,AiBotPlanState&);
    // All authored entries must have concrete factory admission. A missing
    // consumer is an error, not a zero-urgency replacement or forced Idle.
    void requireComplete(const std::map<int,AiBehaviorDeclaration>&)const;
};
}
