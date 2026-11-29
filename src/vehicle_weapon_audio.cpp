// SPDX-License-Identifier: GPL-3.0-or-later
#include "vehicle_weapon_audio.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
VehicleWeaponSoundState::VehicleWeaponSoundState(std::vector<std::string> scripts,const AnimationRandom& r):
    performances(std::move(scripts)),random(r){
    demand(bool(random),"Missing weapon sound random source");
    for(auto& p:performances)p=canonical(p);
}
GameplaySoundEvent VehicleWeaponSoundState::event(uint64_t owner,M4 pose,std::vector<unsigned> selected,bool stop) const {
    GameplaySoundEvent e;e.owner=owner;e.performance=performances.front();e.position=pose.columns[3].xyz;
    e.patches=std::move(selected);e.stop=stop;e.pose=pose;return e;
}
std::vector<GameplaySoundEvent> VehicleWeaponSoundState::observeInput(bool held,float fireRemaining,float overheatRemaining,
    bool cycle,uint64_t owner,M4 pose){
    demand(std::isfinite(fireRemaining)&&std::isfinite(overheatRemaining),"Invalid weapon sound input timer");
    std::vector<GameplaySoundEvent> out;if(performances.empty())return out;
    // handleMessage 0xe76b4..0xe76e8 and 0xe78e8..0xe7914. An overheated
    // weapon rejects the message before setting +0x22d.
    if(held&&overheatRemaining<=0){
        fireMessage=true;
        // Fire 0xe8004..0xe8014 clears the latch before its heat/ammo gates.
        if(fireRemaining<=0)fireMessage=false;
    }
    if(cycle){
        // Fire 0xe80d8..0xe813c: performance0 play(0), play(5), elapsed=0.
        out.push_back(event(owner,pose,{0}));out.push_back(event(owner,pose,{5}));
        elapsed=0;fireMessage=true;stopped=false;
    }
    return out;
}
std::vector<GameplaySoundEvent> VehicleWeaponSoundState::update(float dt,float fps,int ammo,uint64_t owner,M4 pose,bool magazineExists){
    demand(std::isfinite(dt)&&dt>=0&&std::isfinite(fps)&&fps>0,"Invalid weapon sound timestep");
    std::vector<GameplaySoundEvent> out;if(performances.empty())return out;
    // updateSound 0xead44..0xead9c compares before both float additions.
    const bool testRelease=elapsed>float(1.f/fps);elapsed+=dt;distantElapsed+=dt;
    if(testRelease){
        if((!fireMessage||!magazineExists||ammo==0)&&!stopped){
            // getSoundPatch(5)->stop(), then performance.play(2), play(3).
            out.push_back(event(owner,pose,{5},true));out.push_back(event(owner,pose,{2}));out.push_back(event(owner,pose,{3}));
            if(distantElapsed>distantInterval){
                out.push_back(event(owner,pose,{4}));distantElapsed=0;
                const uint32_t draw=random();demand(draw<=32767,"Invalid weapon sound random draw");
                distantInterval=.5f+float(draw)/32767.f;
            }
            stopped=true;
        }
        fireMessage=false;
    }
    return out;
}
std::vector<GameplaySoundEvent> VehicleWeaponSoundState::stop(uint64_t owner,M4 pose){
    std::vector<GameplaySoundEvent> out;
    for(const auto& performance:performances){GameplaySoundEvent e;e.owner=owner;e.performance=performance;
        e.position=pose.columns[3].xyz;e.pose=pose;e.stop=true;out.push_back(std::move(e));}
    fireMessage=false;stopped=true;return out;
}
}
