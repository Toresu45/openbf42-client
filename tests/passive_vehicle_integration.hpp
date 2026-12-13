// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static void passiveVehicleIntegrationTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    test("Specialized wing engine spring and floater factories register without optional mobile flag",[]{
        VehicleModel m;m.nodes.resize(5);m.nodes[0].type="playercontrolobject";
        for(unsigned i=1;i<5;++i){m.nodes[i].parent=0;m.nodes[i].type=std::array<const char*,4>{"wing","engine","spring","floatingbundle"}[i-1];}
        std::map<std::string,Mesh> meshes;VehicleCollisionGraph g(m,meshes);
        check(g.worldPhysicsOrder()==std::vector<size_t>({4,3,2,1}));
    });
    test("Unoccupied roll-when-occupied spring uses ordinary grip while preserving bit eight",[]{
        VehicleResponse ordinary(1),empty(9);V3 x={0,0,0},y=x;
        for(auto* r:{&ordinary,&empty})r->accumulate(V3{0,0,0},V3{1,0,2},V3{0,1,0},{1,0,0},{1,0,0},.1f);
        VehicleResponse::Calls a,b;a.friction=[&](V3 v){x=v;};b.friction=[&](V3 v){y=v;};
        ordinary.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},nullptr,nullptr,a);
        empty.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},nullptr,nullptr,b);
        check(simd::all(x==y)&&(empty.contacts.flags&8));
    });
    test("Authored no-grip and contact-grip springs use distinct friction branches",[]{
        VehicleNode node;node.properties["grip"]="c_PGFContactGrip";
        check(VehicleSpring::initialGrip(node)==1);
        node.properties["grip"]="c_PGFNoGrip";
        VehicleResponse response(VehicleSpring::initialGrip(node));
        response.accumulate({0,0,0},{1,0,2},{0,1,0},{1,0,1},{1,0,1},.1f);
        unsigned calls=0;VehicleResponse::Calls sink;
        sink.resistance=sink.friction=[&](V3){++calls;};
        response.friction(-14.73f,30,100,{0,0,1},{1,0,0},nullptr,nullptr,sink);
        check(response.grip==0&&!calls&&response.contacts.count==1&&response.contacts.flags==0);
    });
    test("Dummy track wheel spins but retains accumulator and contributes no resistance or friction",[]{
        CarEngine engine({{-1,1,0,0},4,4,.95f,.45f,1,5});engine.feedbackType=6;
        VehicleResponse r(0x24);r.accumulate(V3{0,0,0},V3{1,0,2},V3{0,1,0},{1,0,3},{1,0,3},.1f);
        unsigned forces=0,spins=0;VehicleResponse::Calls c;c.friction=c.resistance=[&](V3){++forces;};c.wake=[&]{++forces;};c.spin=[&](float){++spins;};
        GeometryBounds bounds{V3{-1,-1,-1},V3{1,1,1}};
        auto count=r.contacts.count;r.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},&bounds,&engine,c);
        check(!forces&&spins==1&&r.contacts.count==count&&engine.feedbackCount==0);
        c.nodeSleeping=true;r.friction(-14.73f,30,0,V3{0,0,1},V3{1,0,0},&bounds,&engine,c);check(spins==1);
    });
    test("Ordinary dummy grip retains its flag and uses normal contact forces without engine feedback",[]{
        VehicleResponse normal(1),dummy(0x20);
        CarEngine engine({{-1,1,0,0},4,4,.95f,.45f,1,5});engine.rpm=.8f;
        for(auto* r:{&normal,&dummy})r->accumulate(V3{0,0,0},V3{1,0,2},V3{0,1,0},{1,0,3},{1,0,3},.1f);
        check(simd::all(normal.springCorrection()==dummy.springCorrection()));
        V3 normalForce{},dummyForce{},normalResistance{},dummyResistance{};unsigned wakes=0,spins=0;
        VehicleResponse::Calls a,b;a.friction=[&](V3 v){normalForce=v;};b.friction=[&](V3 v){dummyForce=v;};
        a.resistance=[&](V3 v){normalResistance=v;};b.resistance=[&](V3 v){dummyResistance=v;};
        a.wake=b.wake=[&]{++wakes;};a.spin=b.spin=[&](float){++spins;};
        normal.spin=dummy.spin=33.f;
        GeometryBounds bounds{V3{-1,-1,-1},V3{1,1,1}};
        normal.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},&bounds,&engine,a);
        dummy.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},&bounds,&engine,b);
        check(simd::all(normalForce==dummyForce)&&simd::any(dummyForce!=V3{})&&simd::all(normalResistance==dummyResistance));
        // 0x3d53c tests permanent roll/engine bits before reading bounds or writing a wheel pose.
        check(wakes==2&&spins==0&&normal.spin==33.f&&dummy.spin==33.f&&dummy.contacts.count==0&&(dummy.contacts.flags&0x20)&&engine.feedbackCount==0);
    });
    test("Stopped tank engine feedback clamps then selects extreme without averaging",[]{
        CarEngine engine({{-1,1,0,0},4,4,.95f,.45f,1,5});engine.feedbackType=6;
        float positive=engine.wheelFeedback(V3{0,0,100},V3{0,0,1});
        check(positive==1&&engine.feedback==positive&&engine.feedbackCount==0);
        engine.wheelFeedback(V3{0,0,-100},V3{0,0,1});check(engine.feedback==positive);
        engine.rpm=-.1f;engine.feedback=0;float negative=engine.wheelFeedback(V3{0,0,-100},V3{0,0,1});
        check(negative==-1&&engine.feedback==negative&&engine.feedbackCount==0);
    });
}
