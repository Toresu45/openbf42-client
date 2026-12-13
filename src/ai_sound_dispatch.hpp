// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_hearing_memory.hpp"
#include "object_graph.hpp"
namespace bf {
// The original position getter returns a retained pointer. This reader refers
// to that same live storage; obtaining it performs the getter once, while each
// load observes storage without calling the original getter a second time.
// It must not capture a copied position or a destroyed object generation.
using AiSoundPositionStorage=std::function<simd::float3()>;
struct AiSoundArmament {
    // AIObjectArmament::getLastFiredWeapon, not a guessed active weapon.
    std::function<std::optional<AiHearingWeapon>()> lastFiredWeapon;
};
struct AiSoundMobile {std::function<float()> soundSphereRadius;};
struct AiSoundEmitter {
    std::function<int()> side;
    // Actual object-plugin slot queries, in order 4 (Armament) then 2 (Mobile).
    std::function<const AiSoundArmament*()> armament;
    std::function<const AiSoundMobile*()> mobile;
    std::function<AiSoundPositionStorage()> positionStorage;
    std::function<uint32_t(int)> informationForSide; // actual lazy AIObject getter
};
struct AiSoundPlayer {
    std::function<ObjectNode*()> vehicle; // BFPlayer::getVehicle, may be null
};
struct AiSoundListener {
    std::function<int()> side;
    std::function<uint32_t()> currentEquipment; // BotMain vtable+d0, not +d4
    AiBotHearingMemory* hearing=nullptr;
    const AiHearingServices* hearingServices=nullptr;
};
struct AiSoundDispatchServices {
    std::function<double()> cpuTime,aiTime;
    // PlayerManager list and manager's active stable-slot list. Both preserve
    // original insertion order. They and their records must outlive the pass;
    // registration/retirement is not replaced with a new hearing-only registry.
    std::function<const std::list<const AiSoundPlayer*>&()> players;
    std::function<const AiSoundEmitter*(ObjectNode& root)> queryAiObject;
    std::function<const std::list<unsigned>&()> activeBots;
    std::function<const AiSoundListener*(unsigned)> listener;
    // Generation lookup followed by Information's ACTUAL AIObject position
    // getter. A missing result is an unavailable original dereference, not a
    // recipient to silently skip. Do not use Known's cached position here.
    std::function<std::optional<AiSoundPositionStorage>(uint32_t)> equipmentPosition;
};
struct AiSoundDispatchState {uint32_t nextPlayer=0;}; // BotManager+f8 constructor=0
struct AiSoundDispatchResult {size_t players=0,emitters=0,events=0,inserted=0;};
// Exact bounded BotManager::actionHearing0x7171c4. CPU time is checked only
// AFTER a nonzero-radius emitter's entire listener loop. Deadline equality
// continues; rejected/silent player entries have no extra budget checks.
// Results are diagnostics, not new original decision inputs.
AiSoundDispatchResult originalAiDispatchSounds(AiSoundDispatchState&,double budget,const AiSoundDispatchServices&);
}
