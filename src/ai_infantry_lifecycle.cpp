// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_lifecycle.hpp"
namespace bf {
AiInfantryLifecycle::AiInfantryLifecycle(SoldierPlayerOwner& owner,AiBotRuntime& manager,
    AiStrategicRoster& roster,std::function<const AiStrategicInformation*()> equipment)
    :AiInfantryLifecycle(owner,manager,owner.player.team,std::move(equipment)){roster_=&roster;}
AiInfantryLifecycle::AiInfantryLifecycle(SoldierPlayerOwner& owner,AiBotRuntime& manager,
    int side,std::function<const AiStrategicInformation*()> equipment)
    :owner_(owner),manager_(manager),side_(side){
    demand(owner.bot&&(side_==1||side_==2),"Infantry AI lifecycle requires an actual independently owned team player");
    demand(bool(equipment),"Infantry AI lifecycle requires actual strategic equipment Information");
    entry_.isDead=[this]{return originalAiLiveBotIsDead(owner_);};
    entry_.side=[this]{return side_;};
    entry_.setPlayerAlive=[this](bool value){owner_.player.alive=value;};
    strategic_.id=[this]{return int(index());};
    strategic_.isDead=entry_.isDead;
    strategic_.setInTransition=[this](bool value){owner_.aiLifecycle.inTransition=value;};
    strategic_.currentEquipment=std::move(equipment);
    strategic_.spawnSelection=[this]{
        // AIPlayer's spawn request and setters refer to the BFPlayer, while
        // BotMain's side is retained independently of that request.
        AiBotSpawnSelection out;out.side=side_;out.requestedGroup=owner_.player.requestedGroup;
        out.botSpawnPoint=[this]{return owner_.player.requestedGroup;};
        out.setSpawnTarget=[this](int group,int kit){owner_.requestSpawn(group,kit);};
        return out;
    };
}
void AiInfantryLifecycle::validateRegistration()const{
    demand(slot_&&manager_.registeredEntry(*slot_)==&entry_,"Infantry AI lost its original stable manager slot");
    demand(owner_.player.team==side_,"Infantry AI side migration is not admitted by this lifecycle binding");
}
unsigned AiInfantryLifecycle::index()const{validateRegistration();return *slot_;}
unsigned AiInfantryLifecycle::registerUnspawned(){
    const auto slot=registerUnspawnedManager();queueStrategicAdmission();return slot;
}
unsigned AiInfantryLifecycle::registerUnspawnedManager(){
    demand(!slot_&&!owner_.player.alive&&!owner_.soldier(),"Unspawned AI registration must precede first server soldier ownership");
    demand(!owner_.aiLifecycle.inTransition&&!owner_.aiLifecycle.forcedDead,"Unspawned AI must retain original BotMain constructor flags");
    // BotManager::addUnspawnedBot publishes the stable slot/dead-list entry;
    // AIMain::addUnspawnedBot then enqueues its actual BotMain in this SAI.
    slot_=manager_.addUnspawned(entry_);return *slot_;
}
void AiInfantryLifecycle::queueStrategicAdmission(){
    validateRegistration();demand(!strategicAdmissionQueued_,"Duplicate native strategic registration phase");
    if(roster_)roster_->addBot(&strategic_);strategicAdmissionQueued_=true;
}
void AiInfantryLifecycle::queueStrategicAdmission(AiStrategicRoster* roster){
    demand(!strategicAdmissionQueued_,"Duplicate native strategic registration phase");
    roster_=roster;queueStrategicAdmission();
}
bool AiInfantryLifecycle::spawned(ObjectNode* controlled,const AiLiveInformationWorld& world,
    const AiBotSpawnProviders& refresh,const AiStrategicAliveProviders& alive){
    validateRegistration();auto providers=refresh;
    providers.notifyStrategicAlive=[this,&alive]{
        demand(roster_,"Original enabled strategic spawn notification lacks its SAI");
        originalAiSetStrategicBotAlive(*roster_,int(index()),side_,alive);
    };
    return originalAiLiveBotSpawned(owner_,controlled,world,providers);
}
void AiInfantryLifecycle::killed(const std::function<bool()>& enabled,const AiStrategicRosterProviders& p){
    validateRegistration();
    originalAiLiveBotKilled(owner_,enabled,[this,&p]{demand(roster_,"Original enabled strategic death notification lacks its SAI");roster_->setDead(int(index()),p);});
}
}
