// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_world_managers133.hpp"
#include "spawn_map.hpp"
#include "spawn_menu.hpp"
#include "binary.hpp"
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
struct SpawnUpdate {
    size_t ordinal;
    int32_t team;
    bool active;
    uint8_t x,z;
    std::array<float,3> position{};
};
std::vector<SpawnUpdate> readSpawn(net::NetworkBitReader& bits,size_t count){
    const auto width=unsigned(std::min(count,size_t(32)));
    const auto mask=bits.readUnsigned(width);
    bits.skipBits(count-width);
    const auto x86Selected=[mask](size_t ordinal){return (mask&(uint32_t(1)<<(ordinal%32)))!=0;};
    const auto ppcShiftIsNonzero=[](size_t ordinal){return ordinal%64<32;};
    bool x86Layout=false;
    if(count>32){
        // This manager has its own length-bounded descriptor. Both retail
        // senders use the same 32-bit selector but their shift instructions
        // differ above bit 31. The observed group body is exactly 21 bits.
        size_t ppcRows=0,x86Rows=0;
        for(size_t i=0;i<count;++i)if(x86Selected(i)){
            ++x86Rows;
            if(ppcShiftIsNonzero(i))++ppcRows;
        }
        constexpr size_t groupBits=4+1+8+8;
        const auto remaining=bits.remainingBits();
        demand(remaining%groupBits==0&&(remaining/groupBits==ppcRows||remaining/groupBits==x86Rows),
            "Spawn update length differs from both original server group layouts");
        x86Layout=remaining/groupBits==x86Rows;
    }
    std::vector<SpawnUpdate> update;
    for(size_t i=0;i<count;++i)if(x86Selected(i)&&(x86Layout||ppcShiftIsNonzero(i))){
        const auto team=int32_t(bits.readUnsigned(4));const bool active=bits.readBool();
        const auto x=uint8_t(bits.readUnsigned(8)),z=uint8_t(bits.readUnsigned(8));
        update.push_back({i,team,active,x,z});
    }
    return update;
}
struct ScoreUpdate {uint32_t mask=0;std::array<std::optional<int32_t>,22> values;std::optional<uint8_t> winner,victory;};
ScoreUpdate readScore(net::NetworkBitReader& bits){
    ScoreUpdate update;update.mask=bits.readUnsigned(24);
    for(unsigned i=0;i<22;++i)if(update.mask&(uint32_t(1)<<i))update.values[i]=bits.readSigned(18);
    if(update.mask&(1u<<22))update.winner=uint8_t(bits.readSigned(3));
    if(update.mask&(1u<<23))update.victory=uint8_t(bits.readSigned(3));
    return update;
}
float dimension(const std::function<float()>& read){
    demand(bool(read),"Remote spawn manager requires actual terrain dimension getters");
    const float result=read();demand(std::isfinite(result)&&result>0,"Invalid actual terrain dimension");return result;
}
uint8_t quantize(float coordinate,const std::function<float()>& read){
    demand(std::isfinite(coordinate),"Invalid original spawn group position");
    if(coordinate>dimension(read))return 255;
    if(coordinate<0)return 0;
    const float ratio=coordinate/dimension(read);return uint8_t(int32_t(255.0*double(ratio)));
}
float expand(uint8_t value,const std::function<float()>& read){const float size=dimension(read);return (float(value)/255.f)*size;}
template<class T>T number(const AiStartupCommand& c){
    demand(c.args.size()==1,"Manager command requires one original typed argument");
    T value;std::istringstream in(c.args[0]);std::string extra;
    demand(bool(in>>value)&&!(in>>extra),"Invalid manager console argument");return value;
}
bool boolean(const AiStartupCommand& c){const int value=number<int>(c);demand(value==0||value==1,"Manager bool requires0/1");return value!=0;}
}
void RemoteManagerNetworkable::advanceSample(bool initial){
    initial=initial||state_.firstUpdate;state_.firstUpdate=false;
    if(initial)state_.samples=0;
    if(!state_.samples){state_.newest=state_.oldest=0;state_.samples=1;}
    else {if(state_.samples==16){state_.oldest=(state_.oldest+1)&15;--state_.samples;}state_.newest=(state_.newest+1)&15;++state_.samples;}
}
RemoteSpawnPointManager::RemoteSpawnPointManager(std::function<float()> x,std::function<float()> z):terrainX_(std::move(x)),terrainZ_(std::move(z)){}
bool RemoteSpawnPointManager::supportsInterface(uint32_t iid)const{return iid==1||iid==0xc486||iid==0x58165ffe;}
RemoteSpawnGroup& RemoteSpawnPointManager::setGroup(uint32_t id){
    demand(!initialized()||groups_.count(id),"Spawn group layout changed after network initialization");
    // Original logs for IDs>127 but still creates/selects the unsigned map key.
    activeGroup_=id;return groups_.try_emplace(id).first->second;
}
RemoteSpawnGroup* RemoteSpawnPointManager::group(uint32_t id){const auto it=groups_.find(id);return it==groups_.end()?nullptr:&it->second;}
// Separate map at +0x48. An object-spawner group does not create a soldier spawn group.
void RemoteSpawnPointManager::addObjectSpawner(uint32_t group,uint32_t objectId){
    spawnerIdsByGroup_[group].push_back(objectId);
}
void RemoteSpawnPointManager::removeObjectSpawner(uint32_t group,uint32_t objectId){
    const auto found=spawnerIdsByGroup_.find(group);if(found==spawnerIdsByGroup_.end())return;
    auto& members=found->second;auto member=std::find(members.begin(),members.end(),objectId);
    if(member!=members.end())members.erase(member);
}
void RemoteSpawnPointManager::addPoint(uint32_t id,ObjectNode& point){
    auto& selected=setGroup(id);
    points_.push_back(&point);
    selected.points.push_back(&point);
    selected.positionDirty=true;
}
void RemoteSpawnPointManager::removePoint(uint32_t id,ObjectNode& point){
    if(auto* selected=group(id)){
        auto entry=std::find(selected->points.begin(),selected->points.end(),&point);
        if(entry!=selected->points.end()){selected->points.erase(entry);selected->positionDirty=true;}
    }
    auto entry=std::find(points_.begin(),points_.end(),&point);
    if(entry!=points_.end())points_.erase(entry);
}
AiStartupCommandResult RemoteSpawnPointManager::dispatch(const AiStartupCommand& c){
    const auto name=canonical(c.name);if(name.rfind("spawnpointmanager.",0)!=0)return {};
    const auto method=name.substr(18);
    // The installed scripts still call this old name. The original manager
    // registers groupActive only. Its console reports the lookup and continues.
    if(method=="groupstatus")throw OriginalConsoleError("Unknown object or method: "+c.name);
    if(method!="group"&&method!="groupteam"&&method!="grouppos"&&method!="groupicon"&&method!="groupactive"&&method!="groupenabletochangeteam"&&method!="onlyforhuman"&&method!="onlyforai")return {};
    try{
        if(method=="group")setGroup(number<uint32_t>(c));
        else {
            demand(activeGroup_.has_value(),"Spawn-group property requires an actual selected group");auto& g=groups_.at(*activeGroup_);
            if(method=="groupteam"){const auto value=number<int32_t>(c);if(g.teamCanChange)g.team=value;}
            else if(method=="grouppos"){
                demand(c.args.size()==1,"Group position requires one vector argument");auto text=c.args[0];for(char& ch:text)if(ch=='/')ch=' ';
                std::istringstream in(text);std::array<float,3> position;std::string extra;
                demand(bool(in>>position[0]>>position[1]>>position[2])&&!(in>>extra),"Invalid group position");
                for(float value:position)demand(std::isfinite(value),"Invalid group position");g.position=position;
            }
            else if(method=="groupicon"){demand(c.args.size()==1,"Group icon requires one string argument");g.icon=c.args[0];}
            else if(method=="groupactive")g.active=boolean(c);
            else if(method=="groupenabletochangeteam")g.teamCanChange=boolean(c);
            else if(method=="onlyforhuman")g.onlyForHuman=boolean(c);
            else g.onlyForAI=boolean(c);
        }
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
void RemoteSpawnPointManager::initializeNetwork(){
    demand(!initialized(),"Remote spawn manager baseline already initialized");
    auto baseline=std::make_unique<std::array<Record,16>>();std::vector<uint32_t> order;
    for(auto& record:*baseline)record.resize(groups_.size());
    for(const auto& entry:groups_){const auto& group=entry.second;const size_t i=order.size();
        (*baseline)[0][i]=Sample{group.team,group.active,quantize(group.position[0],terrainX_),quantize(group.position[2],terrainZ_)};
        order.push_back(entry.first);
    }
    networkOrder_=std::move(order);baseline_=std::move(baseline);
}
void RemoteSpawnPointManager::validateNetworkUpdate(net::NetworkBitReader& source)const{
    demand(initialized(),"Spawn manager receive requires its actual initialized baseline");
    auto bits=source;const auto update=readSpawn(bits,networkOrder_.size());
    // Validate dependencies before a descriptor's activity/ring can change.
    if(!update.empty()){dimension(terrainX_);dimension(terrainZ_);}
    source=bits;
}
void RemoteSpawnPointManager::receiveNetworkUpdate(net::NetworkBitReader& source,bool initial){
    demand(initialized(),"Spawn manager receive requires its actual initialized baseline");
    auto bits=source;const auto start=bits.position();auto update=readSpawn(bits,networkOrder_.size());
    for(auto& value:update)value.position={expand(value.x,terrainX_),0,expand(value.z,terrainZ_)};
    const auto previous=initial||state_.firstUpdate?0:state_.newest;advanceSample(initial);
    if(previous!=state_.newest)(*baseline_)[state_.newest]=(*baseline_)[previous];
    auto& sample=(*baseline_)[state_.newest];state_.updateStart=start;
    for(const auto& value:update){
        sample[value.ordinal]=Sample{value.team,value.active,value.x,value.z};auto& group=groups_.at(networkOrder_[value.ordinal]);
        if(group.teamCanChange)group.team=value.team;
        group.active=value.active;group.position=value.position;
    }
    source=bits;
}
bool RemoteScoreManager::supportsInterface(uint32_t iid)const{return iid==1||iid==0xc4b8||iid==0x58165ffe;}
void RemoteScoreManager::initializeNetwork(){demand(!initialized(),"Remote score manager baseline already initialized");baseline_=std::make_unique<std::array<Sample,16>>();}
void RemoteScoreManager::validateNetworkUpdate(net::NetworkBitReader& source)const{demand(initialized(),"Score manager receive requires its actual initialized baseline");auto bits=source;readScore(bits);source=bits;}
void RemoteScoreManager::receiveNetworkUpdate(net::NetworkBitReader& source,bool initial){
    demand(initialized(),"Score manager receive requires its actual initialized baseline");auto bits=source;const auto start=bits.position();const auto update=readScore(bits);
    const auto previous=initial||state_.firstUpdate?0:state_.newest;advanceSample(initial);
    if(previous!=state_.newest)(*baseline_)[state_.newest]=(*baseline_)[previous];
    auto& sample=(*baseline_)[state_.newest];state_.updateStart=start;
    for(unsigned i=0;i<22;++i)if(update.values[i]){
        const auto value=*update.values[i];sample.values[i]=value;auto& team=teams_[i/11];const auto field=i%11;
        if(field<8)team.current.count[field]=value;
        else if(field==8)team.current.total=value;
        else if(field==9)team.tickets=value<0?0:value;
        else team.field4c=value;
    }
    if(update.winner)winner_=sample.winner=*update.winner;
    if(update.victory)victoryType_=sample.victoryType=*update.victory;
    source=bits;
}
AiStartupCommandResult RemoteScoreManager::dispatch(const AiStartupCommand& c){
    const auto name=canonical(c.name);if(name.rfind("scoremanager.",0)!=0)return {};
    try{demand(c.args.size()==1,"Score weight requires one integer argument");weights.applyScript(c.name+" "+c.args[0],c.source.file);return {AiStartupCommandStatus::Applied,{}};}
    catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
const RemoteTeamScore& RemoteScoreManager::team(unsigned id)const{demand(id==1||id==2,"Invalid original score team");return teams_[id-1];}
bool RemoteScoreManager::bindHud(SpawnMenuView& view,uint32_t mode,bool playing,const SpawnMapProfile& map,bool mapFullscreen)const{
    if(!state_.samples||mode<1||mode>5)return false;
    const bool tickets=mode==2||mode==4||mode==5;
    std::array<int,3> scores{};
    for(unsigned id:{1u,2u}){
        const auto& side=team(id);
        if(tickets)scores[id]=side.tickets;
        else if(mode==1)scores[id]=side.current.count[PlayerScoreTotals::FlagCaptures];
        else scores[id]=side.current.total;
    }
    size_t total=0,allied=0,axis=0;
    if(tickets)for(const auto& point:map.controlPoints){
        if(!point.takeable)continue;
        ++total;
        if(point.team==2)++allied;
        else if(point.team==1)++axis;
    }
    const auto flag=[&](int team){
        auto found=map.teams.find(team);
        return found==map.teams.end()?std::string{}:found->second.teamFlagIcon;
    };
    bindTeamScoreHud(view,scores,conquestControlHud(total,allied,axis),flag(2),flag(1),playing,tickets&&!mapFullscreen);
    return true;
}
}
