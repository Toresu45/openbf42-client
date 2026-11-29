// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/passive_vehicle_forces.hpp"
#include "../src/collision_transform.hpp"
// Arithmetic and state-order regressions from assembly; these are not recordings
// from a running retail aircraft / boat simulation.
static void passiveVehicleForceTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    auto close=[](float a,float b,float tolerance=1e-5f){return std::fabs(a-b)<tolerance;};
    test("Wing lift retains zero-speed, zero-incidence and post-stall normal drag",[&]{
        check(originalWingLift(V3{0,0,0},V3{0,1,0},1)==0);
        check(originalWingLift(V3{0,0,10},V3{0,1,0},1)==0);
        check(close(originalWingLift(V3{0,10,0},V3{0,1,0},1.5f),.09375f));
        check(close(originalWingLift(V3{0,-10,0},V3{0,1,0},1.5f),-.09375f));
        float high=originalWingLift(V3{0,10,0},V3{0,1,0},1),low=originalWingLift(V3{0,5,0},V3{0,1,0},1);
        check(high==low*4);
    });
    test("Wing lift curve keeps the retail signed pre-stall contribution",[&]{
        float z=float(std::sqrt(75.));
        check(close(originalWingLift(V3{0,5,z},V3{0,1,0},1),.19791667f));
        check(close(originalWingLift(V3{0,-5,z},V3{0,1,0},1),-.19791667f));
        // No acos-like front/back sign gate: reversing forward keeps normal incidence.
        check(originalWingLift(V3{0,5,z},V3{0,1,0},1)==originalWingLift(V3{0,5,-z},V3{0,1,0},1));
    });
    test("Wing loader recovers specialized defaults independently of mobile flag",[&]{
        VehicleNode n;n.type="wing";auto s=PassiveVehicleWing::load(n);
        check(s.wingLift==1&&s.flapLift==.1f&&!s.automaticReset&&!s.regulated);
        check(s.pitch.acceleration==.1f&&s.pitch.maxSpeed==1&&s.pitch.minimum==0&&s.pitch.maximum==0);
        n.properties={{"setwinglift","0"},{"setflaplift","2"},{"setpositionoffset","1/2/3"},{"setautomaticreset","1"}};
        s=PassiveVehicleWing::load(n);check(s.wingLift==0&&s.flapLift==2&&s.automaticReset&&simd::all(s.positionOffset==V3{1,2,3}));
    });
    test("Wing water and air use different velocity and density branches",[&]{
        PassiveVehicleWing s;s.wingLift=1;s.flapLift=0;
        auto root=matrix_identity_float4x4;root.columns[3].y=500;
        s.inputUpdate(root,matrix_identity_float4x4,1.f/30);
        auto above=s.physics(root,root,matrix_identity_float4x4,V3{0,0,0},V3{0,10,0},V3{0,0,0},-9.82f,0,V3{0,0,0});
        check(close(above.acceleration.y,-.03125f));
        auto calm=s.physics(root,root,matrix_identity_float4x4,V3{0,0,0},V3{0,10,0},V3{0,0,0},-9.82f,0,V3{0,10,0});
        check(calm.acceleration.y==0);
        root.columns[3].y=-1;
        auto submerged=s.physics(root,root,matrix_identity_float4x4,V3{0,0,0},V3{0,10,0},V3{0,0,0},-9.82f,0,V3{0,10,0});
        check(close(submerged.acceleration.y,-.625f));
        auto capped=s.physics(root,root,matrix_identity_float4x4,V3{0,0,0},V3{0,10000,0},V3{0,0,0},-9.82f,0,V3{0,0,0});
        check(capped.acceleration.y==-200);
    });
    test("Critical wing damage uses authored lift, world X and last hit place",[&]{
        VehicleNode n;n.type="wing";n.properties={{"setwinglift","4"},{"setflaplift","2"}};
        auto s=PassiveVehicleWing::load(n);
        s.critical(V3{15,99,-10},V3{10,0,0},10,V3{1,0,0});
        check(s.wingLift==3&&s.flapLift==1.5f);
        s.critical(V3{15,99,-10},V3{10,0,0},10,V3{-1,0,0});
        check(s.wingLift==1&&s.flapLift==.5f); // applies template again, not damaged lift
        s.critical(V3{-100,0,0},V3{10,0,0},10,V3{0,0,0});
        check(s.wingLift==.4f&&s.flapLift==.2f);
        s.restoreLift();check(s.wingLift==4&&s.flapLift==2);
    });
    test("Resetting wing still clips with zero acceleration and nonzero constant rotation",[&]{
        PassiveVehicleWing s;s.automaticReset=true;s.pitch={-3,3,0,0,1,10,0};
        s.inputUpdate(matrix_identity_float4x4,matrix_identity_float4x4,1.f/30);check(s.pitch.angle==3);
        s.pitch.minimum=s.pitch.maximum=0;s.pitch.angle=181;
        s.inputUpdate(matrix_identity_float4x4,matrix_identity_float4x4,1.f/30);check(s.pitch.angle==-179);
    });
    test("Wing force point uses root orientation and immediate-parent translation",[&]{
        PassiveVehicleWing s;s.positionOffset={1,0,0};
        auto root=placementTransform(V3{10,20,30},V3{90,0,0});
        auto parent=placementTransform(V3{11,22,33},V3{0,0,0});
        s.inputUpdate(parent,matrix_identity_float4x4,1.f/30);
        auto out=s.physics(root,parent,matrix_identity_float4x4,V3{1,0,0},V3{0,0,0},V3{0,0,0},-9.82f,0,V3{0,0,0});
        auto expected=originalTransformDirection(root,V3{2,0,0})+parent.columns[3].xyz;
        check(simd::length(out.point-expected)<1e-6f&&out.apply);
    });
    test("Wing regulator affects the next object-update and preserves visual angle",[&]{
        VehicleNode n;n.type="wing";n.properties={{"setflaplift","4"},{"setpitchoffset",".5"},{"setminrotation","0/-2/0"},{"setmaxrotation","0/2/0"},{"setmaxspeed","0/30/0"},{"setacceleration","0/120/0"},{"setregulatetolift","4.91"}};
        auto s=PassiveVehicleWing::load(n);auto root=matrix_identity_float4x4;root.columns[3].y=10;
        auto visual=s.inputUpdate(root,matrix_identity_float4x4,1.f/30);
        check(visual.columns[1].z==0&&s.forceBasis.columns[1].z<0);
        auto before=s.forceBasis;
        s.physics(root,root,matrix_identity_float4x4,V3{0,0,0},V3{0,0,0},V3{0,0,0},-14.73f,0,V3{0,0,0});
        check(s.regulatorInput==-1&&s.pitch.angle==0&&s.forceBasis.columns[1].z==before.columns[1].z);
        visual=s.inputUpdate(root,matrix_identity_float4x4,1.f/30);
        check(close(s.pitch.angle,-.13333334f)&&visual.columns[1].z<0&&s.forceBasis.columns[1].z<visual.columns[1].z);
    });
    test("Floating hull gates sleep and dry points before its lift and damping",[&]{
        PassiveVehicleFloater s;s.hullHeight=2;s.maxLift=6;s.minLift=2;
        auto b=[]{return GeometryBounds{V3{-1,-1,-2},V3{1,1,2}};};
        check(!s.physics(V3{0,1,0},0,0,b,2,100,0).apply);
        auto disabled=s.physics(V3{0,1,0},0,-1,b,2,100,.1f);
        check(!disabled.apply&&!disabled.wake);
        check(!s.physics(V3{0,2,0},0,100,b,2,100,0).apply);
        auto still=s.physics(V3{0,1,0},0,100,b,2,100,0);
        check(still.apply&&!still.wake&&close(still.acceleration.y,4.5f));
        auto rising=s.physics(V3{0,1,0},0,100,b,2,100,.1f);
        auto falling=s.physics(V3{0,1,0},0,100,b,2,100,-.1f);
        check(close(rising.acceleration.y,-13.1f)&&close(falling.acceleration.y,22.1f));
    });
    test("floater queries a wet awake parent and skips force when geometry is missing",[&]{
        PassiveVehicleFloater floater;floater.hullHeight=2;floater.minLift=2;floater.maxLift=6;
        unsigned lookups=0;
        auto absent=[&]()->std::optional<GeometryBounds>{++lookups;return {};};
        check(!floater.physics({0,1,0},0,0,absent,1,10,0).apply);
        check(!floater.physics({0,3,0},0,100,absent,1,10,0).apply&&lookups==0);
        floater.sinkingStep=.01f;
        auto result=floater.physics({0,1,0},0,100,absent,1,10,0);
        check(lookups==1&&result.wake&&!result.apply&&floater.sinkingOffset==.01f);
    });
    test("Floating hull clamps depth after metre-valued blend and respects gravity",[&]{
        PassiveVehicleFloater s;s.hullHeight=2;s.maxLift=6;s.minLift=2;
        auto b=[]{return GeometryBounds{V3{-1,-1,-2},V3{1,1,2}};};
        auto partial=s.physics(V3{0,1.5f,0},0,100,b,0,100,0,-9.82f);
        check(partial.acceleration.y==1); // depth .5 m -> 50% lift blend, 25% immersion
        auto full=s.physics(V3{0,-5,0},0,100,b,0,100,0,-9.82f);
        check(full.acceleration.y==6);
        s.waterHeightControl=-.5f;auto control=s.physics(V3{0,1.5f,0},0,0,b,0,100,0,-9.82f);
        check(control.wake&&control.apply&&control.acceleration.y==.5f);
    });
    test("Floating sinking advances once per physics frame and wakes sleeping parent",[&]{
        VehicleNode n;n.type="floatingbundle";n.properties={{"sethullheight","2.8"},{"setsinkingspeedmod","7"},{"setwaterheight","99"},{"setdragmodifier","1"}};
        auto s=PassiveVehicleFloater::load(n);check(s.waterHeightControl==0&&s.hullHeight==2.8f);
        s.startSinking(V3{0,0,0},V3{10,0,0},10);check(s.sinkingSpeedModifier==1&&close(s.sinkingStep,.0425f));
        auto b=[]{return GeometryBounds{V3{-1,-1,-2},V3{1,1,2}};};
        auto first=s.physics(V3{10,0,0},0,-1,b,0,100,0);check(first.wake&&first.apply&&s.sinkingOffset==s.sinkingStep);
        s.physics(V3{10,0,0},0,0,b,0,100,0);check(s.sinkingOffset==s.sinkingStep*2);
    });
    test("Stopped propeller opposes forward motion but preserves lateral velocity",[&]{
        VehicleNode n;n.type="engine";n.properties={{"setenginetype","c_ETPlane"},{"setdifferential","5"},{"setnopropellereffectatspeed","100"}};
        auto s=PassivePropeller::load(n);auto root=matrix_identity_float4x4;
        auto forward=s.physics(root,V3{30,0,100},0),reverse=s.physics(root,V3{30,0,-100},0);
        check(forward.apply&&forward.acceleration.x==0&&close(forward.acceleration.z,-18.617021f));
        check(reverse.acceleration.z==-forward.acceleration.z);
        check(s.physics(root,V3{30,0,0},0).acceleration.z==0);
        root.columns[3].y=500;auto high=s.physics(root,V3{0,0,100},0);
        check(high.acceleration.z==forward.acceleration.z*.25f);
    });
    test("Plane propeller submersion gate differs from ship and waterline equality",[&]{
        PassivePropeller s;auto world=matrix_identity_float4x4;
        check(s.physics(world,V3{0,0,10},0).apply);
        world.columns[3].y=-.001f;check(!s.physics(world,V3{0,0,10},0).apply);
        s.waterPropeller=true;check(s.physics(world,V3{0,0,10},0).apply);
        world.columns[3].y=1000;check(s.physics(world,V3{0,0,10},0).acceleration.z==0);
    });
}
