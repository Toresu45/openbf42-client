// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/soldier_lifecycle.hpp"
#include "../src/respawn_settings.hpp"
static void soldierLifecycleTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    test("Ordered server respawn settings preserve wave fields and fixed-delay mode",[]{
        RespawnClock clock;clock.waiting=4;clock.windowRemaining=2;
        auto apply=[&](std::string key,std::string value){return applyRespawnSetting(clock,{{"fixture",1},std::move(key),{std::move(value)}}).status;};
        check(apply("game.timeToNextWave","11")==AiStartupCommandStatus::Applied);
        check(clock.waitInterval==11&&clock.waiting==4&&clock.windowRemaining==2);
        check(apply("game.spawnWaveTime","7")==AiStartupCommandStatus::Applied);
        check(clock.windowDuration==7&&clock.windowRemaining==7&&clock.deathDelay()==22);
        apply("game.spawnDelay","2.5");apply("game.spawnWaves","0");check(clock.joinDelay()==2.5&&clock.deathDelay()==2.5);
        apply("game.spawnPlayers","0");check(!clock.spawnPlayers);
        check(apply("game.spawnDelay","bad")==AiStartupCommandStatus::Rejected&&clock.fixedDelay==2.5);
    });
    test("Initial joining wait uses complete configured window independent of current window remainder",[]{
        RespawnClock w;check(w.joinDelay()==25);w.waiting=5;w.windowRemaining=1;
        check(w.joinDelay()==25&&w.deathDelay()==26);w.waiting=5.25f;check(w.joinDelay()==5.25f);
        w.waiting=200;check(w.joinDelay()==127);w.waves=false;w.fixedDelay=-1;check(w.joinDelay()==0);w.fixedDelay=3;check(w.joinDelay()==3);
    });
    test("Respawn clock begins inside the original five-second wave",[]{
        RespawnClock w;check(w.waiting==0&&w.windowRemaining==5&&w.deathDelay()==25);
        w.update(1,{},[](auto&){return false;});check(w.waiting==0&&w.windowRemaining==4&&w.deathDelay()==24);
    });
    test("Respawn wave retains exact zero and discards reset overshoot",[]{
        RespawnClock w;w.update(5,{},[](auto&){return false;});check(w.waiting==0&&w.windowRemaining==0);
        w.update(.25f,{},[](auto&){return false;});check(w.waiting==20&&w.windowRemaining==5);
    });
    test("Respawn kill delay excludes the approaching wave inside its five-second gate",[]{
        RespawnClock w;w.waiting=5;w.windowRemaining=5;check(w.deathDelay()==30);
        w.waiting=5.25f;check(w.deathDelay()==5.25f);w.waiting=20;check(w.deathDelay()==20);
    });
    test("Respawn team-kill penalty rounds upward by complete wave cycles",[]{
        RespawnClock w;w.waiting=10;w.teamKillPenalty=.5f;check(w.deathDelay(1)==35&&w.deathDelay(3)==60&&w.deathDelay(100)==127);
        w.waves=false;w.fixedDelay=3;check(w.deathDelay(100)==3);
    });
    test("Respawn kill updates only a live player and consumes punishment",[]{
        RespawnClock w;RespawnPlayer p;p.alive=true;p.punishedTeamKills=1;w.killed(p);
        check(!p.alive&&p.remaining==50&&p.punishedTeamKills==0);w.waiting=12;w.killed(p);check(p.remaining==50);
    });
    test("Respawn attempts precede wave rollover and retain three-tick cadence",[]{
        RespawnClock w;w.windowRemaining=0;RespawnPlayer p;p.requestedGroup=2;p.remaining=0;int calls=0;
        auto attempt=[&](auto& q){++calls;check(w.waiting==0);q.alive=true;q.requestedGroup=0;return true;};
        w.update(.25f,{&p},attempt);check(calls==1&&p.alive&&w.waiting==20);
        p.alive=false;p.requestedGroup=2;p.remaining=0;w.waves=false;
        auto count=[&](auto&){++calls;return false;};w.update(.1f,{&p},count);w.update(.1f,{&p},count);check(calls==1);w.update(.1f,{&p},count);check(calls==2);
    });
    test("Respawn needs a submitted group and serves at most one success",[]{
        RespawnClock w;w.waves=false;RespawnPlayer a,b;a.remaining=b.remaining=0;a.requestedGroup=0;b.requestedGroup=2;int calls=0;
        w.update(.1f,{&a,&b},[&](auto& q){++calls;q.alive=true;return true;});check(calls==1&&!a.alive&&b.alive);
    });
    test("Spawn eligibility keeps world bounds inclusive and rejects deadly material seven",[]{
        SoldierSpawnPoint p;SpawnPointInputs in;in.boundsMaximum=V2{100,100};in.worldPosition=V3{100,20,0};check(originalSpawnPointActive(p,in));
        in.worldPosition.x=100.001f;check(!originalSpawnPointActive(p,in));in.worldPosition.x=100;in.terrainMaterial=7;check(!originalSpawnPointActive(p,in));
    });
    test("Spawn eligibility rejects critical ship armor before checking enter policy",[]{
        SoldierSpawnPoint p;SpawnPointInputs in;in.boundsMaximum=V2{100,100};in.ancestorArmorCritical=true;check(!originalSpawnPointActive(p,in));
        in.ancestorArmorCritical=false;p.aiEnterOnSpawn=true;check(originalSpawnPointActive(p,in)&&!originalSpawnPointActive(p,in,true));in.enterableVehicleAvailable=true;check(originalSpawnPointActive(p,in,true));
    });
    test("Spawn minimum height compares against the higher of terrain and water",[]{
        SoldierSpawnPoint p;p.minimumHeight=3;SpawnPointInputs in;in.boundsMaximum=V2{100,100};in.waterLevel=20;in.terrainHeight=10;in.worldPosition=V3{1,23,1};check(originalSpawnPointActive(p,in));in.worldPosition.y=22.99f;check(!originalSpawnPointActive(p,in));
    });
    test("Spawn choice preserves active declaration order and original modulo",[]{
        SoldierSpawnCatalog c;c.points.resize(3);SoldierSpawnGroup g;g.id=2;g.team=2;g.points={0,1,2};c.groups[2]=g;c.points[1].active=false;
        auto input=[](auto&){SpawnPointInputs in;in.boundsMaximum=V2{10,10};return in;};check(c.choose(2,2,3,input)==2&&!c.choose(2,1,3,input));
        uint32_t state=1;check(originalSpawnRandom(state)==16838&&state==1103527590);check(originalSpawnRandom(state)==5758);
    });
    test("Normal soldier spawn adds one world unit without changing horizontal placement",[]{
        M4 m=matrix_identity_float4x4;m.columns[3]={10,20,30,1};auto p=originalSoldierSpawnPosition(m);check(p.x==10&&p.y==21&&p.z==30);
    });
    test("ObjectSpawner recreates a rigid vehicle pose and adds the spawn offset in world axes",[]{
        auto mount=placementTransform(V3{43,12,-7},V3{-109,18,-24});
        const auto pose=originalSpawnerVehiclePose(mount,V3{1,2,3});
        check(simd::all(pose.columns[3].xyz==V3{44,14,-4}));
        for(unsigned i=0;i<3;++i)check(simd::length(pose.columns[i].xyz-mount.columns[i].xyz)<.00001f);
        mount.columns[0].xyz*=.5f;
        const auto rescaled=originalSpawnerVehiclePose(mount,V3{0,0,0});
        check(std::fabs(simd::length(rescaled.columns[0].xyz)-1)<.00001f);
    });
    test("Spawn angle extraction preserves quadrants and the original degrees conversion",[]{
        auto a=originalSoldierSpawnAngles(matrix_identity_float4x4);check(a.x==0&&a.y==0&&a.z==0);
        M4 m=matrix_identity_float4x4;m.columns[0]={0,0,-1,0};m.columns[2]={1,0,0,0};a=originalSoldierSpawnAngles(m);check(std::fabs(a.x-90)<.00001f&&a.y==0&&a.z==0);
        m.columns[0]={0,0,1,0};m.columns[2]={-1,0,0,0};a=originalSoldierSpawnAngles(m);check(std::fabs(a.x+90)<.00001f);
    });
    test("Death camera rises from the death position and retains its last pose after three seconds",[]{
        SoldierDeathCamera c;M4 m=matrix_identity_float4x4;m.columns[3]={10,20,30,1};auto ground=[](float,float){return 0.f;};c.begin(m,V3{0,0,0},V3{870,97,873});
        auto v=c.transformation(0,ground);check(v.columns[3].x==10&&v.columns[3].y==21&&v.columns[3].z==30&&v.columns[2].y==-1);
        c.update(1.5f,ground);v=c.transformation(0,ground);float expected=float(20.+29.*std::sin(3.14*.5*.5)+1.);check(std::fabs(v.columns[3].y-expected)<.00001f);
        c.update(2,ground);auto held=c.transformation(0,ground);check(held.columns[3].y==v.columns[3].y);
    });
    test("Death camera fallback uses authored before-spawn position and independent world clock",[]{
        SoldierDeathCamera c;auto ground=[](float,float){return 0.f;};c.begin(matrix_identity_float4x4,V3{0,0,0},V3{870,97,873});check(c.elapsed==-1);c.update(30,ground);auto v=c.transformation(0,ground);check(c.elapsed==-1&&v.columns[3].x==870&&v.columns[3].y==97);c.end();check(!c.active);
    });
}
