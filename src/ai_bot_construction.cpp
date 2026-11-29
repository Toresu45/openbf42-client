// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_construction.hpp"
#include <algorithm>
namespace bf {namespace {
size_t count(const std::function<int()>& read){
    demand(bool(read),"Bot construction lacks the actual live behavior count");
    const int n=read();
    demand(n>=0,"Negative original settings behavior count cannot allocate a native pointer array");
    demand(uint64_t(n)<=UINT32_MAX/4u,"Original behavior-pointer allocation size overflow");
    return size_t(n);
}
template<class T>void fillOriginal(std::vector<std::optional<T>>& values,T value,
                                  const std::function<uint8_t()>& read){
    // 6f90e4/9178 and 6f92ac/9374: separate bulk-test and tail reads.
    const size_t bulkCount=read();
    if(!bulkCount)return;
    const size_t bulk=bulkCount>8?((bulkCount-1)/8)*8:0;
    demand(bulk<=values.size(),"Changed behavior count overran original bulk allocation");
    for(size_t i=0;i<bulk;++i)values[i]=value;
    const size_t tail=read();
    demand(tail<=values.size()||tail<=bulk,"Changed behavior count overran original tail allocation");
    for(size_t i=bulk;i<tail;++i)values[i]=value;
}
}
AiBotMainOwner::AiBotMainOwner(uint32_t id,AiRetainedBotResources&& resources,
    const std::function<uint8_t()>& behaviors,const std::function<double()>& time,
    SoldierPlayerOwner* actualPlayer,const AiAssignedBotConstruction* assigned)
    :id_(id),resources_(std::move(resources)),
    ownedInput_(std::make_unique<AiPlayerInput>()),
    ownedLifecycle_(actualPlayer?nullptr:std::make_unique<AiBotLifecycle>()),
    input(*ownedInput_),
    lifecycle(actualPlayer?actualPlayer->aiLifecycle:*ownedLifecycle_),fireCorrection(plan.projectileMemory){
    field1ac=-1;
    // Fix the borrowed merger array after native owner transfer; it still
    // references the single allocation produced before the merger itself.
    resources_.merger.generators=&resources_.generators;
    demand(bool(time),"Bot construction lacks the original AI timer");
    belowObjectsUpdatedAt=float(time()); // 6f8ff8, before the three behavior arrays
    demand(bool(behaviors),"Bot construction lacks its distinct published static behavior byte");
    std::vector<std::optional<float>> temporaryModifiers(behaviors());
    fillOriginal(temporaryModifiers,1.f,behaviors);
    computedWeights.resize(behaviors()); // No initialized values at +60.
    behaviorSlots.resize(behaviors());
    fillOriginal(behaviorSlots,std::shared_ptr<AiDecisionBehavior>{},behaviors);
    resources_.memory->behavior=-1;
    resources_.memory->changedAt=0.; // 6f93ac, double literal7e6af8
    AiBotWeightArray temporaryOrderValues;temporaryOrderValues.resize(temporaryModifiers.size());
    for(size_t i=0;i<temporaryModifiers.size();++i)if(temporaryModifiers[i])temporaryOrderValues.set(i,*temporaryModifiers[i]);
    moralState_.temporaryOrders=&temporaryOrderValues;
    if(assigned){
        side=assigned->side;interpreter=assigned->interpreter;
        morale_=std::make_unique<AiBotMorale>(assigned->basicWeights,assigned->personality,assigned->admin,
            assigned->sharedUniform,computedWeights,moralState_,behaviors);
        orders_=std::make_unique<AiBotOrderState>(*morale_);
        // 6f93b8..6f9418: admin, initial order, field54/7c clear, then the
        // independent final calculateMods only when both pointers are set.
        if(assigned->admin)morale_->evaluate();
        if(assigned->initialOrder)orders_->receive(*assigned->initialOrder);
        field54=0;
        if(assigned->admin&&assigned->initialOrder)morale_->calculate();
        assigned_=true;
    }
    input.values.fill(0.f);
    // Exact PlayerInput lower mask word written by6f9674..6f97dc. Its upper
    // word and the other two trailing PlayerInput words remain constructor0.
    input.enabled=0x31ffc53full;
    spottedScratch.reserve(40);
    // The local temporary is freed at6f9a64; +44 is not a usable ones array.
    temporaryModifiers.clear();temporaryModifiers.shrink_to_fit();
    moralState_.ordersExpired=moralState_.temporaryOrders!=nullptr;
    moralState_.temporaryOrders=nullptr;
    debugScratch.reserve(256);
    if(assigned)decisions_=std::make_unique<AiBotDecisions>(AiBotDecisionBindings{
        behaviorSlots,resources_.generators,resources_.merger.count,computedWeights,
        resources_.merger.selected,currentEquipment,*resources_.memory,inclinations,invalidatePending});
}
void AiBotMainOwner::requestPlayerControlObject(int requesterSide,const AiLiveInformation& current,double aiTime){
    // 705d64..705df4: own side, current vehicle is not ITSoldier(22), then
    // current vehicle's own-side Information handle and float IAITimer time.
    if(requesterSide!=side||(current.types&(1u<<22)))return;
    requestedPco=current.handle;requestedPcoTime=float(aiTime);
}
AiBotMainOwner::~AiBotMainOwner(){
    // Native cleanup of retained/assigned component allocations. This does NOT
    // invoke/admit original BotMainD1: that calls AIPlayer.removePlayerFromGame
    // which unconditionally queries Game and dereferences the BFPlayer.
    // remove the separately owned BFPlayer. Original BotManager frees retained
    // list nodes without deleting unconsumed bots; native cleanup avoids that
    // leak and releases reference-bearing adapters before their backing state.
    decisions_.reset();orders_.reset();morale_.reset();
    player_.reset();
}
void AiBotMainOwner::requireActivated()const{
    demand(false,"Constructed BotMain is not complete runtime admission; equipment refresh and complete behavior factories are required");
}
AiBotDecisions& AiBotMainOwner::decisions(){demand(bool(decisions_),"Retained BotMain has no assigned decision binding");return *decisions_;}
AiBotMorale& AiBotMainOwner::morale(){demand(bool(morale_),"Retained BotMain has no assigned morale binding");return *morale_;}
AiBotOrderState& AiBotMainOwner::orders(){demand(bool(orders_),"Retained BotMain has no assigned order binding");return *orders_;}
std::unique_ptr<AiBotMainOwner> originalUnboundAiBotMain(
    std::unique_ptr<AiPlayerOwner> player,uint32_t id,const std::function<int()>& behaviors,
    const std::function<double()>& time,const std::function<uint8_t()>& botBehaviors){
    demand(player&&player->getPlayer()==nullptr,"Retained BotMain requires an actual unassigned AIPlayer");
    AiRetainedBotResources resources;
    resources.generators.resize(count(behaviors)); // pointer array is unwritten
    resources.merger.count=behaviors(); // Signed ctor store, not an allocation.
    resources.merger.generators=&resources.generators;
    resources.memory=std::make_unique<AiDecisionMemory>(); // BotMemory7066d0
    auto out=std::unique_ptr<AiBotMainOwner>(new AiBotMainOwner(id,std::move(resources),botBehaviors,time));
    // Original assigns +b0 after constructing/clearing/enabling PlayerInput.
    out->player_=std::move(player);
    return out;
}
std::unique_ptr<AiBotMainOwner> originalAssignedAiBotMain(std::unique_ptr<AiPlayerOwner> player,
    uint32_t id,AiRetainedBotResources&& resources,AiAssignedBotConstruction assigned){
    demand(player&&player->getPlayer()&&player->getPlayer()->bot,
        "Assigned BotMain requires the actual bound AI BFPlayer");
    demand(resources.memory&&resources.merger.generators==&resources.generators,
        "Assigned BotMain requires actual preconstructed memory/merger/generator ownership");
    demand(resources.merger.weights==assigned.personality.get(),
        "Assigned merger must retain its actual personality pointer");
    demand(bool(assigned.admin),"Assigned BotMain null-admin order flag is unwritten; branch not admitted");
    auto* actualPlayer=player->getPlayer();
    demand(!actualPlayer->aiLifecycle.inTransition&&!actualPlayer->aiLifecycle.forcedDead,
        "New assigned BotMain cannot reuse an already transitioned/dead native lifecycle carrier");
    auto out=std::unique_ptr<AiBotMainOwner>(new AiBotMainOwner(id,std::move(resources),
        assigned.behaviorByte,assigned.time,actualPlayer,&assigned));
    out->player_=std::move(player);return out;
}
}
