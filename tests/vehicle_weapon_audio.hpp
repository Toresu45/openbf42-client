// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/vehicle_weapon_audio.hpp"
static void vehicleWeaponAudioTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;const M4 pose=placementTransform(V3{7,8,9},V3{0,0,0});
    auto matches=[](const std::vector<GameplaySoundEvent>& events,const std::vector<unsigned>& patches){
        if(events.size()!=patches.size())return false;for(size_t i=0;i<events.size();++i)if(events[i].patches!=std::vector<unsigned>{patches[i]})return false;return true;
    };
    auto make=[](){return VehicleWeaponSoundState({"weapon/first.ssc","weapon/second.ssc"},[]{return 0u;});};
    test("FireArms selects performance zero and plays 0/5 once per cycle",[=]{
        auto s=make();auto e=s.observeInput(true,0,0,true,17,pose);check(matches(e,{0,5}));
        for(const auto& event:e)check(event.owner==17&&event.performance=="weapon/first.ssc"&&!event.stop&&event.pose&&simd::all(event.position==V3{7,8,9}));
        check(s.observeInput(true,.08f,0,false,17,pose).empty());
    });
    test("Release uses old elapsed, strict frame gate and consumed fire latch",[=]{
        auto s=make();s.observeInput(true,0,0,true,17,pose);
        check(s.update(.125f,8,8,17,pose).empty()); // old0
        check(s.update(.125f,8,8,17,pose).empty()); // old == 1/fps
        check(s.update(.125f,8,8,17,pose).empty()); // consumes fire latch
        auto stopped=s.update(.125f,8,8,17,pose);check(matches(stopped,{5,2,3})&&stopped[0].stop&&!stopped[1].stop);
        check(s.update(.125f,8,8,17,pose).empty());
    });
    test("Held cooldown preserves loop but empty ammo releases it",[=]{
        auto s=make();s.observeInput(true,0,0,true,17,pose);s.update(.2f,30,3,17,pose);
        for(int i=0;i<3;++i){s.observeInput(true,.5f,0,false,17,pose);check(s.update(.05f,30,3,17,pose).empty());}
        s.observeInput(true,.5f,0,false,17,pose);check(matches(s.update(.05f,30,0,17,pose),{5,2,3}));
    });
    test("Rejected hot Fire attempt clears input latch and later fire restarts",[=]{
        auto s=make();s.observeInput(true,0,0,true,17,pose);s.update(.2f,30,3,17,pose);
        s.observeInput(true,0,0,false,17,pose);check(matches(s.update(.1f,30,3,17,pose),{5,2,3}));
        // Holding during the overheat timer cannot re-arm the sound.
        s.observeInput(true,0,1,false,17,pose);check(s.update(.1f,30,3,17,pose).empty());
        check(matches(s.observeInput(true,0,0,true,17,pose),{0,5}));
    });
    test("Release patch4 has strict randomized .5-to-1.5 second spacing",[=]{
        unsigned draws=0;VehicleWeaponSoundState s({"one"},[&]{++draws;return 32767u;});
        s.observeInput(true,0,0,true,17,pose);s.update(.25f,8,3,17,pose);s.update(.25f,8,3,17,pose);
        // Timer equals initial interval1 after the add: release without patch4.
        check(matches(s.update(.5f,8,3,17,pose),{5,2,3})&&draws==0);
        s.observeInput(true,0,0,true,17,pose);s.update(.25f,8,3,17,pose);s.update(.25f,8,3,17,pose);
        check(matches(s.update(.25f,8,3,17,pose),{5,2,3,4})&&draws==1);
        s.observeInput(true,0,0,true,17,pose);s.update(.25f,8,3,17,pose);s.update(.25f,8,3,17,pose);
        check(matches(s.update(1.f,8,3,17,pose),{5,2,3})&&draws==1);
    });
    test("Silent weapons produce no events or random draws",[=]{
        unsigned draws=0;VehicleWeaponSoundState s({},[&]{++draws;return 0u;});
        check(s.observeInput(true,0,0,true,17,pose).empty());check(s.update(10,30,0,17,pose).empty());check(s.stop(17,pose).empty()&&draws==0);
    });
    test("Owner shutdown stops every script and avoids a duplicate release",[=]{
        auto s=make();s.observeInput(true,0,0,true,17,pose);auto stopped=s.stop(17,pose);
        check(stopped.size()==2&&stopped[0].performance=="weapon/first.ssc"&&stopped[1].performance=="weapon/second.ssc");
        for(const auto& e:stopped)check(e.stop&&e.patches.empty());check(s.update(10,30,0,17,pose).empty());
    });
}
