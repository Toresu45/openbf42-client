// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/ui_viewport.hpp"
#include "../src/spawn_menu.hpp"
#include "../src/spawn_menu_state.hpp"
template<class Test> void uiViewportTests(Test test) {
    test("UI viewport preserves original 4:3 geometry across fullscreen shapes",[]{
        for(auto size:{bf::V2{800,600},bf::V2{1920,1080},bf::V2{2560,1600},bf::V2{3440,1440},bf::V2{900,1600}}){
            bf::UiViewport ui(size.x,size.y);auto center=ui.project({400,300});check(simd::length(center-size*.5f)<.001f);
            auto a=ui.project({280,30}),b=ui.project({792,542});check(std::fabs((b.x-a.x)-(b.y-a.y))<.001f);
            auto cursor=ui.project({20,20})-ui.project({0,0});check(std::fabs(cursor.x-cursor.y)<.001f);
        }
    });
    test("Fullscreen UI click inverse selects the painted marker and original Done hit area",[]{
        bf::SpawnMenuMap map;map.expansion=1;bf::SpawnMenuGroup group{3,2,true,{995,100,856}};
        auto marker=map.mapToScreen(map.worldToMap(group.position));bf::SpawnMenuButton done{"Kit/DoneSpawnInterface",{600,557,109,25}};
        for(auto size:{bf::V2{800,600},bf::V2{1920,1080},bf::V2{3440,1440},bf::V2{900,1600}}){
            bf::UiViewport ui(size.x,size.y);bf::SpawnMenuState menu;menu.activate(true);
            check(menu.click(ui.unproject(ui.project(marker)),1,{}, {group},map)&&menu.chosenGroup==3);
            auto click=ui.unproject(ui.project({654,570}));check(done.contains(click.x,click.y));
            check(!done.contains(ui.unproject({0,0}).x,ui.unproject({0,0}).y));
        }
    });
    test("UI viewport backing scale does not change pointer targets",[]{
        bf::UiViewport points(1200,820),pixels(2400,1640);bf::V2 cursor{835,471};
        check(simd::length(points.unproject(cursor)-pixels.unproject(cursor*2))<.0001f);
        bf::UiViewport wide(1920,1080);check(std::fabs(wide.origin.x-240)<.001f&&std::fabs(wide.origin.y)<.001f&&wide.unproject({0,540}).x<0);
    });
}
