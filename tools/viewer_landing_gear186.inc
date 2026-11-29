// SPDX-License-Identifier: GPL-3.0-or-later
// The aircraft and pilot use the normal world. An elevated start and a
// root-relative observer give both wheel silhouettes the same viewing angle.
static void auditLandingGear186(Renderer* r,NSString* prefix,const char* name){
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    size_t model=0;
    while(model<world.modelCount()&&world.modelDefinition(model).name!=bf::canonical(name))++model;
    bf::demand(model<world.modelCount(),"Requested gear aircraft is absent from this layout");
    auto& plane=world.dynamics(model);auto& graph=plane.graph;
    auto step=[&](bf::JeepLiveInput input={}){
        world.step(soldier,input);soldier.visualUpdate(1.f/30);
        if(r->wakeRoster)r->wakeRoster->updateDisplayFrame(1.f/30);
        if(world.driving())world.cameraWorld(1.f/30);
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
        if(r->wakeRoster)r->wakeRoster->finishDisplayFrame(1.f/30);
    };
    r->spawnMenu.activate(false);
    bf::demand(world.playerState().alive,"Gear test needs a deployed player");
    auto entrance=bf::vehicleEntryPoint(graph,0);bf::demand(bool(entrance),"Aircraft has no pilot entrance");
    soldier.state().object.setPhysicsPosition(graph.nodes[*entrance]->object.worldPosition());
    bf::JeepLiveInput enter;enter.use=true;step(enter);
    bf::demand(world.drivenModel()==model&&world.piloting(),"Player did not enter the selected aircraft");
    auto& hull=graph.nodes.front()->object;
    auto start=hull.worldPosition()+bf::V3{0,510,0};plane.body.linear.position=start;hull.setPhysicsPosition(start);
    std::vector<size_t> wheels;
    for(size_t i=0;i<graph.model.nodes.size();++i){
        const auto& node=graph.model.nodes[i];
        if(node.type=="spring"&&node.parent>=0&&graph.model.nodes[size_t(node.parent)].type=="landinggear"&&!node.mesh.empty())wheels.push_back(i);
    }
    bf::demand(!wheels.empty(),"Aircraft has no spring meshes under landing-gear joints");
    size_t movingWheel=wheels.front();
    for(auto wheel:wheels){
        const auto& gear=graph.model.nodes[size_t(graph.model.nodes[wheel].parent)];
        auto rotation=bf::AircraftRotation::load(gear);
        if(std::any_of(rotation.axes.begin(),rotation.axes.end(),[](const auto& axis){return axis.acceleration!=0;})){movingWheel=wheel;break;}
    }
    auto& gearNode=graph.nodes[size_t(graph.model.nodes[movingWheel].parent)]->object;
    bf::M4 idleJoint{};
    const auto capture=[&](const char* phase,bool powered){
        const auto root=world.modelWorld(model,0);
        const auto observer=bf::originalRigidInverse(bf::viewMatrix({-3.5f,-2.3f,5.5f},{0,-.75f,-.1f}));
        r->snapshotCamera=bf::originalMatrixMultiply(observer,root);
        const auto frame=world.frames();
        auto& observed=graph.nodes[movingWheel]->object;
        bf::demand((observed.flags&2)&&r->vehicleBatches.count(graph.model.nodes[movingWheel].mesh),"Selected wheel has no visible Metal mesh");
        [r snapshot:[prefix stringByAppendingFormat:@"-gear-%s.png",phase] width:1600 height:1000];
        // A same-frame control image identifies only pixels actually covered
        // by this wheel. A moving empty parent cannot satisfy that comparison.
        observed.updateFlags(0,2);
        @try{[r snapshot:[prefix stringByAppendingFormat:@"-gear-%s-without-wheel.png",phase] width:1600 height:1000];}
        @finally{observed.updateFlags(2,0);}
        if(powered){
            const auto saved=gearNode.relativeTransform();
            bf::originalSetObjectRelativeTransformation(gearNode,idleJoint);
            @try{[r snapshot:[prefix stringByAppendingString:@"-gear-powered-idle-joint.png"] width:1600 height:1000];}
            @finally{bf::originalSetObjectRelativeTransformation(gearNode,saved);}
        }else idleJoint=gearNode.relativeTransform();
        bf::demand(world.frames()==frame,"Metal capture advanced the simulation");
        for(auto wheel:wheels){
            const auto gear=size_t(graph.model.nodes[wheel].parent);
            const auto relative=graph.nodes[gear]->object.relativeTransform();
            const auto local=bf::originalTransformPoint(bf::originalRigidInverse(root),world.modelWorld(model,wheel).columns[3].xyz);
            std::cout<<"GEAR_FRAME "<<phase<<' '<<graph.model.nodes[wheel].name<<" wheel_mesh="<<graph.model.nodes[wheel].mesh
                <<" gear_yaw="<<std::atan2(relative.columns[2].x,relative.columns[2].z)*180./M_PI
                <<" wheel_root="<<local.x<<'/'<<local.y<<'/'<<local.z<<" masked="<<(wheel==movingWheel)<<'\n';
        }
    };
    for(unsigned i=0;i<10;++i)step();
    capture("idle",false);
    bf::JeepLiveInput power;power.aircraft.throttle=1;
    for(unsigned i=0;i<205;++i)step(power);
    bf::demand(world.drivenModel()==model&&world.playerState().alive,"Gear flight interrupted");
    capture("powered",true);r->snapshotCamera.reset();
    std::cout<<"PASS native "<<(r->wakeRoster?"Co-op":"Conquest")<<" pilot, throttle and mounted gear capture "<<name<<'\n';
}
