// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_schedule.hpp"
#include "binary.hpp"
namespace bf {
namespace {
ObjectNode& owner(GridUpdateEntry& entry) {
    demand(entry.object&&entry.object->owner,"Missing grid update object");return *entry.object->owner;
}
template<class Fn,class... Args> void required(const Fn& fn,Args&&... args) {
    demand(bool(fn),"Missing original grid update operation");fn(std::forward<Args>(args)...);
}
bool enabled(uint32_t flags){return !(flags&1)&&(flags&ObjectNode::rootFlag);}
void updateMap(const std::map<uint32_t,GridUpdateEntry*>& entries,const GridUpdateCalls& calls){
    for(const auto& [id,entry]:entries){
        (void)id;demand(entry,"Null ordered grid entry");const auto flags=owner(*entry).flags;
        if(!enabled(flags)){if(entry->handle)required(calls.remove,*entry);}
        else if(flags&(0x00600000u|2u)){
            if(entry->handle)required(calls.update,*entry);else required(calls.add,*entry);
        }
    }
}
void updateQueued(GridUpdateEntry& entry,const GridUpdateCalls& calls) {
    constexpr uint32_t dirty=0x00600000;
    auto flags=owner(entry).flags;
    if(!(flags&0x800)||!enabled(flags)) {
        if(entry.handle)required(calls.remove,entry);
        return;
    }
    auto oldHandle=entry.handle;
    if(oldHandle&&!(flags&dirty))return;
    required(calls.clearFlags,entry,dirty);
    if(oldHandle)required(calls.update,entry);else required(calls.add,entry);
    if(entry.aiObject)required(calls.updateAI,entry.aiObject);
}
}
void GridUpdateSchedule::drainQueued(const GridUpdateCalls& calls) {
    for(size_t i=0;i<queued.size();++i) {
        auto* entry=queued[i];if(!entry)continue;
        updateQueued(*entry,calls);
    }
    if(!initialized) {
        initialized=true; // Observed by optimize and later map insertion routing.
        required(calls.optimizeBinary);
    }
    queued.clear(); // Retail clears after optimize, before ordered-map phases.
}
void GridUpdateSchedule::drainQueuedObjects(std::vector<ObjectNode*>& objects,
    const std::function<GridUpdateEntry&(ObjectNode&)>& resolve,const GridUpdateCalls& calls) {
    demand(queued.empty(),"Cannot mix original shared and independent grid queues");
    for(size_t i=0;i<objects.size();++i) {
        auto* object=objects[i];if(!object)continue;
        demand(bool(resolve),"Missing original shared-queue entry owner");
        updateQueued(resolve(*object),calls);
    }
    if(!initialized){initialized=true;required(calls.optimizeBinary);}
    objects.clear();
}
void GridUpdateSchedule::updateCollisionMovers(const GridUpdateCalls& calls){updateMap(collisionMovers,calls);}
void GridUpdateSchedule::notifyCollisionMovers(const GridUpdateCalls& calls){
    // Separate pass: ALL collision-map culler changes precede ANY map AI call.
    for(const auto& [id,entry]:collisionMovers) {
        (void)id;demand(entry,"Null ordered grid entry");auto flags=owner(*entry).flags;
        if(enabled(flags)&&(flags&(0x00600000u|2u))&&calls.updateAI&&entry->aiObject)calls.updateAI(entry->aiObject);
    }
}
void GridUpdateSchedule::updateOtherMovers(const GridUpdateCalls& calls){updateMap(otherMovers,calls);}
void GridUpdateSchedule::drain(const GridUpdateCalls& calls){
    drainQueued(calls);updateCollisionMovers(calls);notifyCollisionMovers(calls);updateOtherMovers(calls);
}
bool CandidateReuse::prepare(const ObjectNode* object,bool point,const std::function<void(GridResults&)>& query) {
    if(!point&&object&&object->parent&&!refreshRequested)return false;
    if(!point)refreshRequested=false;
    scratch.objects.clear();required(query,scratch.objects);return true;
}
size_t visitCandidateResponses(const CandidateScratch& scratch,CollisionTraversalContext& context,
    const std::function<void(ObjectNode&)>& visit) {
    size_t count=0;
    for(auto* candidate:scratch.objects) {
        demand(candidate&&candidate->owner,"Missing collision candidate");auto* node=candidate->owner;
        unsigned depth=0;
        while(node) {
            demand(++depth<=65536,"Malformed collision candidate response chain");
            auto* response=node->response;demand(response,"Candidate has no normal/static response");
            required(visit,*node);++count;
            auto* next=response->getNext(context);node=next?next->owner:nullptr;
        }
    }
    return count;
}
void runWorldCollisionPhase(GridUpdateSchedule& schedule,const GridUpdateCalls& calls,uint32_t& stamp,
    float dt,const std::function<void(float)>& updateResponses) {
    schedule.drain(calls);++stamp;required(updateResponses,dt);
}
}
