// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>

namespace bf {
// Clock arithmetic from ThreadedInput::update. Caller supplies initial clock
// state; input buffering, pause/resume and network replay are outside this type.
class SimulationCadence {
    float fps_;
    double last_,previous_,next_;
public:
    SimulationCadence(float fps,double last,double previous,double next);
    struct Poll {unsigned samples=0;bool resynchronized=false;};
    Poll poll(double now,const std::function<double()>& resyncClock);
    float physicsDt() const {return 1.0f/fps_;}
    double last() const {return last_;}
    double previous() const {return previous_;}
    double next() const {return next_;}
};
// GameServer::update caps batches greater than nine to one simulation frame.
unsigned serverSimulationFrames(unsigned queuedInputSamples);

struct SingleObjectResponseGate {
    uint32_t objectFlags;
    bool hasPhysicsNode,hasResponse;
};
struct SingleObjectResponseCalls {
    std::function<void(uint32_t)> setCollisionChecked;
    std::function<bool()> isSleeping;
    std::function<void(float)> objectContacts,terrainContacts;
    std::function<void()> solveImpulse,addFriction;
};
// ResponsePhysicsManager's single-object branch, not its all-world traversal.
// Calls operate on caller-owned live state, so earlier side effects remain
// visible to later stages. Sleeping suppresses queries, not response solving.
bool dispatchSingleObjectResponse(SingleObjectResponseGate,float dt,uint32_t collisionCounter,
    const SingleObjectResponseCalls&);
}
