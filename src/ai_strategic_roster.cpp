// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_roster.hpp"
#include "binary.hpp"
namespace bf {
namespace {
template<class F> void required(const F& f){demand(bool(f),"Missing original SAI roster provider");}
int id(AiStrategicBot& bot){required(bot.id);return bot.id();}
}
size_t AiStrategicRoster::checked(int n)const{demand(n>=0&&size_t(n)<slots_.size(),"Native guard: SAI stable bot index out of bounds");return size_t(n);}
AiStrategicBotInfo* AiStrategicRoster::info(int n)const{return slots_[checked(n)].get();}
void AiStrategicRoster::addBot(AiStrategicBot* bot){if(bot)pendingAdd_.push_back(bot);}
std::vector<float*> AiStrategicRoster::elapsedSlots()const{std::vector<float*> r;r.reserve(slots_.size());for(const auto& p:slots_)r.push_back(p?&p->elapsed:nullptr);return r;}
void AiStrategicRoster::setDead(int n,const AiStrategicRosterProviders& p){
    auto* i=info(n);if(!i)return;const int old=i->assignedObject;
    required(p.removeFromAreas);p.removeFromAreas(*i);dead_.emplace_back(n,old);
    // Original re-fetches after remove; native lifetime guard makes that explicit.
    i=info(n);demand(i,"Native guard: SAI BotInfo removed during death callback");
    i->assignedObject=i->lastOrderedSquare=i->presentObject=-1;i->elapsed=0;
}
bool AiStrategicRoster::teleport(int slot,int side,const AiSpawnEnvironment& env,const AiStrategicRosterProviders& p,
        const std::function<void(int)>& setGroup,const std::function<void()>& transfer){
    auto* record=info(slot);if(!record)return false;
    const int group=originalAiWeightedSpawnGroup(side,env);if(!group)return false;
    required(record->bot->setInTransition);record->bot->setInTransition(true);
    setDead(slot,p);
    required(setGroup);setGroup(group);
    required(transfer);transfer();
    return true;
}
void AiStrategicRoster::removeBot(AiStrategicBot& bot,const AiStrategicRosterProviders& p){
    const int n=id(bot);const auto d=std::find_if(dead_.begin(),dead_.end(),[&](const auto& x){return x.first==n;});
    if(d!=dead_.end())dead_.erase(d);
    else{auto* i=info(n);demand(i,"Native guard: removal of unregistered SAI bot");required(p.removeFromAreas);p.removeFromAreas(*i);}
    slots_[checked(n)].reset();
}
void AiStrategicRoster::prepare(AiStrategicStrengths& strengths,AiSpawnReservations& reservations,
    const AiStrategicRosterProviders& p,const std::function<bool()>& allowed,
    const AiSpawnEnvironment& env,const AiKitRegistry& kits,const std::array<float,6>& armour,
    AiSpawnSelectionScratch& scratch){
    for(auto* bot:pendingAdd_){if(!bot)continue;auto record=std::make_unique<AiStrategicBotInfo>();record->bot=bot;
        const auto n=checked(id(*bot));demand(!slots_[n],"Native guard: duplicate SAI bot admission");slots_[n]=std::move(record);
        required(bot->isDead);
        if(bot->isDead()){dead_.emplace_back(id(*bot),-1);required(bot->setInTransition);bot->setInTransition(true);}
        else{required(p.setAlive);p.setAlive(id(*bot));}
        // The original performs an otherwise unused find in its +e4 set here.
        // Retain its fresh virtual id call; do not invent an insertion/removal.
        (void)id(*bot);
    }
    pendingAdd_.clear();reservations.clearCounts();
    for(int n:pendingTeleport){required(p.handleTeleport);p.handleTeleport(n);}pendingTeleport.clear();
    for(int n:deadNotifications)setDead(n,p);deadNotifications.clear();
    std::vector<AiStrategicAliveBot> alive(slots_.size());std::vector<const AiStrategicAliveBot*> ordered(slots_.size());
    for(size_t n=0;n<slots_.size();++n)if(slots_[n]){auto* bot=slots_[n]->bot;alive[n]={bot->isDead,bot->currentEquipment};ordered[n]=&alive[n];}
    originalAiPrepareOwnStrengths(strengths,ordered);
    required(allowed);
    for(auto it=dead_.begin();it!=dead_.end();){auto* i=info(it->first);if(!i){it=dead_.erase(it);continue;}
        if(allowed()){required(i->bot->spawnSelection);auto bot=i->bot->spawnSelection();bot.previousStrategicObject=it->second;originalAiSelectBotSpawn(bot,env,kits.byType(),strengths.enemyCategories,armour,scratch);}++it;}
    for(auto* bot:pendingRemoval){demand(bot,"Native guard: null SAI deferred removal");auto* i=info(id(*bot));if(i){i=info(id(*bot));demand(i,"Native guard: SAI ID changed during removal");required(p.removeFromAreas);p.removeFromAreas(*i);
            // Four distinct ID virtual queries in the original: initial test,
            // remove, deleting pointer fetch and final zeroing.
            const auto deletion=checked(id(*bot));slots_[deletion].reset();const auto zero=checked(id(*bot));slots_[zero].reset();}}
    pendingRemoval.clear();
}
}
