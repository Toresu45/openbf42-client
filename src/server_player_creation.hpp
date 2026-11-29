// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_input.hpp"
#include "player_network_registration.hpp"
#include <list>
#include <map>
#include <memory>
#include <functional>
#include <string>
namespace bf {
class PlayerConstruction;
class PlayerManager;
class ObjectTemplateRegistry;
struct ObjectTemplateDeclaration;
struct RespawnClock;
class ObjectFreeCameraOwner;
class PlayerRenderView;
class SystemExactTime;
struct PlayerControlServices;
// Admitted FreeCamera branch of GameServer::createObjectOnAllClients. The
// wrapper is retained before construction so response/identity registration
// observes the real allocated object. This is not the generic object factory.
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner&,simd::float3 position,
    simd::float3 rotation,uint32_t requestedId,bool onlyActive,
    PlayerNetworkRegistration&,const PlayerNetworkGameBinding&,
    const ObjectNetworkRegistrationServices&,PlayerNetworkServerClients&,ObjectNode*& activeObject);
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner&,simd::float3 position,
    simd::float3 rotation,uint32_t requestedId,bool onlyActive,
    const std::function<PlayerNetworkRegistration*()>&,const PlayerNetworkGameBinding&,
    const ObjectNetworkRegistrationServices&,PlayerNetworkServerClients&,ObjectNode*& activeObject);
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner&,simd::float3 position,
    simd::float3 rotation,uint32_t requestedId,bool onlyActive,
    const std::function<PlayerNetworkRegistration*()>&,const PlayerNetworkGameBinding&,
    const ObjectNetworkRegistrationServices&,PlayerNetworkServerClients*,ObjectNode** activeObject);
// Inner server camera tail: name, default vehicle, enter/default camera, then
// the separate input-1 transition. Subsequent player/menu/transport phases are
// separate consumers, not successful no-op callbacks here.
void originalAssignCreatedServerPlayerCamera(PlayerConstruction&,ObjectFreeCameraOwner&,
    const std::string& creationName,const PlayerControlServices&);
// Inner createPlayer's capacity/name/factory prefix (3e46c8..3e4848).
// Each advance performs ONE actual manager creation attempt. Exposing the
// original retry state avoids hanging the native host when retail would loop
// forever (for example an occupied explicit ID); it does not invent success,
// a retry limit, a substituted ID, or a name-only occupancy approximation.
class ServerPlayerIdentityCreation {
    enum class Phase {Base,RequestedId,Suffix,Done};
    std::function<PlayerManager*()> manager_;
    Phase phase_=Phase::Done;
    int32_t requestedId_;
    uint32_t suffix_=0;
    std::string baseName_,creationName_;
    PlayerConstruction* player_=nullptr;
    bool capacityRejected_=false;
public:
    // +14 human/non-AI count and +1c maximum are actual caller-owned Game
    // inputs. The original reads this gate once before making any attempt.
    ServerPlayerIdentityCreation(PlayerManager&,int32_t humanCount,int32_t maximum,
        const std::string& requestedName,int32_t requestedId);
    ServerPlayerIdentityCreation(std::function<PlayerManager*()>,int32_t humanCount,int32_t maximum,
        const std::string& requestedName,int32_t requestedId);
    bool pending()const{return phase_!=Phase::Done;}
    bool capacityRejected()const{return capacityRejected_;}
    PlayerConstruction* advance();
    PlayerConstruction* player()const{return player_;}
    // Initial success keeps the copied base name; retry success reads actual
    // player.getName, just as the later default-camera name producer does.
    const std::string& creationName()const;
};
// Next prefix, after successful identity creation and before NetworkManager:
// actual template lookup -> remaining delay -> optional team choice -> setTeam.
// Missing template returns null AFTER retaining the newly registered player.
// Forced-side is the actual byte; only exactly1 forces balancing.
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerManager&,PlayerConstruction&,const ObjectTemplateRegistry&,const RespawnClock&,
    int requestedTeam,uint8_t forceTeamSwitch,float weight1,float weight2,
    const std::function<uint32_t()>& random,
    const std::function<void()>& localLanguageUpdate={});
