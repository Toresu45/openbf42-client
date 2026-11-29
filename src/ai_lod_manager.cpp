// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_lod_manager.hpp"
#include "ai_bot_construction.hpp"
#include "ai_object_physical.hpp"
#include "player_render_view.hpp"
#include "binary.hpp"
#include <cmath>
#include <locale>
#include <sstream>
#pragma STDC FP_CONTRACT OFF

namespace bf {
AiLodThresholds originalAiLodThresholds(int previous){
    if(previous==0)return {0x1.0cccccp+0f,1.5f}; //3f866666,3fc00000
    if(previous==1)return {0x1.e66666p-1f,0x1.933334p+0f}; //3f733333,3fc9999a
    return {1.f,0x1.6cccccp+0f}; //LOD2 and all other signed values.
}
float originalAiLodDistanceRatio(simd::float3 player,simd::float3 equipment,
    float speed,float speedFactor,float playerDistance){
    const float dy=player.y-equipment.y,dx=player.x-equipment.x,dz=player.z-equipment.z;
    const float square=std::fma(dz,dz,std::fma(dx,dx,float(dy*dy)));
    const float distance=float(std::sqrt(double(square))); //sqrt then frsp.
    // PPC fnmsubs rounds before negating (except NaN). ARM's negative FMA
    // negates its operands instead. Clang folds even -std::fma into that ARM
    // operation, losing -0 at exact cancellation: retain the rounded boundary.
    const volatile float rounded=std::fma(speed,speedFactor,-distance);
    const float difference=rounded;
    const float adjusted=std::isnan(difference)?difference:-difference;
    return adjusted/playerDistance;
}
AiLodManager::AiLodManager(float basic,float speedFactor,AiPlayerSharedState& shared,
    AiLodManagerServices services,AiLodManager*& published)
    :shared_(shared),services_(std::move(services)),published_(published),distances_(basic),speedFactor_(speedFactor){
    //736788..73679c wrote every field above before updateAllPlayers. An
    // existing singleton never suppresses construction/update of this object.
    updateAllPlayers();
    if(!published_)published_=this; //7367a4: only after all real player work.
}
AiLodManager::~AiLodManager(){
    if(published_==this)published_=nullptr;
    // Declaration order destroys visited IDs before owned PlayerLODStats,
    // matching736814..736820; each stats record owns its actual AIPlayer.
}
PlayerManager& AiLodManager::playerManager()const{
    demand(bool(services_.publishedPlayerManager),"AILODManager lacks the actual PlayerManager publication");
    auto* manager=services_.publishedPlayerManager();
    demand(manager,"AILODManager reached a null actual PlayerManager");return *manager;
}
void AiLodManager::updateStats(AiLodPlayerStats& stats,float basic,float speedFactor){
    demand(bool(stats.player),"PlayerLODStats lacks its owned AIPlayer wrapper");
    simd::float4x4 camera;
    stats.player->getCameraLookAtTransformation(camera,services_.camera);
    stats.position={camera.columns[3].x,camera.columns[3].y,camera.columns[3].z};
    float speed=0; //8efebc, not a guessed normal/maximum speed.
    if(stats.player->getIsAlive()){
        const void* object=stats.player->getCurrentVehicle(services_.association);
        // Original repeats the camera query even when actual IAIObject is null.
        stats.player->getCameraLookAtTransformation(camera,services_.camera);
        stats.position={camera.columns[3].x,camera.columns[3].y,camera.columns[3].z};
        if(object){
            const int side=stats.player->getSide();
            demand(bool(services_.objectInformation),"PlayerLODStats lacks actual side-specific IAIObject Information lookup");
            const uint32_t handle=services_.objectInformation(object,side);
            demand(bool(services_.publishedInformation),"PlayerLODStats lacks the actual Information pool publication");
            const auto* pool=services_.publishedInformation();
            demand(pool,"PlayerLODStats reached a null actual Information pool");
            // The original dereferences the global pool even for low16==0.
            if(const auto* information=pool->lookup(handle)){
                demand(bool(services_.informationTypes),"PlayerLODStats lacks actual Information type bits");
                if(services_.informationTypes(information)&4u){
                    demand(bool(services_.mobileSpeedMagnitude),"PlayerLODStats lacks its actual Mobile speed magnitude");
                    speed=services_.mobileSpeedMagnitude(information);
                }
            }
        }
    }
    stats.distance=std::fma(speedFactor,speed,basic); //fmadds then stfs7366ec.
    auto* player=stats.player->getBFPlayer();
    demand(player,"PlayerLODStats reached an unbound BFPlayer for FOV");
    demand(bool(services_.playerRenderView),"PlayerLODStats lacks actual BFPlayer RenderView ownership");
    auto* view=services_.playerRenderView(*player);
    demand(view,"PlayerLODStats reached a null actual BFPlayer RenderView");
    const float modifier=view->fieldOfViewModifier();
    stats.distance=stats.distance*modifier; //Separate fmuls, no contraction.
}
bool AiLodManager::updatePlayer(PlayerConstruction* player){
    if(!enabled_)return true; //Original does not dereference player here.
    demand(player,"AILODManager reached a null player list entry");
    if(player->isAi())return false;
    if(!player->isConnected())return false;
    auto found=stats_.find(player->identity().id());
    if(found!=stats_.end()){
        updateStats(found->second,distances_.basicDistance(),speedFactor_);
        visited_.insert(found->first); //Existing entry retains its original wrapper.
    }else{
        auto* native=player->nativeOwner();
        demand(native,"Connected human BFPlayer lacks its actual native ownership binding");
        AiLodPlayerStats value;
        value.player=std::make_unique<AiPlayerOwner>(shared_,native);
        // New map ownership precedes the first camera/update; a reached native
        // guard retains that actual entry instead of rolling back old writes.
        auto inserted=stats_.emplace(player->identity().id(),std::move(value));
        updateStats(inserted.first->second,distances_.basicDistance(),speedFactor_);
        visited_.insert(player->identity().id());
    }
    return true;
}
void AiLodManager::pruneUnvisited(){
    //736ca0 compares counts first, not set equality. Preserve the fast path.
    if(visited_.size()==stats_.size())return;
    for(auto it=stats_.begin();it!=stats_.end();){
        if(!visited_.count(it->first))it=stats_.erase(it);else ++it;
    }
}
void AiLodManager::updateAllPlayers(){
    if(!enabled_)return;
    const auto& list=playerManager().players(); //Actual list captured once.
    visited_.clear();
    for(auto* player:list)updatePlayer(player);
    pruneUnvisited();visited_.clear();
}
void AiLodManager::updatePlayers(){
    auto* current=playerManager().findId(playerCursor_);
    if(!current){
        const auto& list=playerManager().players();
        if(list.empty()){visited_.clear();return;} //No prune/cursor write.
        current=list.front();
    }
    auto* first=current;unsigned successful=0;
    do{
        if(!current||successful>=3)break;
        if(updatePlayer(current))++successful;
        const auto id=current->identity().id();
        current=playerManager().nextFromId(id); //ID-map next with wrap, not list order.
    }while(current!=first);
    if(!current){pruneUnvisited();visited_.clear();playerCursor_=-1;return;}
    playerCursor_=current->identity().id();
    const auto& list=playerManager().players();
    if(!list.empty()&&playerCursor_==list.front()->identity().id()){
        pruneUnvisited();visited_.clear();
    }
}
bool AiLodManager::updateBot(AiBotMainOwner& bot,const AiLodBotServices& services){
    return updateBot(bot,services,{});
}
bool AiLodManager::updateBot(AiBotMainOwner& bot,const AiLodBotServices& services,const std::optional<AiLodObserver>& local){
    const int previous=bot.lod;
    bot.lod=2; //7036cc store precedes isDead and every Information query.
    if(originalAiBotIsDead(bot.lifecycle,[&]{return bot.player().getIsAlive();}))return false;
    const uint32_t equipment=bot.currentEquipment;
    demand(bool(services.publishedInformation),"LOD bot update lacks the actual Information publication");
    const auto* pool=services.publishedInformation();
    demand(pool,"LOD bot update reached a null actual Information pool");
    const void* information=pool->lookup(equipment); //Required even for index0.
    if(!information)return false;
    demand(bool(services.informationObject),"LOD bot update lacks the Information's actual AIObject");
    const void* object=services.informationObject(information); //Raw+20 captured first.
    std::function<simd::float3()> read;
    if(services.readPosition)read=services.readPosition(information);
    else{
        demand(bool(services.informationPosition),"LOD bot update lacks actual Information position");
        const auto* position=services.informationPosition(information);
        if(position)read=[position]{return *position;};
    }
    const auto thresholds=originalAiLodThresholds(previous);
    float speed=0;
    demand(bool(services.informationTypes),"LOD bot update lacks actual Information type bits");
    if(services.informationTypes(information)&4u){
        demand(bool(services.mobileSpeedMagnitude),"LOD bot update lacks actual Mobile speed magnitude");
        speed=services.mobileSpeedMagnitude(information);
    }
    auto observe=[&](const AiLodObserver& stat){
        demand(bool(read),"LOD bot update reached a null captured Information position");
        const float ratio=originalAiLodDistanceRatio(simd::float3{stat.position[0],stat.position[1],stat.position[2]},
            read(),speed,speedFactor_,stat.distance);
        if(ratio<thresholds.near){
            bot.lod=0;
            if(previous!=0){
                demand(object,"LOD bot wake reached a null captured AIObject");
                demand(bool(services.objectFlags),"LOD bot wake lacks actual AIObject plugin flags");
                if((services.objectFlags(object)&4u)&&(services.objectFlags(object)&2u)){
                    demand(bool(services.physicalPlugin),"LOD bot wake lacks its actual Physical plugin");
                    const auto physical=services.physicalPlugin(object);
                    demand(bool(physical.soldier)!=bool(physical.generic),"LOD bot wake requires exactly one concrete Physical owner");
                    const bool active=physical.soldier?physical.soldier->hasPhysicsEnabled(physical.informationHandle):
                        physical.generic->hasPhysicsEnabled(physical.informationHandle);
                    if(!active){
                        // BotMain side is read only after hasPhysicsEnabled.
                        if(physical.soldier)(void)physical.soldier->enablePhysics(physical.informationHandle,bot.side);
                        else (void)physical.generic->enablePhysics(physical.informationHandle,bot.side);
                    }
                }
            }
            return true;
        }
        // Read current LOD afresh. The previous LOD selects hysteresis only.
        if(bot.lod>1&&ratio<thresholds.middle)bot.lod=1;
        return false;
    };
    if(local){
        demand(stats_.empty(),"Hosted local observation requires the original single-human roster");
        observe(*local);
    }else for(const auto& item:stats_)if(observe(item.second))break;
    return true; //A valid Information counts, even with zero human records.
}
void AiLodManager::updateBots(const AiLodBotServices& services){
    demand(bool(services.publishedBotManager),"LOD bot scheduling lacks the actual BotManager publication");
    auto* manager=services.publishedBotManager(); //Captured once,736d6c.
    if(!manager)return;
    demand(bool(manager->registeredCount),"LOD bot scheduling lacks the actual registered count");
    if(!manager->registeredCount())return;
    auto get=[&](uint32_t index)->AiBotMainOwner&{
        demand(bool(manager->registeredBot),"LOD bot scheduling lacks the actual registered BotMain lookup");
        auto* bot=manager->registeredBot(index);
        demand(bot,"LOD bot scheduling reached a null registered BotMain");return *bot;
    };
    auto& first=get(botCursor_);
    ++botCursor_; //First cursor increment precedes update, including failure.
    if(enabled_){
        const auto local=services.localObserver?services.localObserver(distances_.basicDistance(),speedFactor_):std::nullopt;
        unsigned successful=updateBot(first,services,local)?1u:0u;
        while(successful<4){
            const uint32_t index=botCursor_; //Captured before live count query.
            if(index>=manager->registeredCount())break;
            auto& bot=get(index);
            const bool result=updateBot(bot,services,local);
            ++botCursor_; //Later iterations increment only after update returns.
            if(result)++successful;
        }
    }else first.lod=0; //Disabled path handles precisely one registered slot.
    const uint32_t count=manager->registeredCount(); //Before loading final cursor.
    if(botCursor_>=count)botCursor_=0;
}
bool AiLodManager::reset(){
    updatePlayers();stats_.clear();enabled_=true;
    //737204 does not reset either cursor, distances or visited set here.
    return true;
}
void AiLodManager::removePlayer(PlayerConstruction* player){
    if(!player)return;
    if(playerCursor_==player->identity().id())playerCursor_=-1;
    stats_.erase(player->identity().id());
    visited_.erase(player->identity().id());
}
AiStartupCommandResult AiLodManagerConsole::dispatch(const AiStartupCommand& command){
    if(canonical(command.name)!="aisettings.createlodmanager")return {};
    try{
        demand(command.args.size()==2,"AISettings.createLODManager requires two float arguments");
        std::array<float,2> values{};
        for(size_t index=0;index<2;++index){
            std::istringstream input(command.args[index]);input.imbue(std::locale::classic());input>>values[index];
            demand(!input.fail(),"Unresolved original LOD-manager float conversion failure");
        }
        //762840 obtains both floats before70f494 tests the actual singleton.
        if(!published_){
            owned_.push_back(std::make_unique<AiLodManager>(values[0],values[1],shared_,services_,published_));
            source_=command.source;
        }
        // The command wrapper discards the callee's created/already-created
        // message string. Native allocation/provider failures remain guards;
        // the retail misleading message on allocator-null is not fabricated.
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& error){return {AiStartupCommandStatus::Rejected,error.what()};}
}
}
