// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_pool.hpp"
#include "ai_bot_construction.hpp"
#include "ai_infantry_lifecycle.hpp"
#include "ai_astar.hpp"
namespace bf {
struct AiBotRegistrationSources {
    std::function<int32_t()> maximumBots,behaviorCount;
    std::function<uint8_t()> botBehaviorByte;
    std::function<double()> aiTime;
    // Resolve a real equipment Information handle only after it becomes valid.
    // Constructor UINT_MAX is established absence, not an empty-world fallback.
    std::function<const AiStrategicInformation*(uint32_t)> strategicInformation;
};
struct AiBotRegistrationProfile {
    int side=0;
    std::shared_ptr<const std::vector<float>> basicWeights,personality;
    std::shared_ptr<AiMoralAdmin> admin;
    std::function<float()> sharedUniform;
};
// Projection of the same actual IAISettings owner retained by activateBot.
// These registries hold the authored side-indexed pointers, not new defaults.
struct AiBotActivationSettings {
    const AiBehaviorRegistry& behaviors;
    const AiMoralRegistry& morals;
};
class AiRegisteredBot {
    friend class AiUnspawnedBotRegistration;
    std::unique_ptr<AiBotOrder> initialOrder_;
    std::unique_ptr<AiBotMainOwner> bot_;
    std::unique_ptr<AiInfantryLifecycle> lifecycle_;
public:
    AiBotMainOwner& bot(){return *bot_;}
    const AiBotMainOwner& bot()const{return *bot_;}
    AiInfantryLifecycle& lifecycle(){return *lifecycle_;}
    const AiInfantryLifecycle& lifecycle()const{return *lifecycle_;}
};
// Owns only the four AIMain registration-tail arrays at+3c,+48,+54,+60.
// Their later consumers are separate; no gameplay meaning is invented here.
struct AiMainBotRegistrationState {
    std::array<std::vector<std::array<float,2>>,3> samples;
    std::vector<uint32_t> field60;
};
// Concrete addUnspawnedBot path. Supplied player/profile and shared random
// owners are real inputs; player/server creation and nonempty inactive
// reactivation remain separate. All borrowed owners must outlive this
// owner, and no manager/SAI execution may follow its scoped native cleanup.
class AiUnspawnedBotRegistration {
    AiRetainedBotPool& shared_;
    AiBotRuntime& runtime_;
    AiPlayerSharedState& players_;
    const AiBehaviorRegistry& behaviors_;
    AiAStarPool& paths_;
    std::function<AiStrategicRoster*(unsigned)> rosterForSide_;
    AiBotRegistrationSources sources_;
    std::vector<std::unique_ptr<AiRegisteredBot>> owned_;
    AiBotMainOwner* lastCreated_=nullptr;
    AiMainBotRegistrationState& main_;
public:
    AiUnspawnedBotRegistration(AiMainBotRegistrationState&,AiRetainedBotPool&,AiPlayerSharedState&,
        const AiBehaviorRegistry&,AiAStarPool&,std::function<AiStrategicRoster*(unsigned)>,
        AiBotRegistrationSources);
    AiUnspawnedBotRegistration(const AiUnspawnedBotRegistration&)=delete;
    // nullptr is the original unsigned max-count rejection. Reached missing
    // producers/unsafe retail memory paths throw, never report registration.
    AiRegisteredBot* addUnspawned(SoldierPlayerOwner&,const AiBotRegistrationProfile&);
    //735420: null player, actual registered-inactive gate, captured settings,
    // personality then moral admin, then the existing fresh-registration path.
    // Nonempty reactivation is guarded; name is unused on the fresh branch.
    bool activate(SoldierPlayerOwner*,int side,const std::string& name,
        const std::function<const AiBotActivationSettings*()>& actualSettings,
        const std::shared_ptr<const std::vector<float>>& actualBasicWeights,
        const std::function<float()>& sharedUniform);
    const std::vector<std::unique_ptr<AiRegisteredBot>>& owned()const{return owned_;}
    AiBotMainOwner* lastCreatedBot()const{return lastCreated_;}
    size_t ownedCount()const{return owned_.size();}
    const AiMainBotRegistrationState& mainState()const{return main_;}
};
}
