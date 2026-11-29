// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_bitstream.hpp"
#include "player_score.hpp"
#include "ai_startup.hpp"
#include <map>
#include <memory>
namespace bf {
struct ObjectNode;
struct SpawnMenuView;
struct SpawnMapProfile;
// The existing INetworkable subobject in BFSpawnPointManager/ScoreManager is
// standalone: queryInterface(INetworkableObject) fails. These are real state
// owners, not synthetic ObjectNodes or a second network-ID registry.
struct RemoteManagerNetworkState {
    uint16_t networkId=0;
    bool ghostActive=true,firstUpdate=true;
    uint32_t samples=0,newest=0,oldest=0;
    std::optional<size_t> updateStart;
};
class RemoteManagerNetworkable {
protected:
    RemoteManagerNetworkState state_;
    void advanceSample(bool initial);
public:
    virtual ~RemoteManagerNetworkable()=default;
    virtual bool supportsInterface(uint32_t)const=0;
    virtual bool initialized()const=0;
    virtual void initializeNetwork()=0;
    virtual void validateNetworkUpdate(net::NetworkBitReader&)const=0;
    virtual void receiveNetworkUpdate(net::NetworkBitReader&,bool initial)=0;
    uint16_t networkId()const{return state_.networkId;}
    void publishNetworkId(uint16_t id){state_.networkId=id;}
    uint32_t minimumNetworkBitSize()const{return 40;}
    float priority()const{return 1.f;}
    void setGhostActive(bool value){state_.ghostActive=value;}
    const RemoteManagerNetworkState& networkState()const{return state_;}
};
struct RemoteSpawnGroup {
    std::vector<ObjectNode*> points;
    int32_t team=-1;
    std::array<float,3> position{};
    std::string icon;
    bool active=true,teamCanChange=true,positionDirty=true,fixedPosition=false;
    bool onlyForHuman=false,onlyForAI=false;
};
class RemoteSpawnPointManager final:public RemoteManagerNetworkable {
    struct Sample {int32_t team;bool active;uint8_t x,z;};
    using Record=std::vector<Sample>;
    std::unique_ptr<std::array<Record,16>> baseline_;
    std::map<uint32_t,RemoteSpawnGroup> groups_;
    std::vector<ObjectNode*> points_;
    std::map<uint32_t,std::vector<uint32_t>> spawnerIdsByGroup_;
    std::vector<uint32_t> networkOrder_;
    std::optional<uint32_t> activeGroup_;
    std::function<float()> terrainX_,terrainZ_;
public:
    // Actual terrain virtual width/depth getters; reads occur at their original
    // init/apply phases. Remote getPos uses the group's stored position.
    RemoteSpawnPointManager(std::function<float()> terrainX,std::function<float()> terrainZ);
    bool supportsInterface(uint32_t)const override;
    bool initialized()const override{return bool(baseline_);}
    RemoteSpawnGroup& setGroup(uint32_t);
    RemoteSpawnGroup* group(uint32_t);
    void addPoint(uint32_t,ObjectNode&);
    void removePoint(uint32_t,ObjectNode&);
    void addObjectSpawner(uint32_t group,uint32_t objectId);
    void removeObjectSpawner(uint32_t group,uint32_t objectId);
    const auto& objectSpawnerGroups()const{return spawnerIdsByGroup_;}
    const auto& points()const{return points_;}
    const auto& groups()const{return groups_;}
    const auto& networkOrder()const{return networkOrder_;}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    void initializeNetwork()override;
    void validateNetworkUpdate(net::NetworkBitReader&)const override;
    void receiveNetworkUpdate(net::NetworkBitReader&,bool initial)override;
};
struct RemoteTeamScore {
    PlayerScoreTotals current;
    // TeamScore's ctor does not initialize its cumulative +24..44 area.
    std::optional<PlayerScoreTotals> cumulative;
    int32_t tickets=0,field4c=0;
};
class RemoteScoreManager final:public RemoteManagerNetworkable {
    struct Sample {uint8_t winner=0,victoryType=0;std::array<int32_t,22> values{};};
    std::unique_ptr<std::array<Sample,16>> baseline_;
    std::array<RemoteTeamScore,2> teams_;
    uint8_t winner_=0,victoryType_=4;
public:
    PlayerScoreWeights weights; // Same authored score-settings owner/type.
    bool supportsInterface(uint32_t)const override;
    bool initialized()const override{return bool(baseline_);}
    void initializeNetwork()override;
    void validateNetworkUpdate(net::NetworkBitReader&)const override;
    void receiveNetworkUpdate(net::NetworkBitReader&,bool initial)override;
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    const RemoteTeamScore& team(unsigned)const;
    bool bindHud(SpawnMenuView&,uint32_t mode,bool playing,const SpawnMapProfile&,bool mapFullscreen)const;
    uint8_t winner()const{return winner_;}
    uint8_t victoryType()const{return victoryType_;}
};
}
