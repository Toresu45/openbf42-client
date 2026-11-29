// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_construction.hpp"
#include "network_bitstream.hpp"
#include <cmath>
#include <cstring>
#include <list>
#include <new>
namespace bf {
namespace {
constexpr uint32_t baseInterface=1,playerInterface=0xc3e6,networkInterface=0x58165ffe;
uint32_t respawnCounter(float value){
    // init's ble is !GT: zero, negative and unordered take the zero path.
    if(!(value>0.f))return 0;
    // Original 0x7a4420 unsigned conversion saturates at 2^32.
    if(double(value)>=4294967296.)return UINT32_MAX;
    return uint32_t(value);
}
struct ReceivedPlayerFields {
    uint32_t mask=0,group=0,remaining=0,ping=0,mode=0;
    std::array<uint32_t,8> counters{};
    int32_t score=0;
    bool field14c=false,medic=false,primaryFireHeld=false,alternateFireHeld=false,cameraFlag=false,connected=false;
    uint8_t outsideWorldElapsed=0,kit=0;
    std::array<uint32_t,3> valuesF8{};
    bool has(unsigned bit)const{return (mask&(1u<<bit))!=0;}
};
ReceivedPlayerFields readPlayerFields(net::NetworkBitReader& bits){
    // BFPlayer::setNetUpdate54934c. Ranged reads28f6ec use one more
    // bit at a power-of-two range; these are not ordinary packed bytes.
    ReceivedPlayerFields u;u.mask=bits.readUnsigned(24);
    if(u.has(1))u.group=bits.readUnsigned(8); // range0..127
    if(u.has(2))u.field14c=bits.readBool();
    for(unsigned i=0;i<8;++i)if(u.has(3+i))u.counters[i]=bits.readUnsigned(9); // range0..255
    if(u.has(11))u.score=bits.readSigned(16);
    if(u.has(12))u.medic=bits.readBool();
    if(u.has(14))u.primaryFireHeld=bits.readBool();
    if(u.has(15))u.alternateFireHeld=bits.readBool();
    if(u.has(16))u.ping=bits.readUnsigned(11); // range0..1023
    if(u.has(13))u.remaining=bits.readUnsigned(8); // intentionally follows ping
    if(u.has(18)){u.mode=bits.readUnsigned(5);u.cameraFlag=bits.readBool();}
    if(u.has(19))u.outsideWorldElapsed=uint8_t(bits.readUnsigned(9));
    for(unsigned i=0;i<3;++i)if(u.has(20+i))u.valuesF8[i]=bits.readUnsigned(9);
    if(u.has(23))u.kit=uint8_t(bits.readUnsigned(9));
    u.connected=bits.readBool(); // Always present, including an empty mask.
    return u;
}
struct PlayerReceiveBindings {
    bool applyMedic=false;
    std::function<void()> camera;
};
PlayerReceiveBindings validatePlayerBindings(const PlayerConstruction& p,const ReceivedPlayerFields& u,
    const PlayerNetworkReceiveServices& services){
    PlayerReceiveBindings result;
    if(u.has(12)&&u.medic){
        demand(bool(services.localPlayer),"BFPlayer medic update requires the actual local-player query");
        const auto* local=services.localPlayer();result.applyMedic=local&&local->team()==p.team();
        if(result.applyMedic)demand(bool(services.worldTime),"BFPlayer medic update requires actual WorldPref time");
    }
    if(u.has(18)){
        demand(p.controlState().selectedCamera&&services.cameraMode,"BFPlayer camera update lacks its selected Camera owner");
        result.camera=services.cameraMode(*p.controlState().selectedCamera,int(u.mode),u.cameraFlag);
        demand(bool(result.camera),"BFPlayer camera update lacks its actual Camera implementation");
    }
    return result;
}
}
struct PlayerConstruction::State {
    PlayerNetworkConstructionState network;
    uint32_t refs=1,flags=0; // +3c,+40
    const void* object50=nullptr;
    PlayerControlState control;
    uint32_t updateFrequency=0; // +64
    std::string spawnTemplateName; // +68
    PlayerRenderView* renderView74=nullptr;
    int32_t savedClientId=-1; // +7c
    std::optional<uint32_t> field80;
    bool ai=false; // +88; alive+89 uses the single lifecycle carrier.
    int kitNetworkId=0; // BFPlayer 0x5474ac/0x547570, distinct from the requested kit index.
    double field94=-99999.;
    uint32_t fieldA4=0;
    // BFPlayer +a8 resides on the canonical RespawnPlayer carrier.
    uint8_t fieldAC=0;
    std::array<uint32_t,9> valuesB0{};
    std::array<std::map<uint32_t,uint16_t>,3> valuesD4;
    std::array<uint32_t,12> valuesF8{};
    std::array<std::map<uint32_t,uint16_t>,3> values128;
    uint8_t field14C=0;
    uint8_t primaryFireHeld=0,alternateFireHeld=0,remote162=0,field163=0,field164=0;
    double field168=-1.;uint8_t field170=0;double field174=-1.;
    bool connected17C=false;double connected180=-1.;
    uint32_t field18C=0;
    std::array<float,4> values190{};
    int32_t field1A0=-1;
    uint32_t field1A4=0; // +1a8 uses lifecycle.punishedTeamKills.
    std::string string1AC;uint8_t field1B8=0;std::string string1BC;
    std::array<float,3> values1C8{};
};
void PlayerBaselineStorage::put(size_t index,size_t offset,uint32_t value,size_t width){
    demand(index<count&&width&&width<=4&&offset<=stride&&width<=stride-offset,"Player baseline write outside actual allocated slot");
    const size_t start=index*stride+offset;
    for(size_t i=0;i<width;++i){bytes_[start+i]=uint8_t(value>>(8*(width-i-1)));written_.set(start+i);}
}
void PlayerBaselineStorage::copySlot(size_t destination,size_t source){
    demand(destination<count&&source<count,"Player baseline copy outside actual allocated slots");
    if(destination==source)return;
    for(size_t i=0;i<stride;++i){bytes_[destination*stride+i]=bytes_[source*stride+i];written_[destination*stride+i]=written_[source*stride+i];}
}
bool PlayerBaselineStorage::written(size_t index,size_t offset,size_t width)const{
    demand(index<count&&width&&offset<=stride&&width<=stride-offset,"Player baseline read outside actual allocated slot");
    for(size_t i=0;i<width;++i)if(!written_.test(index*stride+offset+i))return false;return true;
}
uint32_t PlayerBaselineStorage::read(size_t index,size_t offset,size_t width)const{
    demand(width<=4&&written(index,offset,width),"Native guard: original player baseline bytes have no established write");
    uint32_t value=0;for(size_t i=0;i<width;++i)value=(value<<8)|bytes_[index*stride+offset+i];return value;
}
PlayerConstruction::PlayerConstruction(const PlayerConstructionServices& services):
    state_(std::make_unique<State>()),pendingLifecycle_(RespawnPlayer{-1,0,false,-1.f,0,-1}){
    demand(services.memory,"BFPlayer construction requires actual shared NetworkableBase memory configuration");
    // The original allocator compares complete BFPlayer size, while its
    // inlined base constructor independently compares base size0x34.
    demand(services.memory->blockSize<=0x1d4,"BFPlayer memory-pool allocation branch has no concrete native pool owner");
    state_->network.field24=uint8_t(services.memory->blockSize>0x34);
    state_->network.priority=1.f;
    // Constructor ignores init's bool return, retaining null on allocation
    // failure. This allocates actual storage rather than calling a success stub.
    initializeNetworkBaseline();
    state_->network.priority=-1.f;
    state_->values1C8={0.f,0.f,0.f};
}
PlayerConstruction::~PlayerConstruction()=default;
RespawnPlayer& PlayerConstruction::lifecycle(){
    if(native_)return native_->player;
    demand(pendingLifecycle_.has_value(),"Player constructor lifecycle has no actual owner");
    pendingLifecycle_->id=identity_.id();return *pendingLifecycle_;
}
const RespawnPlayer& PlayerConstruction::lifecycle()const{
    if(native_)return native_->player;
    demand(pendingLifecycle_.has_value(),"Player constructor lifecycle has no actual owner");return *pendingLifecycle_;
}
bool PlayerConstruction::initializeNetworkBaseline(){
    demand(!native_,"Player baseline re-init after native camera/control admission needs actual selected Camera bindings");
    baseline_.reset(new(std::nothrow) PlayerBaselineStorage);
    if(!baseline_)return false;
    const auto index=state_->network.baselineIndex;
    demand(index<PlayerBaselineStorage::count,"Native guard: original player baseline index exceeds allocated storage");
    auto put=[&](size_t offset,uint32_t value,size_t width=4){baseline_->put(index,offset,value,width);};
    const auto& life=lifecycle();
    put(0x40,uint32_t(life.requestedGroup));
    if(life.requestedGroup<0||life.requestedGroup>127)put(0x40,0);
    put(0x44,state_->field14C,1);
    for(size_t i=0;i<state_->valuesB0.size();++i)put(8+i*4,state_->valuesB0[i]);
    put(0x45,state_->field164,1);put(0x46,state_->primaryFireHeld,1);put(0x47,state_->alternateFireHeld,1);
    put(0x2c,uint32_t(life.team));put(0x50,state_->fieldA4,2);
    put(0x4c,respawnCounter(life.remaining));
    demand(!state_->control.selectedCamera,"Player baseline selected Camera getters require actual object ID/type producers");
    put(0x3c,0);put(0x54,0,1);
    const float rounded=float(std::floor(double(state_->values190[0])));
    demand(std::isfinite(rounded)&&double(rounded)>=INT32_MIN&&double(rounded)<2147483648.,
        "Native guard: player baseline floor/fctiwz outside established signed conversion range");
    put(0x52,uint32_t(int32_t(rounded)),1);
    for(size_t i=0;i<3;++i)put(0x30+i*4,state_->valuesF8[i]);
    put(0x53,uint32_t(kit()),1);
    return true;
}
const PlayerNetworkConstructionState& PlayerConstruction::networkState()const{return state_->network;}
void PlayerConstruction::publishNetworkId(uint16_t id){state_->network.networkId=id;}
uint32_t PlayerConstruction::minimumNetworkBitSize()const{return 0x30;}
bool PlayerConstruction::ghostActive()const{return state_->network.field14!=0;}
void PlayerConstruction::setGhostActive(bool value){state_->network.field14=uint8_t(value);}
void PlayerConstruction::validateNetworkUpdate(net::NetworkBitReader& bits,const PlayerNetworkReceiveServices& services)const{
    auto next=bits;const auto fields=readPlayerFields(next);validatePlayerBindings(*this,fields,services);bits=next;
}
void PlayerConstruction::receiveNetworkUpdate(net::NetworkBitReader& bits,float time,bool initial,const PlayerNetworkReceiveServices& services){
    demand(std::isfinite(time),"Invalid BFPlayer network timestamp");
    demand(baseline_!=nullptr,"BFPlayer network update lacks its actual baseline allocation");
    demand(bits.position()<=UINT32_MAX,"BFPlayer source bit position exceeds original storage");
    auto next=bits;const auto u=readPlayerFields(next);const auto binding=validatePlayerBindings(*this,u,services);
    std::optional<double> medicTime;
    if(binding.applyMedic){medicTime=services.worldTime();demand(std::isfinite(*medicTime),"Invalid BFPlayer WorldPref time");}
    auto& network=state_->network;
    demand(network.field2c<=16&&network.baselineIndex<16&&network.field34<16,"Invalid BFPlayer receive ring");
    network.field38=uint32_t(bits.position());
    if(network.field25){network.field25=0;initial=true;}
    if(initial)network.field2c=0;
    uint32_t previous=0;
    if(!network.field2c){network.baselineIndex=0;network.field34=0;network.field2c=1;}
    else{
        if(network.field2c==16){network.field34=(network.field34+1)&15;--network.field2c;}
        previous=network.baselineIndex;network.baselineIndex=(previous+1)&15;++network.field2c;
    }
    const auto index=network.baselineIndex;baseline_->copySlot(index,previous);
    auto put=[&](size_t offset,uint32_t value,size_t width=4){baseline_->put(index,offset,value,width);};
    uint32_t timestamp;std::memcpy(&timestamp,&time,sizeof timestamp);put(0,timestamp);
    if(u.has(1))put(0x40,u.group);
    if(u.has(2))put(0x44,u.field14c,1);
    for(unsigned i=0;i<8;++i)if(u.has(3+i))put(8+i*4,u.counters[i]);
    if(u.has(11))put(0x28,uint32_t(u.score));
    if(u.has(12))put(0x45,u.medic,1);
    if(u.has(14))put(0x46,u.primaryFireHeld,1);
    if(u.has(15))put(0x47,u.alternateFireHeld,1);
    if(u.has(16))put(0x50,u.ping,2);
    if(u.has(13))put(0x4c,u.remaining);
    if(u.has(18)){put(0x3c,u.mode);put(0x54,u.cameraFlag,1);}
    if(u.has(19))put(0x52,u.outsideWorldElapsed,1);
    for(unsigned i=0;i<3;++i)if(u.has(20+i))put(0x30+i*4,u.valuesF8[i]);
    if(u.has(23))put(0x53,u.kit,1);
    state_->connected17C=u.connected; // Receiver does not change connected180.
    if(u.has(1))setSpawnGroup(int(u.group));
    if(u.has(2))state_->field14C=uint8_t(u.field14c);
    if(u.has(12)){
        if(!u.medic){state_->field164=0;state_->field168=0.;} // Actual double7e6af8, distinct from ctor -1.
        else if(binding.applyMedic){state_->field164=1;state_->field168=*medicTime;}
    }
    if(u.has(14))state_->primaryFireHeld=uint8_t(u.primaryFireHeld);
    if(u.has(15))state_->alternateFireHeld=uint8_t(u.alternateFireHeld);
    for(unsigned i=0;i<6;++i)if(u.has(3+i))state_->valuesB0[i]=u.counters[i];
    if(u.has(11))state_->valuesB0[8]=uint32_t(u.score);
    for(unsigned i=6;i<8;++i)if(u.has(3+i))state_->valuesB0[i]=u.counters[i];
    if(u.has(16))state_->fieldA4=uint16_t(u.ping);
    if(u.has(13))lifecycle().remaining=float(u.remaining);
    if(u.has(18))binding.camera();
    if(u.has(19))state_->values190[0]=float(u.outsideWorldElapsed);
    for(unsigned i=0;i<3;++i)if(u.has(20+i))state_->valuesF8[i]=u.valuesF8[i];
    if(u.has(23))setKit(u.kit);
    bits=next;
}
void PlayerConstruction::setWeaponStatistic(PlayerWeaponStatistic kind,uint32_t templateId,uint16_t count){
    state_->valuesD4.at(static_cast<size_t>(kind))[templateId]=count;
}
const std::map<uint32_t,uint16_t>& PlayerConstruction::weaponStatistics(PlayerWeaponStatistic kind)const{
    return state_->valuesD4.at(static_cast<size_t>(kind));
}
PlayerReplicatedState PlayerConstruction::replicatedState()const{
    PlayerReplicatedState result;
    std::copy_n(state_->valuesB0.begin(),8,result.scoreCounters.begin());
    std::memcpy(&result.score,&state_->valuesB0[8],sizeof result.score);
    result.ping=state_->fieldA4;result.callForMedic=state_->field164!=0;result.callForMedicTime=state_->field168;
    result.field14c=state_->field14C;result.primaryFireHeld=state_->primaryFireHeld;result.alternateFireHeld=state_->alternateFireHeld;
    result.outsideWorldElapsed=state_->values190[0];std::copy_n(state_->valuesF8.begin(),3,result.valuesF8.begin());return result;
}
bool PlayerConstruction::supportsInterface(uint32_t id)const{return id==baseInterface||id==playerInterface||id==networkInterface;}
uint32_t PlayerConstruction::referenceCount()const{return state_->refs;}
uint32_t PlayerConstruction::updateFrequency()const{return state_->updateFrequency;}
bool PlayerConstruction::isAi()const{return state_->ai;}
bool PlayerConstruction::isRemote()const{return state_->remote162!=0;}
bool PlayerConstruction::isConnected()const{return state_->connected17C;}
double PlayerConstruction::connectedTime()const{return state_->connected180;}
PlayerRenderView* PlayerConstruction::renderView()const{return state_->renderView74;}
void PlayerConstruction::setRenderView(PlayerRenderView* view){state_->renderView74=view;}
void PlayerConstruction::setIsAi(bool value){
    demand(!native_||native_->bot==value,"Changing BFPlayer AI flag requires rebuilding native immutable presentation ownership");
    state_->ai=value;aiSetterSeen_=true;
}
void PlayerConstruction::setIsRemote(bool value){state_->remote162=uint8_t(value);}
void PlayerConstruction::setNetworkField19c(float value){state_->values190[3]=value;}
float PlayerConstruction::networkField19c()const{return state_->values190[3];}
void PlayerConstruction::setConnected(bool value,const std::function<double()>& clock){
    state_->connected17C=value;
    if(value){demand(bool(clock),"BFPlayer connected state requires the actual original clock producer");state_->connected180=clock();}
}
void PlayerConstruction::setTeam(int value,const std::function<const PlayerConstruction*()>& local,const std::function<void()>& language){
    auto& life=lifecycle();if(life.team!=value)life.requestedGroup=0;life.team=value;
    demand(bool(local),"BFPlayer setTeam requires the actual PlayerManager local-player query");
    if(local()==this){demand(bool(language),"Local BFPlayer setTeam requires actual Setup language update");language();}
}
int PlayerConstruction::team()const{return lifecycle().team;}
void PlayerConstruction::setSpawnGroup(int value){lifecycle().requestedGroup=value;}
int PlayerConstruction::spawnGroup()const{return lifecycle().requestedGroup;}
void PlayerConstruction::setKitNetworkId(uint16_t value){state_->kitNetworkId=value;}
int PlayerConstruction::kitNetworkId()const{return state_->kitNetworkId;}
void PlayerConstruction::setKit(int value){if(native_)native_->requestedKit=value;else pendingKit_=value;}
int PlayerConstruction::kit()const{
    const auto& value=native_?native_->requestedKit:pendingKit_;demand(value.has_value(),"Actual BFPlayer kit field lost its producer");return *value;
}
bool PlayerConstruction::alive()const{return lifecycle().alive;}
void PlayerConstruction::setAlive(bool value){lifecycle().alive=value;}
const std::string& PlayerConstruction::spawnTemplateName()const{return state_->spawnTemplateName;}
void PlayerConstruction::setSpawnTemplateName(std::string value){state_->spawnTemplateName=std::move(value);}
float PlayerConstruction::respawnRemaining()const{return lifecycle().remaining;}
SoldierPlayerOwner& PlayerConstruction::materialize(SoldierPlayerOwners& owners,AiPlayerIdentityBindings& bindings){
    demand(!native_&&aiSetterSeen_&&identity_.id()>=0,"Native BFPlayer materialization needs assigned identity and actual server AI setter phase");
    demand(pendingLifecycle_.has_value()&&pendingKit_.has_value(),"Native BFPlayer materialization lacks original constructor state");
    demand(!pendingLifecycle_->alive,"Native BFPlayer materialization must precede actual actor/Kit admission");
    auto initial=*pendingLifecycle_;initial.id=identity_.id();
    auto& owner=owners.add(initial,state_->ai);
    bindings.bind(identity_,owner);
    if(state_->control.defaultCamera.has_value()||state_->control.controlled||state_->control.selectedCamera)
        owner.bindCanonicalControl(state_->control.controlled);
    owner.requestedKit=*pendingKit_;
    native_=&owner;pendingLifecycle_.reset();pendingKit_.reset();
    return owner;
}
bool PlayerConstruction::hasEstablishedDefaultCamera()const{return state_->control.defaultCamera.has_value();}
PlayerControlState& PlayerConstruction::controlState(){return state_->control;}
const PlayerControlState& PlayerConstruction::controlState()const{return state_->control;}
std::unique_ptr<PlayerConstruction> originalCreateBfPlayerConstruction(uint32_t iid,const void* outer,const PlayerConstructionServices& services){
    if(outer)return {};
    auto player=std::make_unique<PlayerConstruction>(services);
    if(!player->supportsInterface(iid))return {};
    return player;
}
}