struct ServerPlayerPreparationSources {
    std::function<PlayerManager*()> playerManager;
    std::function<uint8_t()> forceTeamSwitch;
    std::function<std::array<float,2>()> teamWeights;
    std::function<uint32_t()> random;
    std::function<void()> localLanguageUpdate;
};
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerConstruction&,const ObjectTemplateRegistry&,const RespawnClock&,int requestedTeam,
    const ServerPlayerPreparationSources&);
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerConstruction&,const ObjectTemplateRegistry&,const RespawnClock*,int requestedTeam,
    const ServerPlayerPreparationSources&);
// AIMain's +0x6c list, reached through its IAIMain subobject at +4.
// Entries borrow the actual constructed player; this is neither a bot pool
// nor a registration factory. The player owners must outlive queued entries.
class AiNewPlayerQueue {
    std::list<PlayerConstruction*> players_;
public:
    void add(PlayerConstruction*);
    PlayerConstruction* pop();
    size_t size()const{return players_.size();}
};
struct ServerPlayerMenuView {
    const void* source=nullptr; // Actual BfMenu, not its optional MapNode.
    std::function<const void*()> mapNode;
};
struct ServerPlayerPublicationServices {
    std::function<AiNewPlayerQueue*()> aiMain;
    SystemExactTime* clock=nullptr;
    std::function<PlayerManager*()> playerManager;
    std::function<std::optional<ServerPlayerMenuView>()> menu;
    PlayerNetworkServerClients* clients=nullptr;
};
// Game player counts/capacity/counter and +0x2c full-input map, with the
// corresponding inner/outer createPlayer subphases. These are NOT the
// BFPlayer's encoded ActionBuffer: the server
// separately owns lists of full PlayerInput values indexed by player ID.
class ServerPlayerCreationRecords {
    uint32_t humanCount_=0; // Game+14; unsigned backing preserves PPC wrap.
    std::optional<uint32_t> totalCount_; // Game+18, unwritten until server init.
    int32_t maximumPlayers_=0; // Game+1c, distinct from AI maximum bots.
    uint32_t creationCounter_=0;
    std::map<int32_t,std::unique_ptr<std::list<AiPlayerInput>>> inputs_;
public:
    int32_t humanCount()const;
    int32_t totalCount()const;
    bool hasInitializedTotalCount()const{return totalCount_.has_value();}
    int32_t maximumPlayers()const{return maximumPlayers_;}
    static constexpr int32_t playerLimit=64; // GameServer::setMaxNrOfPlayers 0x3fa6c4.
    void setMaximumPlayers(int32_t count);
    // Only GameServer::init's player counter subgroup. Other init consumers
    // (Setup, world clock, status/timers) must still run in the actual caller.
    void initializePlayerCounters();
    // 3e4b64..3e4bb8, after actual camera handoff. The AI argument is the
    // inner factory's original byte, not BFPlayer::isAi (still false here).
    void finishInnerPlayerCreation(PlayerConstruction&,uint8_t aiArgument);
    int32_t requestedId()const;
    uint32_t creationCounter()const{return creationCounter_;}
    // 3e4428..3e44cc, after successful inner player creation. Insertion of an
    // existing key retains its old list, without clearing queued controls.
    std::list<AiPlayerInput>& createInputList(int32_t playerId);
    std::list<AiPlayerInput>* inputList(int32_t playerId)const;
    size_t inputListCount()const{return inputs_.size();}
    // Outer3e4428..3e46b0 after successful inner creation. Missing actual
    // IAIMain returns-1 after list insertion. Reached menu/transport/status
    // consumers remain guards; preceding writes are never rolled back.
    int32_t publishCreatedPlayer(PlayerConstruction&,uint8_t aiArgument,PlayerRenderView*,
        const ServerPlayerPublicationServices&);
    // 3e4694..3e46a0. Caller must complete intervening remote/AI/connection,
    // Main queue, view/menu/client and controlled-object phases first. Those
    // consumers are not manufactured by this explicit final counter phase.
    void finishCreation(){++creationCounter_;}
};
}
