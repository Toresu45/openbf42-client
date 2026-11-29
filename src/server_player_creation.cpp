// SPDX-License-Identifier: GPL-3.0-or-later
#include "server_player_creation.hpp"
#include "ai_player_identity.hpp"
#include "player_manager.hpp"
#include "object_template_registry.hpp"
#include "object_free_camera_owner.hpp"
#include "player_control_transition.hpp"
#include "free_camera_networkable.hpp"
#include "scene.hpp"
#include "system_exact_time.hpp"
#include <cstring>
namespace bf {
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner& camera,simd::float3 position,
    simd::float3 rotation,uint32_t requested,bool onlyActive,PlayerNetworkRegistration& network,
    const PlayerNetworkGameBinding& game,const ObjectNetworkRegistrationServices& objectServices,
    PlayerNetworkServerClients& clients,ObjectNode*& activeObject){
    return originalCreateServerFreeCamera(camera,position,rotation,requested,onlyActive,[&network]{return &network;},
        game,objectServices,&clients,&activeObject);
}
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner& camera,simd::float3 position,
    simd::float3 rotation,uint32_t requested,bool onlyActive,const std::function<PlayerNetworkRegistration*()>& actualNetwork,
    const PlayerNetworkGameBinding& game,const ObjectNetworkRegistrationServices& objectServices,
    PlayerNetworkServerClients& clients,ObjectNode*& activeObject){
    return originalCreateServerFreeCamera(camera,position,rotation,requested,onlyActive,actualNetwork,
        game,objectServices,&clients,&activeObject);
}
ObjectNode& originalCreateServerFreeCamera(ObjectFreeCameraOwner& camera,simd::float3 position,
    simd::float3 rotation,uint32_t requested,bool onlyActive,const std::function<PlayerNetworkRegistration*()>& actualNetwork,
    const PlayerNetworkGameBinding& game,const ObjectNetworkRegistrationServices& objectServices,
    PlayerNetworkServerClients* clients,ObjectNode** activeObject){
    // The admitted FreeCameraTemplate has no IPlayerControlObjectTemplate
    // interface, so the original pre-construction proximity scan is absent.
    camera.construct();auto& object=camera.object();
    demand(!object.parent&&!object.firstChild,"Server FreeCamera creation requires its actual empty root factory");
    if(simd::any(position!=simd::float3{0,0,0})||simd::any(rotation!=simd::float3{0,0,0})){
        // Direct virtual7ff064, not PhysicsNode's upstream finite-value gate.
        object.world.columns[3].xyz=position;object.updatePoseFlags(0x00500020);
        // getTransformation7fadd4 selects absolute on this new root;81eeb0
        // resets only the3x3 and rotates current local axes Y,X,Z. Preserve
        // translation and homogeneous values from the actual copied matrix.
        auto matrix=object.worldTransform();const auto changed=placementTransform(simd::float3{0,0,0},rotation);
        for(unsigned i=0;i<3;++i)matrix.columns[i].xyz=changed.columns[i].xyz;
        object.world=matrix;object.updatePoseFlags(0x00500020); //7fe770 via7fac70.
    }
    object.updateFlags(0x40000);camera.initialize();
    if(auto* component=camera.networkable()){
        component->setCreateObjectFlag(1);
        demand(bool(actualNetwork),"Server object registration requires actual NetworkManager association");
        auto* network=actualNetwork();demand(network,"Native guard: server object registration dereferences absent NetworkManager");
        network->addObject(object,uint16_t(requested),game,objectServices);
        demand(clients,"Server camera publication requires actual server clients");
        clients->publishCreatedObject(onlyActive);
    }
    demand(activeObject,"Server camera creation requires actual active-object owner");
    *activeObject=&object; // ObjectManager+5c/833040, after client publication.
    return object;
}
void originalAssignCreatedServerPlayerCamera(PlayerConstruction& player,ObjectFreeCameraOwner& camera,
    const std::string& name,const PlayerControlServices& controls){
    demand(camera.initialized(),"Server player camera must complete actual construction/init first");
    camera.setName(name+"_Camera");
    PlayerControlTransitions::setDefaultVehicle(player,&camera.object());
    PlayerControlTransitions::setDefaultCamera(player,&camera.object(),controls);
    PlayerControlTransitions::setVehicle(player,&camera.object(),-1,controls);
}
ServerPlayerIdentityCreation::ServerPlayerIdentityCreation(PlayerManager& manager,int32_t count,int32_t maximum,
    const std::string& name,int32_t id):ServerPlayerIdentityCreation([&manager]{return &manager;},count,maximum,name,id){}
