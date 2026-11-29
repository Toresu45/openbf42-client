// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_view_settings.hpp"
#include "ai_player_owner.hpp"
#include "ai_runtime_lifecycle.hpp"
#include "player_manager.hpp"
#include <set>

namespace bf {
class AiSoldierPhysical;
class AiObjectPhysical;
// These providers identify actual existing objects. There is no callback that
// can claim an entire player update succeeded without the concrete work below.
struct AiLodManagerServices {
    std::function<PlayerManager*()> publishedPlayerManager;
    AiPlayerCameraServices camera;
    AiPlayerAssociationServices association;
    std::function<PlayerRenderView*(SoldierPlayerOwner&)> playerRenderView;
    // Actual IAIObject+58, followed by the separately read global Information
    // pool. The generation lookup uses the existing concrete handle owner.
    std::function<uint32_t(const void* aiObject,int side)> objectInformation;
    std::function<const AiInformationHandles*()> publishedInformation;
    std::function<uint32_t(const void* information)> informationTypes;
    // Required only for resolved Information with type bit4 (Mobile), whose
    // actual +1c is getSpeedMagnitude. No radius/max-speed approximation.
    std::function<float(const void* information)> mobileSpeedMagnitude;
};
struct AiLodObserver {
    std::array<float,3> position{};
    float distance=0;
};
struct AiLodPlayerStats:AiLodObserver {
    std::unique_ptr<AiPlayerOwner> player;
};
struct AiLodThresholds {float near,middle;};
AiLodThresholds originalAiLodThresholds(int previousLod);
float originalAiLodDistanceRatio(simd::float3 playerPosition,simd::float3 equipmentPosition,
    float equipmentSpeed,float speedFactor,float playerDistance);
// Actual AIObject Physical plugin; exactly one concrete owner is required at
// the reached wake branch. The Information handle validates that owner's live
// generation, not a replacement component inferred from a collision object.
struct AiLodPhysicalBinding {
    AiSoldierPhysical* soldier=nullptr;
    AiObjectPhysical* generic=nullptr;
    uint32_t informationHandle=UINT32_MAX;
};
struct AiLodBotServices {
    std::function<AiViewBotManager*()> publishedBotManager;
    std::function<const AiInformationHandles*()> publishedInformation;
    std::function<const void*(const void* information)> informationObject;
    // The original captures a position pointer once and reads its live values
    // inside the player loop. Known null is guarded only if that loop reaches it.
    std::function<const simd::float3*(const void* information)> informationPosition;
    std::function<uint32_t(const void* information)> informationTypes;
    std::function<float(const void* information)> mobileSpeedMagnitude;
    // Distinct AIObject flags, read twice when testing Mobile then Physical.
    std::function<uint32_t(const void* aiObject)> objectFlags;
    std::function<AiLodPhysicalBinding(const void* aiObject)> physicalPlugin;
    // SIMD transforms store translation in a float4. Capture its underlying
    // matrix once and load xyz on demand, without aliasing a float3 pointer.
    std::function<std::function<simd::float3()>(const void*)> readPosition;
    // Single listen-client world whose local player is owned by JeepLiveWorld.
    // Sample once at the player/bot phase boundary; all bots read the same stats.
    std::function<std::optional<AiLodObserver>(float basic,float speedFactor)> localObserver={};
};
// Concrete constructor, player-stat/map ownership, incremental player/bot
// updates, reset/removal and singleton publication. Inputs bind existing actual
// managers/Information/components; this does not replace wider AI startup.
// Every borrowed owner, provider and singleton slot must outlive this object.
class AiLodManager {
    AiPlayerSharedState& shared_;
    AiLodManagerServices services_;
    AiLodManager*& published_;
    std::map<int32_t,AiLodPlayerStats> stats_;
    std::set<int32_t> visited_;
    AiLodViewDistanceState distances_;
    float speedFactor_;
    bool enabled_=true;
    int32_t playerCursor_=-1;
    uint32_t botCursor_=0;
    PlayerManager& playerManager()const;
    void updateStats(AiLodPlayerStats&,float basic,float speedFactor);
    void pruneUnvisited();
    bool updateBot(AiBotMainOwner&,const AiLodBotServices&,const std::optional<AiLodObserver>& local);
public:
    AiLodManager(float basic,float speedFactor,AiPlayerSharedState&,
        AiLodManagerServices,AiLodManager*& published);
    ~AiLodManager();
    AiLodManager(const AiLodManager&)=delete;
    AiLodManager& operator=(const AiLodManager&)=delete;
    AiLodViewDistanceState& distances(){return distances_;}
    const AiLodViewDistanceState& distances()const{return distances_;}
    float speedFactor()const{return speedFactor_;}
    bool enabled()const{return enabled_;}
    void setEnabled(bool value){enabled_=value;} //7371f0, no extra update.
    int32_t playerCursor()const{return playerCursor_;}
    uint32_t botCursor()const{return botCursor_;}
    const auto& playerStats()const{return stats_;}
    const auto& visitedPlayers()const{return visited_;}
    bool updatePlayer(PlayerConstruction*);
    void updateAllPlayers();
    void updatePlayers();
    bool updateBot(AiBotMainOwner&,const AiLodBotServices&);
    void updateBots(const AiLodBotServices&);
    bool reset();
    void removePlayer(PlayerConstruction*);
};
// Actual aiSettings.createLODManager command allocation owner. It reads the
// externally owned singleton slot before allocating; repeated commands leave
// the current owner unchanged. Retains earlier allocations if another real
// lifecycle operation clears/replaces publication, rather than deleting them
// as a side effect of this command. This is not full AIConsole ownership.
class AiLodManagerConsole {
    AiPlayerSharedState& shared_;
    AiLodManagerServices services_;
    AiLodManager*& published_;
    std::vector<std::unique_ptr<AiLodManager>> owned_;
    std::optional<AiStartupSource> source_;
public:
    AiLodManagerConsole(AiPlayerSharedState& shared,AiLodManagerServices services,AiLodManager*& published)
        :shared_(shared),services_(std::move(services)),published_(published){}
    size_t ownedCount()const{return owned_.size();}
    const auto& source()const{return source_;}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
}
