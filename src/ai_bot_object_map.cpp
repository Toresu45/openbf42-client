// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_object_map.hpp"
#include "binary.hpp"
namespace bf {
namespace {
template<class T> void require(const T& value,const char* text){demand(bool(value),text);}
AiBotRuntimeEntry& entry(const AiBotRuntime& runtime,unsigned id){
    auto* result=runtime.registeredEntry(id);
    demand(result,"Original active bot list contains an unavailable stable slot");return *result;
}
void push(std::vector<AiBotRuntimeEntry*>& heap,AiBotRuntimeEntry& value){
    size_t hole=heap.size();heap.push_back(&value);
    // 8e7af0: strict unsigned priority comparison, no move on equality.
    while(hole){const size_t parent=(hole-1)/2;
        if(heap[parent]->pathfindingPriority>=value.pathfindingPriority)break;
        heap[hole]=heap[parent];hole=parent;
    }
    heap[hole]=&value;
}
}
void AiBotObjectMap::rebuild(const AiBotRuntime& runtime,const AiBotObjectMapServices& services){
    slots_.clear();pathfinding_.clear();
    for(auto it=runtime.active().begin();it!=runtime.active().end();++it){
        require(services.player,"Missing original BotMain player binding");
        const auto& player=services.player(entry(runtime,*it));
        require(player.vehicle,"Missing original BFPlayer vehicle getter");
        auto* object=player.vehicle();
        // AIPlayer::getCurrentVehicle dereferences this IObject before asking
        // for IAIObject. Null is an invalid binding, not a null AI association.
        demand(object,"Original active bot player has no vehicle IObject");
        require(services.objectAi,"Missing original vehicle AI-object query");
        const auto ai=services.objectAi(*object);
        demand(ai.has_value(),"Unresolved original vehicle AI-object association");
        if(!*ai)continue;
        slots_.emplace(*ai,*it); // insert_one: first active entry wins duplicates.
        if(entry(runtime,*it).field14)continue;
        require(services.pluginFlags,"Missing original AI-object plugin flags");
        if((services.pluginFlags(*ai)&4u)==4u)push(pathfinding_,entry(runtime,*it));
    }
}
AiBotRuntimeEntry* AiBotObjectMap::find(const void* aiObject,const AiBotRuntime& runtime) const{
    const auto found=slots_.find(aiObject);
    return found==slots_.end()?nullptr:runtime.registeredEntry(found->second);
}
AiBotRuntimeEntry* AiBotObjectMap::popPathfinding(){
    demand(!pathfinding_.empty(),"Empty original pathfinding priority queue");
    auto* result=pathfinding_.front();auto* value=pathfinding_.back();pathfinding_.pop_back();
    if(pathfinding_.empty())return result;
    size_t hole=0;
    while(hole*2+1<pathfinding_.size()){
        size_t child=hole*2+2;
        // 8e7edc: choose right on equal children; saved-last equality stops.
        if(child==pathfinding_.size()||pathfinding_[child]->pathfindingPriority<pathfinding_[child-1]->pathfindingPriority)--child;
        if(value->pathfindingPriority>=pathfinding_[child]->pathfindingPriority)break;
        pathfinding_[hole]=pathfinding_[child];hole=child;
    }
    pathfinding_[hole]=value;return result;
}
}
