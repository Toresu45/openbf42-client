// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/spawn_menu_state.hpp"
#include <cmath>
static void spawnMenuStateTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    test("Team change retains displayed choice but clears candidate/submission until fresh spawn",[]{
        SpawnMenuState s;s.chosenGroup=s.candidateGroup=s.submittedGroup=4;
        check(!s.requestTeam(2,2)&&s.teamChanges==0&&s.submittedGroup==4);
        check(s.requestTeam(1,2)&&s.teamChanges==1&&s.chosenGroup==4&&s.candidateGroup==0&&s.submittedGroup==0);
        SpawnMenuPlayerView p;p.team=1;s.update(0,p,{});check(s.teamChanges==1);
        p.alive=true;s.update(0,p,{});check(s.teamChanges==0);
        s.requestTeam(2,1);s.update(0,p,{});check(s.teamChanges==1);
    });
    test("Spawn menu full map retains original 800 by 600 placement",[]{
        SpawnMenuMap m;m.expansion=1;check(m.position().x==280&&m.position().y==30&&m.size().x==512);
        m.expansion=0;check(m.position().x==620&&m.size().x==175);
    });
    test("Spawn menu expansion uses original exponential gain and strict panel activation",[]{
        SpawnMenuMap m;m.expansion=1;m.expansion=0;m.updateExpansion(.1f,true);
        float expected=1.f-float(std::exp(double(float(-9.f*.1f))));check(m.expansion==expected&&!m.panelReady());
        m.expansion=.8f;check(!m.panelReady());m.updateExpansion(.1f,true);check(m.panelReady());
    });
    test("Spawn menu initial growth follows original camera center and default zoom",[]{
        SpawnMenuMap m;check(m.expansion==0&&m.zoomExponent==0&&m.mapCenter.x==0);
        m.setCameraCenter(V3{870,97,873});check(m.mapCenter.x==870.f/2048&&m.mapCenter.y==-873.f/2048);
        m.updateZoom(.1f);float expected=1.5f*(1.f-float(std::exp(double(float(-6.f*.1f)))));check(m.zoomExponent==expected);
        m.zoomExponent=1.499f;m.updateZoom(0);check(m.zoomExponent==1.5f);
        m.expansion=1;auto uv=m.screenToMapUnclipped(m.position());check(uv.x==0&&uv.y==0);
    });
    test("Spawn map angle freezes for dead player below expansion gate then reaches north",[]{
        SpawnMenuMap m;m.mapAngle=.2f;m.expansion=.79f;m.updateAngle(V3{1,0,0},false,false);check(m.mapAngle==.2f);
        m.mapAngle=0;m.expansion=.5f;m.updateAngle(V3{1,0,0},true,false);check(std::fabs(m.mapAngle-.7853981852531433f)<.000001f);
        m.expansion=1;m.updateAngle(V3{1,0,0},true,false);check(std::fabs(m.mapAngle)<.000001f);
        m.expansion=0;m.mapAngle=0;m.updateAngle(V3{-1,0,0},true,false);check(std::fabs(m.mapAngle+1.5707963705062866f)<.000001f);
        m.mapAngle=0;m.updateAngle(V3{-1,0,0},true);check(m.mapAngle==0);
    });
    test("Spawn menu coordinates invert Z and wrap exact map boundaries",[]{
        SpawnMenuMap m;m.expansion=1;m.mapSize=1024;
        auto a=m.worldToMap(V3{256,100,256});check(a.x==.25f&&a.y==.75f);
        auto b=m.worldToMap(V3{1024,0,0});check(b.x==0&&b.y==0);
        auto c=m.worldToMap(V3{-256,0,-256});check(c.x==.75f&&c.y==.25f);
    });
    test("Spawn menu battle-area projection honors authored offset and dimensions",[]{
        SpawnMenuMap m;m.expansion=1;m.battleArea=true;m.areaMinimum=V2{100,200};m.areaSize=V2{400,800};
        auto a=m.worldToMap(V3{200,0,400});check(a.x==.25f&&a.y==.75f);
    });
    test("Spawn menu click transform excludes the precise rectangle border",[]{
        SpawnMenuMap m;m.expansion=1;check(!m.screenToMap(V2{280,286})&&!m.screenToMap(V2{792,286}));
        check(!m.screenToMap(V2{536,30})&&!m.screenToMap(V2{536,542}));
        auto p=m.screenToMap(V2{536,286});check(p&&p->x==.5f&&p->y==.5f);
    });
    test("Spawn menu zoom and angle click inverse preserves centered map coordinates",[]{
        SpawnMenuMap m;m.expansion=1;m.expansion=.4f;m.zoomExponent=1.25f;m.mapAngle=.3f;m.mapCenter=V2{.4f,.6f};
        V2 p={.45f,.53f};auto q=m.screenToMap(m.mapToScreen(p));
        check(q&&std::fabs(q->x-p.x)<.000001f&&std::fabs(q->y-p.y)<.000001f);
    });
    test("Spawn full-map markers clamp before paint wrapping at original map edges",[]{
        SpawnMenuMap m;m.expansion=1;auto p=m.fullMapMarkerScreen(V3{1024,0,1024});check(p.x==536&&p.y==286);
        p=m.fullMapMarkerScreen(V3{0,0,0});check(std::fabs(p.x-285.12f)<.0001f&&std::fabs(p.y-536.88f)<.0001f);
        p=m.fullMapMarkerScreen(V3{2048,0,2048});check(std::fabs(p.x-786.88f)<.0001f&&std::fabs(p.y-35.12f)<.0001f);
    });
    test("Spawn menu centroid excludes critical Armor without checking point activity",[]{
        auto p=originalSpawnMenuCentroid({{V3{1,2,3},false},{V3{3,4,5},false},{V3{90,90,90},true}});
        check(p.x==2&&p.y==3&&p.z==4);
        p=originalSpawnMenuCentroid({{V3{90,90,90},true}});check(p.x==0&&p.y==0&&p.z==0);
    });
    test("Spawn map click chooses nearest eligible friendly centroid",[]{
        SpawnMenuState s;s.activate(true);SpawnMenuMap m;m.expansion=1;SpawnMenuPlayerView p;
        std::vector<SpawnMenuGroup> groups={{1,1,true,V3{1024,0,1024}},{2,2,false,V3{1024,0,1024}},
            {3,2,true,V3{1050,0,1024}},{4,2,true,V3{1100,0,1024}}};
        check(s.click(V2{536,286},1,p,groups,m)&&s.chosenGroup==3&&s.submittedGroup==0);
    });
    test("Spawn map exact ties retain first group in manager order",[]{
        SpawnMenuState s;s.activate(true);SpawnMenuMap m;m.expansion=1;SpawnMenuPlayerView p;
        std::vector<SpawnMenuGroup> groups={{4,2,true,V3{1024,0,1024}},{8,2,true,V3{1024,0,1024}}};
        s.click(V2{536,286},1,p,groups,m);check(s.chosenGroup==4);
    });
    test("Spawn map empty-space click preserves previous candidate and does not submit",[]{
        SpawnMenuState s;s.activate(true);s.chosenGroup=s.candidateGroup=4;SpawnMenuMap m;m.expansion=1;
        check(s.click(V2{536,286},1,{}, {},m)&&s.chosenGroup==4&&s.submittedGroup==0);
    });
    test("Spawn map selection radius is normalized and strict",[]{
        SpawnMenuState s;s.activate(true);SpawnMenuMap m;m.expansion=1;m.mapSize=1;SpawnMenuPlayerView p;
        std::vector<SpawnMenuGroup> groups={{7,2,true,V3{.65f,0,.5f}}};
        s.click(V2{536,286},1,p,groups,m);check(s.chosenGroup==7);
        s.chosenGroup=s.candidateGroup=0;groups[0].position.x=.650001f;
        s.click(V2{536,286},1,p,groups,m);check(s.chosenGroup==0);
    });
    test("Spawn map ignores other buttons and blocked overlays",[]{
        SpawnMenuState s;SpawnMenuPlayerView p;
        check(!s.click(V2{536,286},1,p,{},{}));s.activate(true);
        check(!s.click(V2{536,286},2,p,{},{}));s.scoreboard=true;check(!s.click(V2{536,286},1,p,{},{}));
    });
    test("Spawn Done submits even zero selection without an automatic group fallback",[]{
        SpawnMenuState s;s.activate(true);auto q=s.confirm(false);
        check(q&&*q==0&&!s.visible&&s.submittedGroup==0);
        s.chosenGroup=4;s.activate(true);q=s.confirm(false);check(q&&*q==4&&s.submittedGroup==4);
    });
    test("Spawn Close cancels delayed opening without submitting selection",[]{
        SpawnMenuState s;s.activate(true);s.chosenGroup=4;s.autoOpenPending=true;s.close();
        check(!s.visible&&s.manuallyClosed&&!s.autoOpenPending&&s.submittedGroup==0);
    });
    test("Spawn Enter opens then confirms for dead player and only toggles while alive",[]{
        SpawnMenuState s;s.chosenGroup=4;check(!s.enter(false)&&s.visible);
        auto q=s.enter(false);check(q&&*q==4&&!s.visible);
        check(!s.enter(true)&&s.visible);check(!s.enter(true)&&!s.visible);
    });
    test("Spawn death opening waits until after a strictly negative five-second timer",[]{
        SpawnMenuState s;SpawnMenuPlayerView p;p.alive=true;s.update(0,p,{});p.alive=false;
        s.update(5,p,{});check(s.autoOpenPending&&s.autoOpenDelay==0&&!s.visible);
        s.update(.1f,p,{});check(s.autoOpenPending&&s.autoOpenDelay<0&&!s.visible);
        s.update(.1f,p,{});check(s.visible&&!s.autoOpenPending&&s.autoOpenDelay==0);
    });
    test("Spawn submitted request suppresses delayed reopening and pause freezes delay",[]{
        SpawnMenuState s;SpawnMenuPlayerView p;p.alive=true;s.update(0,p,{});p.alive=false;p.gameState=4;
        s.update(10,p,{});check(s.autoOpenDelay==5&&!s.visible);
        p.gameState=1;p.requestedGroup=3;s.update(6,p,{});s.update(1,p,{});check(!s.visible&&s.autoOpenPending);
    });
    test("Spawn lost friendly point opens menu and suppresses hint on following update",[]{
        SpawnMenuState s;s.chosenGroup=s.submittedGroup=4;SpawnMenuPlayerView p;p.requestedGroup=4;
        std::vector<SpawnMenuGroup> g={{4,1,true,V3{0,0,0}}};s.update(0,p,g);
        check(s.visible&&s.lostSpawnPoint&&s.submittedGroup==0&&s.showSpawnText);
        s.update(0,p,g);check(!s.showSpawnText);
    });
    test("Spawn lost-point authored timeout runs while menu is closed and resets before clearing",[]{
        SpawnMenuState s;s.lostSpawnPoint=true;s.updateLostPointTimeout(4.5f);
        check(s.lostSpawnPoint&&s.lostPointElapsed==4.5f&&!s.visible);
        s.lostSpawnPoint=false;s.updateLostPointTimeout(20);check(s.lostPointElapsed==4.5f);
        s.lostSpawnPoint=true;s.updateLostPointTimeout(.5f);check(!s.lostSpawnPoint&&s.lostPointElapsed==0);
    });
    test("Spawn hint requires both server request and interface confirmation",[]{
        SpawnMenuState s;SpawnMenuPlayerView p;p.requestedGroup=4;
        check(std::string(s.spawnTextKey(p))=="RESPAWN_SPAWN_POINT_NOT_SELECTED");s.submittedGroup=4;
        check(std::string(s.spawnTextKey(p))=="RESPAWN_SPAWN_POINT_SELECTED");
        check(SpawnMenuState::countdown(4.9f)==4&&SpawnMenuState::countdown(-.9f)==0);
        check(std::string(SpawnMenuState::countdownKey(3))=="TIME_TO_START");
    });
}
