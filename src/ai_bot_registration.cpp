// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_registration.hpp"
#include <algorithm>
namespace bf {namespace {
int32_t behaviorCount(const AiBotRegistrationSources& sources){
    demand(bool(sources.behaviorCount),"Original unspawned registration requires actual behavior-count settings");
    return sources.behaviorCount();
}
size_t allocationCount(const AiBotRegistrationSources& sources){
    const int32_t count=behaviorCount(sources);
    demand(count>=0&&uint32_t(count)<=0x3fffffffu,"Original unspawned four-byte array size is outside native allocation");
    return size_t(count);
}
}
AiUnspawnedBotRegistration::AiUnspawnedBotRegistration(AiMainBotRegistrationState& main,AiRetainedBotPool& shared,
    AiPlayerSharedState& players,const AiBehaviorRegistry& behaviors,AiAStarPool& paths,
    std::function<AiStrategicRoster*(unsigned)> rosterForSide,AiBotRegistrationSources sources)
    :shared_(shared),runtime_(shared.runtime()),players_(players),behaviors_(behaviors),
     paths_(paths),rosterForSide_(std::move(rosterForSide)),sources_(std::move(sources)),main_(main){
    demand(runtime_.registeredCount()==0,"Fresh Main registration arrays require the actual unpopulated manager");
    demand(main_.field60.empty()&&std::all_of(main_.samples.begin(),main_.samples.end(),[](const auto& v){return v.empty();}),
        "Fresh registration requires the actual constructor-empty Main arrays");
}
bool AiUnspawnedBotRegistration::activate(SoldierPlayerOwner* player,int side,const std::string& name,
    const std::function<const AiBotActivationSettings*()>& actualSettings,
    const std::shared_ptr<const std::vector<float>>& actualBasicWeights,
    const std::function<float()>& sharedUniform){
    if(!player)return false;
    //716484..716490: a genuinely empty constructor-owned +54 list returns
    // false before player/profile/map/SAI reads. It is not the unused pool.
    demand(runtime_.inactive().empty(),"Registered inactive bot requires original reactivation/rebinding consumers");
    (void)name;
    demand(bool(actualSettings),"Bot activation requires actual IAISettings association");
    const auto* settings=actualSettings();
    demand(settings,"Native guard: bot activation dereferences absent IAISettings");
    const auto personality=settings->behaviors.personality(side);
    const auto admin=settings->morals.standard(side);
    // Basic weights are BotMain's distinct shared static allocation, not a
    // third getter on the captured IAISettings owner. Existing morale code
    // consumes this same allocation later in assigned construction.
    return addUnspawned(*player,{side,actualBasicWeights,personality,admin,sharedUniform})!=nullptr;
}
AiRegisteredBot* AiUnspawnedBotRegistration::addUnspawned(SoldierPlayerOwner& player,
    const AiBotRegistrationProfile& profile){
    demand(bool(sources_.maximumBots),"Original Main registration requires actual maximum-bot settings");
    const uint32_t maximum=uint32_t(sources_.maximumBots());
    if(runtime_.registeredCount()>=maximum)return nullptr;
    // Manager716148 clears lastCreated only after Main's max/count gate.
    lastCreated_=nullptr;
    AiRetainedBotResources resources;
    resources.generators.resize(allocationCount(sources_));
    resources.merger.count=behaviorCount(sources_);
    resources.merger.weights=profile.personality.get();
    resources.merger.generators=&resources.generators;
    std::vector<std::optional<float>> ones(allocationCount(sources_));
    for(uint32_t i=0;i<uint32_t(behaviorCount(sources_));++i){
        demand(i<ones.size(),"Original live order-fill count overran its allocated array");ones[i]=1.f;
    }
    // The original array may retain unwritten words if its live count shrinks.
    // Current order/morale consumers require established weights; never fill
    // missing original words with invented zero/one values.
    demand(std::all_of(ones.begin(),ones.end(),[](const auto& v){return v.has_value();}),
        "Original order array contains unestablished weights after a changing count");
    auto weights=std::make_shared<std::vector<float>>();weights->reserve(ones.size());
    for(const auto& value:ones)weights->push_back(*value);
    auto order=std::make_unique<AiBotOrder>(AiBotOrder{weights,uint8_t(behaviors_.behavior("Idle"))});
    auto aiPlayer=std::make_unique<AiPlayerOwner>(players_,&player);
    resources.memory=std::make_unique<AiDecisionMemory>();
    const uint32_t id=runtime_.registeredCount(); //7162dc, after BotMemory
    AiAssignedBotConstruction arguments;
    arguments.basicWeights=profile.basicWeights;arguments.personality=profile.personality;
    arguments.admin=profile.admin;arguments.initialOrder=order.get();arguments.side=profile.side;
    arguments.interpreter=nullptr;arguments.behaviorByte=sources_.botBehaviorByte;
    arguments.time=sources_.aiTime;arguments.sharedUniform=profile.sharedUniform;
    auto bot=originalAssignedAiBotMain(std::move(aiPlayer),id,std::move(resources),std::move(arguments));
    auto record=std::make_unique<AiRegisteredBot>();record->initialOrder_=std::move(order);record->bot_=std::move(bot);
    auto* result=record.get();
    record->lifecycle_=std::make_unique<AiInfantryLifecycle>(player,runtime_,profile.side,[this,result]{
        const uint32_t handle=result->bot().currentEquipment;
        if(handle==UINT32_MAX)return static_cast<const AiStrategicInformation*>(nullptr);
        demand(bool(sources_.strategicInformation),"Assigned bot reached missing real strategic equipment Information resolver");
        return sources_.strategicInformation(handle);
    });
    result->lifecycle().strategic().equipmentHandle=[result]{return result->bot().currentEquipment;};
    // Native stable ownership precedes publishing borrowed manager/SAI pointers.
    // If a later original unsafe branch is guarded, those pointers remain valid.
    owned_.push_back(std::move(record));
    const auto slot=result->lifecycle().registerUnspawnedManager();
    demand(slot==result->bot().id(),"Bot count changed during original synchronous construction");
    const uint32_t playerId=uint32_t(result->bot().player().getId());
    shared_.publishPlayerBot(playerId,result->bot().id());
    lastCreated_=&result->bot();
    // Main retrieves the last actual manager entry, then reads its SAI array.
    const auto count=runtime_.registeredCount();
    demand(runtime_.botAt(count-1)==&result->lifecycle().schedule(),"Main's last registered bot is not its newly constructed owner");
    demand(profile.side>=0&&profile.side<=2,"Original Main side-indexed SAI read is out of range");
    demand(bool(rosterForSide_), "Registration requires Main's published side lookup");
    result->lifecycle().queueStrategicAdmission(rosterForSide_(unsigned(profile.side)));
    for(auto& samples:main_.samples)samples.push_back({0.f,0.f});
    main_.field60.push_back(0);
    uint32_t resourceCount;
    if(runtime_.registeredCount()<8)resourceCount=runtime_.registeredCount();
    else {
        const uint32_t incremented=runtime_.registeredCount()+1u;
        const float half=float(.5f*float(incremented));
        demand(half>=0.f&&half<2147483648.f,"Original registration AStar count fctiwz is outside native signed conversion");
        resourceCount=uint32_t(int32_t(half));
    }
    paths_.resize(resourceCount);
    return result;
}
}
