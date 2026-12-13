// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_grid.hpp"
#include <map>
namespace bf {
struct GridUpdateEntry {
    GridObject* object=nullptr;
    uintptr_t handle=0,aiObject=0;
    uint32_t id=0; // Retail object ID +0x48; registry key, not pointer order.
};
// These are original virtual call boundaries, not substitute physics. The
// callbacks own culler routing, handle changes and complete object flag effects.
struct GridUpdateCalls {
    std::function<void(GridUpdateEntry&,uint32_t)> clearFlags;
    std::function<void(GridUpdateEntry&)> add,update,remove;
    std::function<void()> optimizeBinary;
    std::function<void(uintptr_t)> updateAI;
};
struct GridUpdateSchedule {
    // Explicit initial manager state; construction is not inferred here.
    explicit GridUpdateSchedule(bool initialized):initialized(initialized){}
    bool initialized;
    std::vector<GridUpdateEntry*> queued;
    // Retail maps beginning +0x54/+0x6c (anchors +0x58/+0x70), key = object ID.
    // Registration/removal is outside this drain subset. Do not mutate maps or
    // reenter drain from callbacks. Poses/flags/handles remain live across phases.
    std::map<uint32_t,GridUpdateEntry*> collisionMovers,otherMovers;
    void refresh(GridUpdateEntry& entry){queued.push_back(&entry);}
    // Explicit phase boundary for native owners of independent culler stores.
    // Use all four in this order; a shared cohort completes every collision
    // culler phase before any collision-map AI notification. Queued AI stays
    // inline, and must not be converted into a deferred notification snapshot.
    void drainQueued(const GridUpdateCalls&);
    // Same original phase over ObjectManager's actual shared object-pointer
    // queue. Resolve each live slot when visited; retain null tombstones and
    // callback appends. This must not snapshot or mirror the queue.
    void drainQueuedObjects(std::vector<ObjectNode*>&,
        const std::function<GridUpdateEntry&(ObjectNode&)>&,const GridUpdateCalls&);
    void updateCollisionMovers(const GridUpdateCalls&);
    void notifyCollisionMovers(const GridUpdateCalls&);
    void updateOtherMovers(const GridUpdateCalls&);
    void drain(const GridUpdateCalls&);
};

// The retail result vector is shared scratch storage, not one cache per object.
// Manager refresh state is separate. Its constructor does not initialize the
// retail byte, so initial state must be provided instead of guessed here.
struct CandidateScratch {GridResults objects;};
struct CandidateReuse {
    CandidateScratch& scratch;
    bool refreshRequested;
    void reset(){refreshRequested=true;} // Does not clear the shared vector.
    // Called after source response/group/stamp setup. queriedObject models the
    // actual IObject query result, which can be null; its PARENT gates reuse.
    // PointResponse always refreshes but does not change refreshRequested.
    bool prepare(const ObjectNode* queriedObject,bool pointResponse,
        const std::function<void(GridResults&)>& query);
};
// Enumerate each root then its normal/static response chain in supplied grid
// order. Next is read AFTER visit, retaining live cache invalidation effects.
// PointResponse next semantics and the complete pair state sampler are excluded.
size_t visitCandidateResponses(const CandidateScratch&,CollisionTraversalContext&,
    const std::function<void(ObjectNode&)>& visit);
// Game::updateWorldCollision: grid drain, uint32 collision-pass counter reset
// (increment), then response-manager update(dt, null object). The surrounding
// client/server frame resets candidate reuse separately before and after this.
void runWorldCollisionPhase(GridUpdateSchedule&,const GridUpdateCalls&,uint32_t& collisionStamp,
    float dt,const std::function<void(float)>& updateResponses);
}
