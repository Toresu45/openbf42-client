// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_spawn.hpp"
#include "ai_information_grid.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
namespace {int category(const AiStrategicInformation& p){demand(bool(p.physicalStrengthType),"Missing original Information physical category");const int c=p.physicalStrengthType();demand(c>=0&&c<6,"Native guard: strategic physical category out of bounds");return c;}}
namespace {
void accumulateStrength(AiStrategicStrengths& state, int side, const AiStrategicInformation* root) {
    demand(root && root->unitType && root->firstSecondaryIterator && root->side && root->nextSecondary,
        "Missing original UnitPredicate primary-grid/secondary providers");
    int cursor = root->firstSecondaryIterator();
    const bool own = root->side() == side;
    auto& battle = own ? state.ownBattle : state.enemyBattle;
    auto& categories = own ? state.ownCategories : state.enemyCategories;
    for (const auto* info = root; info; info = root->nextSecondary(cursor, side)) {
        demand(bool(info->occupied), "Missing original AIObjectUnit occupation provider");
        if (!info->occupied()) continue;
        demand(info->security && info->battleStrengths, "Missing original Information security/battle estimate");
        const float security = info->security();
        const auto& values = info->battleStrengths();
        for (unsigned c = 0; c < 6; ++c) battle[c] = std::fma(security, values[c], battle[c]);
        categories[category(*info)] += security;
    }
}
void halveStrengths(AiStrategicStrengths& state) {
    for (unsigned c = 0; c < 6; ++c) {
        state.ownBattle[c] *= .5f;
        state.ownCategories[c] *= .5f;
        state.enemyBattle[c] *= .5f;
        state.enemyCategories[c] *= .5f;
    }
}
}
void originalAiUpdateStrategicStrengths(AiStrategicStrengths& state, int side,
        const std::vector<const AiStrategicInformation*>& roots) {
    for (auto* root : roots) accumulateStrength(state, side, root);
    halveStrengths(state);
}
void originalAiUpdateGridStrengths(AiStrategicStrengths& state, int side, AiInformationGrid& grid,
        const std::function<uint32_t(void*)>& informationTypes, const AiInformationHandles* handles,
        const std::function<const AiStrategicInformation*(void*)>& information) {
    std::vector<uint32_t> selected;
    grid.allInformation(selected, [&](void* entry) {
        demand(bool(informationTypes), "Strategic UnitPredicate requires Information type bits");
        return (informationTypes(entry) & 8u) != 0;
    });
    for (const auto handle : selected) {
        demand(handles && information, "Strategic strength update needs a live Information resolver");
        auto* entry = handles->lookup(handle);
        demand(entry, "Original selected strategic Information became stale");
        accumulateStrength(state, side, information(entry));
    }
    halveStrengths(state);
}
void originalAiPrepareOwnStrengths(AiStrategicStrengths& state,const std::vector<const AiStrategicAliveBot*>& bots){
    state.ownBattle.fill(0);state.ownCategories.fill(0);
    for(const auto* bot:bots){if(!bot)continue;demand(bool(bot->isDead)&&bool(bot->currentEquipment),"Missing original BotInfo alive/equipment providers");if(bot->isDead())continue;
        const auto* p=bot->currentEquipment();if(!p||!p->unitType)continue;demand(bool(p->battleStrengths),"Missing original IPIUnit battle estimate");state.ownBattle=p->battleStrengths();state.ownCategories[category(*p)]+=1.f;
    }
}
void AiSpawnReservations::add(int group){auto result=values_.emplace(group,1);if(!result.second){const uint32_t n=uint32_t(result.first->second)+1;result.first->second=n<=0x7fffffff?int(n):int(int64_t(n)-0x100000000LL);}}
int AiSpawnReservations::get(int group)const{const auto i=values_.find(group);return i==values_.end()?0:i->second;}
void AiSpawnReservations::clearCounts(){for(auto& pair:values_)pair.second=0;}
void originalAiSelectPendingDeadBotSpawns(AiPendingDeadBots& dead,const std::function<std::optional<AiBotSpawnSelection>(int)>& lookup,
    const std::function<bool()>& allowed,const AiSpawnEnvironment& env,const AiKitRegistry& kits,const AiStrategicStrengths& strengths,
    const std::array<float,6>& armour,AiSpawnSelectionScratch& scratch){
    demand(bool(lookup)&&bool(allowed),"Missing original dead-list BotInfo/respawn-settings providers");
    for(auto it=dead.begin();it!=dead.end();){auto bot=lookup(it->first);if(!bot){it=dead.erase(it);continue;}
        if(allowed()){bot->previousStrategicObject=it->second;originalAiSelectBotSpawn(*bot,env,kits.byType(),strengths.enemyCategories,armour,scratch);}++it;
    }
}
}
