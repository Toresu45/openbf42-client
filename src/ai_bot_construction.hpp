// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_owner.hpp"
#include "ai_bot_decisions.hpp"
#include "ai_bot_firing_state.hpp"
#include "ai_bot_sensing.hpp"
#include "ai_hearing_memory.hpp"
#include "ai_fire_memory.hpp"
#include "ai_path_smoothing.hpp"
#include "ai_potential_obstacles.hpp"
#include "ai_bot_sense.hpp"
#include "ai_radio_runtime.hpp"
#include "player_ownership.hpp"
namespace bf {
struct AiLandingZone;
// An allocated but unwritten pointer is different from a written null slot.
using AiConstructedUrgencySlot=AiDecisionSlot;
struct AiConstructedUrgencyMerger {
    int count=0;
    const std::vector<float>* weights=nullptr;
    std::vector<AiConstructedUrgencySlot>* generators=nullptr;
    std::shared_ptr<AiDecisionBehavior> selected;
};
struct AiRetainedBotResources {
    std::vector<AiConstructedUrgencySlot> generators;
    AiConstructedUrgencyMerger merger;
    std::unique_ptr<AiDecisionMemory> memory;
};
struct AiAssignedBotConstruction {
    std::shared_ptr<const std::vector<float>> basicWeights,personality;
    std::shared_ptr<AiMoralAdmin> admin;
    const AiBotOrder* initialOrder=nullptr;
    int side=0;
    AiPlanInterpreter* interpreter=nullptr;
    std::function<uint8_t()> behaviorByte;
    std::function<double()> time;
    std::function<float()> sharedUniform;
};
struct AiConstructedBotFrustum {
    // The constructor writes only +c0 and the two eight-corner arrays.
    V3 center{};
    std::array<V3,8> corners{},transformedCorners{};
    bool planesAndMatricesEstablished=false;
};
// Concrete retained or assigned BotMain constructor state. Assignment binds
// the existing player's lifecycle and supplied morale/order resources.
// It is not complete runtime admission: absent equipment/factories remain
// explicit boundaries, and there is no idle fallback or invented interpreter.
class AiServerBotMovement;
struct AiInfantryFireServices;
struct AiInfantryFireWrapperServices;
class AiBotMainOwner {
    friend std::unique_ptr<AiBotMainOwner> originalUnboundAiBotMain(
        std::unique_ptr<AiPlayerOwner>,uint32_t,const std::function<int()>&,
        const std::function<double()>&,const std::function<uint8_t()>&);
    friend std::unique_ptr<AiBotMainOwner> originalAssignedAiBotMain(
        std::unique_ptr<AiPlayerOwner>,uint32_t,AiRetainedBotResources&&,AiAssignedBotConstruction);
    uint32_t id_;
    std::unique_ptr<AiPlayerOwner> player_;
    AiRetainedBotResources resources_;
    std::unique_ptr<AiPlayerInput> ownedInput_;
    std::unique_ptr<AiBotLifecycle> ownedLifecycle_;
    AiBotMoralState moralState_;
    std::unique_ptr<AiBotMorale> morale_;
    std::unique_ptr<AiBotOrderState> orders_;
    std::unique_ptr<AiBotDecisions> decisions_;
    bool assigned_=false;
    AiBotMainOwner(uint32_t,AiRetainedBotResources&&,const std::function<uint8_t()>&,
                   const std::function<double()>&,SoldierPlayerOwner* actualPlayer=nullptr,
                   const AiAssignedBotConstruction* assigned=nullptr);
public:
    AiBotMainOwner(const AiBotMainOwner&)=delete;
    ~AiBotMainOwner();
    uint32_t id()const{return id_;}
    AiPlayerOwner& player(){return *player_;}
    const AiPlayerOwner& player()const{return *player_;}
    bool assigned()const{return assigned_;}
    bool unactivated()const{return true;}
    AiBotDecisions& decisions();
    AiBotMorale& morale();
    AiBotOrderState& orders();
    const AiRetainedBotResources& resources()const{return resources_;}
    AiDecisionMemory& memory(){return *resources_.memory;}
    const AiDecisionMemory& memory()const{return *resources_.memory;}
    // Original BotMain +4 is generated, unquantized AI controls. The player's
    // aiInput is decoded server input and must never alias this allocation.
    AiPlayerInput& input;
    AiBotLifecycle& lifecycle;
    AiBotPlanState plan;
    AiBotRequestedPose requestedPose;
    AiBotFireCorrection fireCorrection;
    AiBotFiringState firing;
    AiBotInclinations inclinations;
    AiBotVisionMemory vision;
    AiBotVisionMemory::Classified classifiedVision;
    AiBotHearingMemory hearing;
    AiIncomingFireMemory incomingFire;
    AiPathSmoothingState smoothing;
    AiPathProgressStorage pathStorage{AiBotPath::InitialFields::Constructor};
    std::array<AiBotPath,4>& paths=pathStorage.paths;
    size_t& activePath=pathStorage.activeIndex;
    int& activeCache=pathStorage.activeCache;
    int& pathResource=pathStorage.resource;
    float& field1ac=pathStorage.maximumRemovalDistance;
    std::shared_ptr<AiServerBotMovement> movement;
    std::shared_ptr<const AiInfantryFireServices> fireEntry;
    std::shared_ptr<const AiInfantryFireWrapperServices> fireWrapperEntry;
    AiBotWaypoints waypoints;
    std::array<AiConstructedBotFrustum,2> frusta;
    AiBotWeightArray computedWeights; // +60: allocated, unknown until actual writes
    std::vector<AiDecisionSlot> behaviorSlots; // +70: cleared pointers, distinct +ac
    // +44 expires if initial orders never replace the temporary ones pointer.
    bool& moralModifiersExpired=moralState_.ordersExpired;
    uint8_t& moralMode=moralState_.mode;
    float& moral=moralState_.morale;
    float& sensitivity=moralState_.sensitivity;
    float field20=1,pathBudgetQuotient=1;
    int side=0,lod=0;
    uint32_t currentEquipment=UINT32_MAX;
    AiPlanInterpreter* interpreter=nullptr;
    bool invalidatePending=false;
    float field34=.01f,field38=0,field54=0;
    AiBotSenseState sense;
    double& memoryTime=sense.lastScanTime;
    // +20c is initialized at construction and refreshed by getObjectsPotentiallyBelowBot.
    std::vector<uint32_t> objectsBelow;
    float belowObjectsUpdatedAt=0;
    // +234/+238 are the player's station request, separate from the AI plan's changedTarget.
    uint32_t requestedPco=UINT32_MAX;
    const AiLandingZone* landingZone=nullptr;
    float requestedPcoTime=-0x1.fffffep+127f;
    void resetRequestedPco(){requestedPco=UINT32_MAX;requestedPcoTime=-1000.f;}
    // BotMain::playerRequestPlayerControlObject; manager admission checks the
    // actual living AI player first. This requests Change, never forces exit.
    void requestPlayerControlObject(int requesterSide,const AiLiveInformation&,double aiTime);
    float& field260=sense.directions.lastTime;
    std::optional<float> refreshedAt;
    bool field225=false,wasDead=false;
    std::array<float,8>& combatEstimates=sense.directions.ages;
    // Empty constructor-owned containers; capacities are allocation policy,
    // never fabricated live entries or initialized original scratch values.
    std::vector<uint32_t> spottedScratch;
    AiSenseScratchVector& debugScratch=sense.directions.scratch;
    // BAPContext+0 is an ordered list of variable pointers. Clear dispatches
    // the deleting destructor on every nonnull entry, then erases the nodes.
    std::list<std::function<void()>> scriptVariables;
    void clearScriptContext(){
        for(auto& destroy:scriptVariables)if(destroy)destroy();
        scriptVariables.clear();
    }
    bool obstaclesChanged=false; // +1d4
    std::map<uint32_t,AiPotentialObstacle> potentialObstacles;
    std::shared_ptr<AiPotentialObstacles> obstacleWorld;
    std::vector<AiLocalRestriction> restrictions;
    void requireActivated()const;
};
// Preserves caller-side ordering: unknown array(read1), merger(read2), memory,
// BotMain; its distinct static byte-count reads and real AI timer remain live.
std::unique_ptr<AiBotMainOwner> originalUnboundAiBotMain(
    std::unique_ptr<AiPlayerOwner>,uint32_t id,const std::function<int()>& behaviorCount,
    const std::function<double()>& aiTime,const std::function<uint8_t()>& botBehaviorByte);
// Only BotMain's assigned constructor: the manager has already constructed
// array, merger, initial order, actual bound AIPlayer and BotMemory in order.
std::unique_ptr<AiBotMainOwner> originalAssignedAiBotMain(
    std::unique_ptr<AiPlayerOwner>,uint32_t id,AiRetainedBotResources&&,
    AiAssignedBotConstruction);
}
