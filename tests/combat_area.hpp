// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/combat_area.hpp"
template<class Test> void combatAreaTests(Test&& test) {
    using namespace bf;
    test("Combat area uses inclusive authored bounds and deadly terrain material",[]{
        CombatAreaSettings s;simd::float2 extent={2048,2048};
        check(!s.outside({0,9999,2048},0,extent));check(s.outside({-0.01f,10,0},0,extent));
        check(s.outside({100,500,100},7,extent));check(!s.outside({100,-100,100},6,extent));
        s.applyScript("game.setActiveCombatArea\ngame.setActiveCombatArea 100 200 300 400\n");
        s.applyScript("game.setActiveCombatArea 20 20 40\ngame.setActiveCombatArea 0 0 1 1 500\n");
        check(s.useActiveArea);check(!s.outside({400,0,600},0,extent));check(s.outside({99,0,300},0,extent));
        s.applyScript("game.setUseActiveCombatArea 0\n");check(!s.outside({99,0,300},0,extent));
    });
    test("Combat area grace threshold is strict and damage resets elapsed to grace",[]{
        CombatAreaSettings s;CombatAreaState state;auto p=simd::float3{-1,0,0};auto extent=simd::float2{2048,2048};
        check(state.update(10,s,true,p,0,extent).damage==0);check(state.elapsed()==10);
        auto first=state.update(.25f,s,true,p,0,extent);check(first.damage==1.25f&&state.elapsed()==10);
        check(first.target==CombatAreaDamageTarget::PrimarySoldier);
        auto next=state.update(.25f,s,true,p,0,extent,42);check(next.damage==1.25f&&next.target==CombatAreaDamageTarget::ControlledObject);
        check(state.update(2,s,true,{0,0,0},0,extent).damage==0&&state.elapsed()==0);
        check(state.update(10,s,true,p,0,extent).damage==0);
    });
    test("Combat area skips dead players and retains original integer warning gate",[]{
        CombatAreaSettings s;CombatAreaState state;auto p=simd::float3{-1,0,0};auto extent=simd::float2{2048,2048};
        state.update(.5f,s,true,p,0,extent);check(!state.warningVisible());
        state.update(.5f,s,true,p,0,extent);check(state.warningVisible()&&state.warningSeconds(s)==9);
        state.update(100,s,false,{10,0,10},0,extent);check(state.elapsed()==1);
        state.update(.25f,s,true,{10,0,10},0,extent);check(state.elapsed()==0&&!state.warningVisible());
    });
    test("Combat area literal configuration preserves comment and setter order",[]{
        CombatAreaSettings s;s.applyScript("rem game.setTimeAllowedOutSideWorld 90\nbeginRem\ngame.setDamageForBeingOutSideWorld 99\nendRem\ngame.setTimeAllowedOutSideWorld 256\ngame.setDamageForBeingOutSideWorld 3\ngame.setActiveCombatArea 0 0 100 100\ngame.setUseActiveCombatArea 0\n");
        check(s.timeAllowed==0&&s.damagePerSecond==3&&!s.useActiveArea);
        CombatAreaState state;check(state.update(.5f,s,true,{-1,0,0},0,{100,100}).damage==1.5f);
    });
}
