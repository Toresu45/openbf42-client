// SPDX-License-Identifier: GPL-3.0-or-later
#include "simulation_timing.hpp"
#include <cmath>
#include <stdexcept>

namespace bf {
SimulationCadence::SimulationCadence(float fps,double last,double previous,double next):
    fps_(fps),last_(last),previous_(previous),next_(next) {
    if(!std::isfinite(fps)||fps<=0||!std::isfinite(last)||!std::isfinite(previous)||!std::isfinite(next))
        throw std::invalid_argument("Invalid simulation clock state");
}
SimulationCadence::Poll SimulationCadence::poll(double now,const std::function<double()>& resyncClock) {
    if(!std::isfinite(now))throw std::invalid_argument("Invalid simulation clock sample");
    const double interval=1.0/double(fps_);double remaining=now-last_;
    if(remaining<interval)return {};
    unsigned count=0;
    // Preserve repeated double subtraction at boundaries. Eleven is sufficient
    // to select the original >10 resync branch without an unbounded stall loop.
    while(remaining-interval>=0&&count<=10){remaining-=interval;++count;}
    if(count>10) {
        if(!resyncClock)throw std::invalid_argument("Missing resynchronization clock");
        const double reset=resyncClock();
        if(!std::isfinite(reset))throw std::invalid_argument("Invalid resynchronization time");
        last_=previous_=next_=reset;return {1,true}; // 0x3be2f8..0x3be31c
    }
    if(count) {
        previous_=next_;
        last_=std::fma(double(count),interval,last_);
        next_=last_+interval; // 0x3be2dc..0x3be2f4
    }
    return {count,false};
}
unsigned serverSimulationFrames(unsigned count) {return count>9?1:count;}
bool dispatchSingleObjectResponse(SingleObjectResponseGate gate,float dt,uint32_t frame,
    const SingleObjectResponseCalls& calls) {
    if((gate.objectFlags&1)||!(gate.objectFlags&0x200)||!gate.hasPhysicsNode)return false;
    if(!std::isfinite(dt)||dt<0)throw std::invalid_argument("Invalid response timestep");
    // Null awake responses lead to a null dispatch in the original; reject the
    // unsupported native state instead of inventing terrain/solver behavior.
    if(!calls.isSleeping||(gate.hasResponse&&(!calls.setCollisionChecked||!calls.solveImpulse||!calls.addFriction)))
        throw std::invalid_argument("Missing response dispatch operation");
    if(gate.hasResponse)calls.setCollisionChecked(frame-1u);
    if(!calls.isSleeping()) {
        if(!gate.hasResponse||!calls.objectContacts||!calls.terrainContacts)
            throw std::invalid_argument("Awake response requires both collision providers");
        calls.objectContacts(dt);
        calls.terrainContacts(dt);
    }
    if(gate.hasResponse){calls.solveImpulse();calls.addFriction();}
    return true;
}
}
