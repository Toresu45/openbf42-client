// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_runtime_lifecycle.hpp"
#include "binary.hpp"
namespace bf {
AiInformationHandles::AiInformationHandles():slots(65535){
    for(unsigned i=0;i<65534;++i)slots[i].next=uint16_t(i+2);
}
uint32_t AiInformationHandles::add(void* value){
    demand(value,"Native guard: AI Information cannot be null");
    if(!firstFree)return 0;
    const uint16_t index=firstFree;auto& slot=slots[index-1];slot.value=value;
    const uint32_t handle=uint32_t(slot.generation)<<16|index;
    if(firstFree==lastFree)firstFree=lastFree=0;
    else firstFree=slot.next;
    return handle;
}
void* AiInformationHandles::lookup(uint32_t handle)const{
    const uint16_t index=uint16_t(handle);if(!index)return nullptr;
    const auto& slot=slots[index-1];
    return slot.generation==uint16_t(handle>>16)?slot.value:nullptr;
}
bool AiInformationHandles::replace(uint32_t handle,void* value){
    demand(value,"Native guard: AI Information cannot be null");
    const uint16_t index=uint16_t(handle);if(!index)return false;
    auto& slot=slots[index-1];if(slot.generation!=uint16_t(handle>>16))return false;
    slot.value=value;return true;
}
bool AiInformationHandles::clearValue(uint32_t handle){
    const uint16_t index=uint16_t(handle);if(!index)return false;
    auto& slot=slots[index-1];if(slot.generation!=uint16_t(handle>>16))return false;
    slot.value=nullptr;return true;
}
void* AiInformationHandles::remove(uint32_t handle){
    void* value=lookup(handle);if(!value)return nullptr;
    const uint16_t index=uint16_t(handle);auto& slot=slots[index-1];
    slot.generation=uint16_t(slot.generation+1);slot.value=nullptr;slot.next=0;
    if(!lastFree)firstFree=index;else slots[lastFree-1].next=index;
    lastFree=index;return value;
}
void originalAiObjectInitialize(const std::array<std::function<void()>,6>& plugins,
    int side,const std::function<void(int)>& createInformation){
    for(const auto& init:plugins)if(init)init();
    if(side){demand(bool(createInformation),"Missing original AI Information creation provider");createInformation(side);}
}
bool originalAiBotIsDead(const AiBotLifecycle& state,const std::function<bool()>& alive){
    if(state.forcedDead)return true;
    demand(bool(alive),"Missing AIPlayer alive provider");return !alive();
}
bool originalAiBotSpawned(AiBotLifecycle& state,const AiInformationHandles& handles,const AiBotSpawnProviders& p){
    if(!state.inTransition)return false;
    demand(bool(p.updateBotVehicle)&&bool(p.updateBot)&&bool(p.currentEquipment)&&bool(p.strategicAiEnabled),
        "Missing original bot spawn provider");
    state.inTransition=false;
    p.updateBotVehicle();p.updateBot();
    if(void* information=handles.lookup(p.currentEquipment())){
        demand(bool(p.informationPosition),"Missing AI Information position provider");
        state.spawnPosition=p.informationPosition(information);
    }
    if(p.strategicAiEnabled()){
        demand(bool(p.notifyStrategicAlive),"Missing original strategic alive provider");p.notifyStrategicAlive();
    }
    return true;
}
void originalAiBotKilled(AiBotLifecycle& state,const std::function<bool()>& enabled,const std::function<void()>& notify){
    demand(bool(enabled),"Missing original strategic AI enabled provider");state.inTransition=true;
    if(enabled()){demand(bool(notify),"Missing original strategic dead provider");notify();}
}
void originalAiPromoteLivingBots(std::list<unsigned>& dead,std::list<unsigned>& active,
    const std::vector<AiBotScheduleEntry*>& entries){
    for(auto it=dead.begin();it!=dead.end();){
        const unsigned index=*it;
        demand(index<entries.size()&&entries[index]&&bool(entries[index]->isDead),"Invalid original bot schedule entry");
        auto& entry=*entries[index];
        if(entry.isDead()){++it;continue;}
        entry.field08=0;entry.field18=0;entry.field04=0;entry.field14=false;
        active.push_back(index);it=dead.erase(it);
    }
}
}
