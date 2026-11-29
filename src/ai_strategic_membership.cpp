// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_membership.hpp"
#include "binary.hpp"
#include "ai_strategic_area_registry.hpp"
#include "ai_strategic_side.hpp"
namespace bf {
namespace {
bool bit(uint32_t mask,int value){const unsigned n=unsigned(value)&63;return n<32&&(mask&(uint32_t(1)<<n));}
bool eligible(uint32_t groups,uint32_t expelled,uint32_t landing,bool area,int equipment,int mobile,int group){
    return bit(groups,group)&&!bit(expelled,equipment)&&!(area&&mobile!=-1&&bit(landing,mobile));
}
template<class F> void required(const F& f){demand(bool(f),"Missing original strategic alive provider");}
int botId(AiStrategicBot& b){required(b.id);return b.id();}
}
AiStrategicMembershipObject* originalAiClosestEligibleStrategicObject(
    const std::vector<AiStrategicMembershipObject*>& objects,AiSpawnWorldPosition position,
    int equipment,int mobile,int side,const std::function<int(int)>& vehicleGroup){
    required(vehicleGroup);const int group=vehicleGroup(equipment);float best=0;AiStrategicMembershipObject* selected=nullptr;
    for(auto* p:objects){demand(p,"Native guard: null strategic object in manager");
        if(!eligible(p->allowedVehicleGroups,p->expelledEquipment,p->landingZoneUsers,p->objectType==0,equipment,mobile,group))continue;
        required(p->gravity);const float value=p->gravity(position,side);
        // Original ble skips ordered <=; unordered values select this object.
        if(!(value<=best)){best=value;selected=p;}
    }
    return selected;
}
void originalAiSetStrategicBotAlive(AiStrategicRoster& roster,int index,int side,const AiStrategicAliveProviders& p){
    auto* record=roster.info(index);if(!record)return;required(record->bot->isDead);if(record->bot->isDead())return;
    required(p.information);const auto* info=p.information(*roster.info(index)->bot);if(!info||!info->unitType)return;
    const bool hasMobile=info->hasMobile;required(info->position);const auto position=info->position();
    required(info->equipmentType);const int equipment=info->equipmentType();int mobile=-1;
    if(hasMobile){required(info->mobileVehicleNumber);mobile=info->mobileVehicleNumber();}
    auto* object=originalAiClosestEligibleStrategicObject(p.objects,position,equipment,mobile,side,p.vehicleGroup);
    demand(object,"Native guard: original alive path has no eligible strategic object");
    demand(side==1||side==2,"Native guard: strategic present-unit side outside original arrays");
    record=roster.info(index);demand(record,"Native guard: BotInfo disappeared during alive providers");
    record->assignedObject=-1;record->presentObject=object->objectId;
    auto& present=object->livePresentUnits?*object->livePresentUnits:object->presentUnits;
    present[size_t(side-1)].insert(botId(*record->bot));
    (void)botId(*record->bot); // Original unused find in SAI+e4, not an erase.
    p.activeUnits.insert(botId(*record->bot));
    const auto dead=std::find_if(roster.pendingDead().begin(),roster.pendingDead().end(),[&](const auto& x){return x.first==index;});if(dead!=roster.pendingDead().end())roster.pendingDead().erase(dead);
}

void originalAiChangeStrategicEquipment(AiStrategicSide& side,int slot,const AiStrategicAreaRegistry& registry,
        const std::function<const AiStrategicAliveInformation*(AiStrategicBot&)>& information,
        const std::function<int(int)>& vehicleGroup){
    auto* record=side.roster().info(slot);
    if(!record)return;
    const auto team=size_t(side.side()-1);demand(team<2,"Invalid strategic side");
    auto& bot=*record->bot;
    if(!side.activeUnits().count(slot)){
        const bool assigned=record->assignedObject!=-1;
        if(assigned){
            auto* old=registry.areaById(record->assignedObject);
            demand(old&&old->assignedUnits[team].erase(botId(bot))==1,"Missing old equipment's assigned strategic membership");
            demand(side.assignedOrAvailable().erase(botId(bot))==1,"Missing old equipment's committed bot");
            record->assignedObject=-1;record->field14=0;
        }
        if(assigned||record->presentObject!=-1){
            const int id=botId(bot);
            record->assignedObject=-1;
            auto* present=registry.areaById(record->presentObject);
            if(!assigned){
                demand(present,"Missing old equipment's present area");
                if(!present->availableAttackers[team].erase(id))present->availableDefenders[team].erase(id);
                demand(side.assignedOrAvailable().erase(id)==1,"Missing old equipment's available bot");
            }
            side.activeUnits().insert(botId(bot));
        }
    }
    required(information);const auto* info=information(bot);
    if(!info||!info->unitType)return;
    required(info->position);const auto position=info->position();
    required(info->equipmentType);const int equipment=info->equipmentType();
    int mobile=-1;
    if(info->hasMobile){required(info->mobileVehicleNumber);mobile=info->mobileVehicleNumber();}
    required(vehicleGroup);const int group=vehicleGroup(equipment);
    float best=0;AiStrategicAreaRuntime* closest=nullptr;
    for(auto* area:registry.areas()){
        demand(area,"Missing strategic area");const auto& d=registry.areaFor(*area);
        if(!eligible(d.allowedGroups,d.expelledUnits,d.landingZoneUsers,true,equipment,mobile,group))continue;
        const float value=originalAiStrategicAreaGravity(area->spatial,position,side.side());
        if(!(value<=best)){best=value;closest=area;}
    }
    demand(closest&&closest->objectId,"Changed equipment has no eligible strategic area");
    if(*closest->objectId==record->presentObject)return;
    auto* prior=registry.areaById(record->presentObject);
    demand(prior,"Bot's previous present strategic object is missing");
    const auto previous=prior->presentUnits[team].find(botId(bot));
    demand(previous!=prior->presentUnits[team].end(),"Bot's previous present membership is missing");
    const int id=botId(bot);
    closest->presentUnits[team].insert(id);
    if(prior->availableAttackers[team].erase(id))closest->availableAttackers[team].insert(id);
    else if(prior->availableDefenders[team].erase(id))closest->availableDefenders[team].insert(id);
    prior->presentUnits[team].erase(previous);
    record->presentObject=*closest->objectId;
}
}
