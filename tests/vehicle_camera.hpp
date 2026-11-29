// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/vehicle_seat.hpp"
#include <cstring>
static void vehicleCameraTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    auto make=[](bool offset=true){
        VehicleNode n;n.properties={{"setminrotation","-70/-40/0"},{"setmaxrotation","70/5/0"},{"setmaxspeed","90/90/0"},
            {"setacceleration","5000/-5000/0"},{"setinputtoyaw","c_PIMouseLookX"},{"setinputtopitch","c_PIMouseLookY"},{"togglemouselook","1"}};
        if(offset)n.properties["outsidehudoffset"]="0/-0.4/4.45";return VehicleSeatCamera(n);
    };
    auto same=[](M4 a,M4 b){return std::memcmp(&a,&b,sizeof(a))==0;};
    auto low=[](float,float){return -1000.f;};
    test("Original C sequence inserts outside-HUD only for authored offset",[=]{
        auto c=make();check(c.firstPerson()&&!c.usesOutsideHud());
        c.selectView(VehicleCameraCommand::Cycle);check(c.firstPerson()&&c.usesOutsideHud());
        c.selectView(VehicleCameraCommand::Cycle);check(c.viewMode()==VehicleCameraMode::Chase);
        c.selectView(VehicleCameraCommand::Cycle);check(c.viewMode()==VehicleCameraMode::Front);
        c.selectView(VehicleCameraCommand::Cycle);check(c.viewMode()==VehicleCameraMode::Flyby);
        c.selectView(VehicleCameraCommand::Cycle);check(c.firstPerson()&&!c.usesOutsideHud());
        auto zero=make(false);zero.selectView(VehicleCameraCommand::Cycle);check(zero.viewMode()==VehicleCameraMode::Chase);
    });
    test("F9 returns to cockpit before toggling and mode permissions gate input",[=]{
        auto c=make();c.toggleOutsideHud();c.selectView(VehicleCameraCommand::Front);
        check(c.usesOutsideHud(),"External mode unexpectedly cleared original retained flag");
        c.toggleOutsideHud();check(c.firstPerson()&&!c.usesOutsideHud());c.toggleOutsideHud();check(c.usesOutsideHud());
        c.selectView(VehicleCameraCommand::Chase,false);check(c.firstPerson());
        c.selectView(VehicleCameraCommand::Cockpit,true,false);check(!c.usesOutsideHud());
        c.selectView(VehicleCameraCommand::Cycle,true,false);check(c.viewMode()==VehicleCameraMode::Chase);
        c.resetView();check(c.firstPerson()&&!c.usesOutsideHud());
    });
    test("Original authored camera permission fields reject and skip disabled modes",[=]{
        VehicleNode n;n.properties={{"setminrotation","0/0/0"},{"setmaxrotation","0/0/0"},{"setmaxspeed","0/0/0"},
            {"setacceleration","0/0/0"},{"setinputtoyaw","c_PIMouseLookX"},{"setinputtopitch","c_PIMouseLookY"},
            {"cvmchase","0"},{"cvmflyby","0"}};
        VehicleSeatCamera c(n);c.selectView(VehicleCameraCommand::Chase);check(c.firstPerson());
        c.selectView(VehicleCameraCommand::Cycle);check(c.viewMode()==VehicleCameraMode::Front);
        c.selectView(VehicleCameraCommand::Flyby);check(c.viewMode()==VehicleCameraMode::Front);
        c.selectView(VehicleCameraCommand::Cycle);check(c.firstPerson());
    });
    test("External rear/front placement uses root radius, velocity and world up",[=]{
        M4 world=matrix_identity_float4x4;world.columns[3].xyz={100,200,300};
        auto rear=make(),front=make();rear.selectView(VehicleCameraCommand::Chase);front.selectView(VehicleCameraCommand::Front);
        auto r=rear.transformation(30,world,world,V3{10,0,20},10,0,low);
        auto f=front.transformation(30,world,world,V3{10,0,20},10,0,low);
        check(simd::length(r.columns[3].xyz-V3{94,203.6f,276})<1e-5f);
        check(simd::length(f.columns[3].xyz-V3{106,203.6f,324})<1e-5f);
        check(r.columns[0].y==0&&f.columns[0].y==0,"Chase view inherited aircraft roll");
        check(simd::dot(r.columns[2].xyz,simd::normalize(world.columns[3].xyz-r.columns[3].xyz))>.99999f);
    });
    test("Chase lag follows render seconds and zero-dt reads do not advance it",[=]{
        M4 world=matrix_identity_float4x4;world.columns[3].xyz={0,50,0};auto one=make(),split=make();
        one.selectView(VehicleCameraCommand::Chase);split.selectView(VehicleCameraCommand::Chase);
        auto expected=one.transformation(.2f,world,world,V3{0,0,0},10,0,low);
        M4 actual;for(int i=0;i<2;++i)actual=split.transformation(.1f,world,world,V3{0,0,0},10,0,low);
        check(simd::length(expected.columns[3].xyz-actual.columns[3].xyz)<2e-5f,"Render time subdivision changed chase lag");
        auto zero=split.transformation(0,world,world,V3{0,0,0},10,0,low);
        for(int i=0;i<30;++i)check(same(zero,split.transformation(0,world,world,V3{0,0,0},10,0,low)),"Zero-time read advanced chase state");
        // The original elementwise subtract/add can round the basis once.
        for(unsigned i=0;i<4;++i)check(simd::length(zero.columns[i]-actual.columns[i])<1e-6f,"Zero-time cached matrix differs beyond float roundoff");
        auto moved=world;moved.columns[3].x=20;
        auto read=split.transformation(0,moved,moved,V3{0,0,0},10,0,low);
        check(read.columns[3].x==actual.columns[3].x+20,"Zero-dt matrix delta no longer follows current owner pose");
    });
    test("External camera terrain floor applies before retained displacement",[=]{
        auto c=make();c.selectView(VehicleCameraCommand::Chase);M4 world=matrix_identity_float4x4;world.columns[3].y=2;
        auto a=c.transformation(30,world,world,V3{0,0,0},1,0,[](float,float){return 12.f;});
        check(a.columns[3].y==13.f);
        auto cached=c.transformation(0,world,world,V3{0,0,0},1,0,low);
        check(cached.columns[3].y==13.f,"Chase terrain floor did not survive into cached displacement");
    });
    test("Original flyby retains station and turns to track moving aircraft",[=]{
        auto c=make();c.selectView(VehicleCameraCommand::Flyby);M4 world=matrix_identity_float4x4;world.columns[3].y=30;
        auto a=c.transformation(1,world,world,V3{0,0,0},10,0,low);
        check(std::fabs(a.columns[3].z-38.4f)<1e-5f);
        world.columns[3].x=20;auto b=c.transformation(1,world,world,V3{0,0,0},10,0,low);
        check(simd::length(a.columns[3].xyz-b.columns[3].xyz)==0&&b.columns[2].x>0);
        c.selectView(VehicleCameraCommand::Chase);c.transformation(.1f,world,world,V3{0,0,0},10,0,low);
        c.selectView(VehicleCameraCommand::Flyby);auto restarted=c.transformation(.1f,world,world,V3{0,0,0},10,0,low);
        check(restarted.columns[3].x==20,"Re-entering flyby did not clear frame history");
    });
    test("Flyby final terrain correction is after delta storage",[=]{
        auto c=make();c.selectView(VehicleCameraCommand::Flyby);M4 world=matrix_identity_float4x4;
        auto raised=c.transformation(1,world,world,V3{0,0,0},10,0,[](float,float){return 20.f;});
        check(raised.columns[3].y==20.5f);
        auto original=c.transformation(0,world,world,V3{0,0,0},10,0,low);
        check(original.columns[3].y==1.f,"Final terrain correction contaminated retained flyby station");
    });
    test("Mode changes retain chase displacement and entry resets camera state",[=]{
        auto c=make();M4 world=matrix_identity_float4x4;world.columns[3].y=50;c.selectView(VehicleCameraCommand::Chase);
        auto rear=c.transformation(30,world,world,V3{0,0,0},10,0,low);c.selectView(VehicleCameraCommand::Front);
        auto beginning=c.transformation(.001f,world,world,V3{0,0,0},10,0,low);
        check(beginning.columns[3].z<0&&beginning.columns[3].z>rear.columns[3].z);
        c.resetView();check(same(world,c.transformation(.01f,world,world,V3{0,0,0},10,0,low)));
    });
}