ServerPlayerIdentityCreation::ServerPlayerIdentityCreation(std::function<PlayerManager*()> manager,int32_t count,int32_t maximum,
    const std::string& name,int32_t id):manager_(std::move(manager)),requestedId_(id){
    if(count>=maximum){capacityRejected_=true;return;}
    baseName_=name.substr(0,23);phase_=Phase::Base;
}
PlayerConstruction* ServerPlayerIdentityCreation::advance(){
    if(!pending())return player_;
    std::string candidate=baseName_;
    if(phase_==Phase::RequestedId)candidate+="_"+std::to_string(requestedId_);
    else if(phase_==Phase::Suffix){
        int32_t signedSuffix;std::memcpy(&signedSuffix,&suffix_,sizeof(signedSuffix));
        candidate+="_"+std::to_string(signedSuffix);
    }
    demand(bool(manager_),"Server player retry requires actual current PlayerManager association");
    auto* manager=manager_();demand(manager,"Native guard: server creation dereferences absent PlayerManager");
    player_=manager->createPlayer(PlayerConstruction::classId,candidate,requestedId_);
    if(player_){
        creationName_=phase_==Phase::Base?baseName_:player_->identity().name();phase_=Phase::Done;
    }else if(phase_==Phase::Base)phase_=Phase::RequestedId;
    else if(phase_==Phase::RequestedId)phase_=Phase::Suffix;
    else ++suffix_; // PPC addi wraps the signed formatting bits at32 bits.
    return player_;
}
const std::string& ServerPlayerIdentityCreation::creationName()const{
    demand(player_&&!pending(),"Server camera name requires completed actual player creation");return creationName_;
}
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerManager& manager,PlayerConstruction& player,const ObjectTemplateRegistry& templates,const RespawnClock& clock,
    int requested,uint8_t force,float one,float two,const std::function<uint32_t()>& random,const std::function<void()>& language){
    demand(manager.findId(player.identity().id())==&player,"Server preparation lacks its actual registered player");
    return originalPrepareCreatedServerPlayer(player,templates,clock,requested,
        {[&manager]{return &manager;},[force]{return force;},[one,two]{return std::array<float,2>{one,two};},random,language});
}
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerConstruction& player,const ObjectTemplateRegistry& templates,const RespawnClock& clock,
    int requested,const ServerPlayerPreparationSources& sources){
    return originalPrepareCreatedServerPlayer(player,templates,&clock,requested,sources);
}
std::shared_ptr<const ObjectTemplateDeclaration> originalPrepareCreatedServerPlayer(
    PlayerConstruction& player,const ObjectTemplateRegistry& templates,const RespawnClock* clock,
    int requested,const ServerPlayerPreparationSources& sources){
    auto camera=templates.find("MultiPlayerFreeCamera");
    if(!camera)return {};
    demand(clock,"Server preparation requires actual respawn owner");
    player.respawnState().remaining=clock->joinDelay();
    bool choose=requested==0;
    if(!choose){demand(bool(sources.forceTeamSwitch),"Server preparation requires actual force-team byte");choose=sources.forceTeamSwitch()==1;}
    int team=requested;
    if(choose){
        demand(bool(sources.playerManager),"Team balance requires actual PlayerManager association");
        auto* manager=sources.playerManager();demand(manager,"Native guard: team balance dereferences absent PlayerManager");
        demand(bool(sources.teamWeights),"Team balance requires actual server weight fields");
        const auto weights=sources.teamWeights();team=manager->teamToAdd(weights[0],weights[1],sources.random);
    }
    player.setTeam(team,[&]()->const PlayerConstruction*{
        demand(bool(sources.playerManager),"Team setter requires actual current PlayerManager association");
        auto* manager=sources.playerManager();demand(manager,"Native guard: team setter dereferences absent PlayerManager");
        return manager->localHumanPlayer();
    },sources.localLanguageUpdate);
    return camera;
}
void AiNewPlayerQueue::add(PlayerConstruction* player){players_.push_back(player);}
PlayerConstruction* AiNewPlayerQueue::pop(){
    if(players_.empty())return nullptr;
    auto* player=players_.front();players_.pop_front();return player;
}
namespace {
int32_t signedCounter(uint32_t bits){int32_t value;std::memcpy(&value,&bits,sizeof value);return value;}
}
int32_t ServerPlayerCreationRecords::humanCount()const{return signedCounter(humanCount_);}
int32_t ServerPlayerCreationRecords::totalCount()const{
    demand(totalCount_.has_value(),"Game total-player count requires its actual server-init producer");return signedCounter(*totalCount_);
}
void ServerPlayerCreationRecords::setMaximumPlayers(int32_t count){
    // The local host uses the full team percentage. No network transport is attached.
    maximumPlayers_=std::min(count,playerLimit);
}
void ServerPlayerCreationRecords::initializePlayerCounters(){
    humanCount_=0;totalCount_=0;maximumPlayers_=16;creationCounter_=0;
}
void ServerPlayerCreationRecords::finishInnerPlayerCreation(PlayerConstruction& player,uint8_t aiArgument){
    player.setSpawnGroup(0);
    // This is the executable's literal initial value for both teams. Actual
    // team skin selection at spawn is later; do not substitute it here.
    player.setSpawnTemplateName("USSoldier");
    player.setAlive(false);
    if(!aiArgument)++humanCount_;
    demand(totalCount_.has_value(),"Inner player creation reached an uninitialized Game total count");
    ++*totalCount_;
}
int32_t ServerPlayerCreationRecords::requestedId()const{
    return originalServerRequestedPlayerId(creationCounter_);
}
std::list<AiPlayerInput>& ServerPlayerCreationRecords::createInputList(int32_t id){
    auto input=std::make_unique<std::list<AiPlayerInput>>();
    auto found=inputs_.find(id);
    // Retail ignores insert_one's duplicate result and loses the new list.
    // Preserve its observable retained map entry; native ownership releases
    // the unused allocation rather than reproducing that allocation leak.
    if(found!=inputs_.end())return *found->second;
    auto* out=input.get();inputs_.emplace(id,std::move(input));return *out;
}
std::list<AiPlayerInput>* ServerPlayerCreationRecords::inputList(int32_t id)const{
    const auto found=inputs_.find(id);return found==inputs_.end()?nullptr:found->second.get();
}
int32_t ServerPlayerCreationRecords::publishCreatedPlayer(PlayerConstruction& player,uint8_t ai,
    PlayerRenderView* view,const ServerPlayerPublicationServices& s){
    createInputList(player.identity().id());
    if(ai==1){
        demand(bool(s.aiMain),"Player publication requires actual IAIMain association");
        auto* main=s.aiMain(); // Captured once, retained across clock/ID queries.
        if(!main)return -1;
        player.setIsRemote(true);player.setIsAi(true);
        player.setConnected(true,[&]{
            demand(s.clock,"Connected player requires actual System exact-time owner");return s.clock->getExactTime();});
        const auto id=player.identity().id();
        demand(bool(s.playerManager),"Server getPlayer requires the actual current PlayerManager association");
        auto* manager=s.playerManager();demand(manager,"Native guard: original server getPlayer dereferences absent PlayerManager");
        main->add(manager->findId(id)); // Original permits a null lookup payload.
    }else{player.setIsAi(false);player.setIsRemote(false);}
    player.setRenderView(view);
    demand(bool(s.menu),"Player publication requires actual BfMenu association");
    const auto menu=s.menu();
    demand(menu&&menu->source,"Native guard: original player publication dereferences absent BfMenu");
    demand(bool(menu->mapNode),"Player publication requires actual BfMenu MapNode field");
    demand(!menu->mapNode(),"Present MenuMapNode requires original profile/BuddyList script execution");
    demand(s.clients,"Player publication requires actual server client map");
    s.clients->publishCreatedPlayer(player);
    const auto* defaultObject=player.identity().defaultVehicle();
    const auto* controlled=player.controlState().controlled;
    demand(controlled==defaultObject,"Changed player control requires original sendVehicleStatus consumer");
    finishCreation();
    return player.identity().id();
}
}
