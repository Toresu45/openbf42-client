// SPDX-License-Identifier: GPL-3.0-or-later
// Fixture placement only. The registered bot retains its original strategic
// orders, decisions, path generator and AIPlayer input queue throughout driving.
static void auditHostedCar(Renderer* r){
    bf::demand(r->wakeRoster&&r->jeepWorld,"Car audit requires an actual hosted map");
    auto& bots=*r->wakeRoster;auto& world=*r->jeepWorld;auto& human=*r->physicsPreview;
    const char* requested=std::getenv("OPENBF42_AUDIT_CAR");const std::string name=requested?bf::canonical(requested):"willy";
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!=name)++model;
    bf::demand(model<world.modelCount(),"Requested original car missing on this map");
    auto& body=world.dynamics(model);auto& graph=body.graph;auto& root=graph.nodes[0]->object;
    bf::demand(bf::WillyGroundPhysics::hasCarEngine(world.modelDefinition(model)),"Audit target is not an authored Car engine");
    const auto entry=bf::vehicleEntryPoint(graph,0);bf::demand(bool(entry),"Authored car lacks a driver entry");
    auto step=[&]{
        world.step(human,{});bots.updateDisplayFrame(1.f/30);bots.finishDisplayFrame(1.f/30);
        world.finishCameraFrame(1.f/30);human.finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
    };
    for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==world.playerState().team&&world.chooseSpawnGroup(group.id))break;
    r->spawnMenu.visible=false;
    for(unsigned n=0;n<150&&!world.playerState().alive;++n)step();
    bf::demand(world.playerState().alive,"Car audit observer failed to deploy");
    auto observe=[&]{
        auto at=root.worldPosition()+bf::V3{10,0,10};at.y=r->terrain.facetedCollisionSurfaceAt(at.x,at.z).height+1;
        human.state().object.setPhysicsPosition(at);
    };
    observe();
    if(std::getenv("OPENBF42_AUDIT_CAR_NATURAL")){
        struct Trip {size_t model;bf::V3 start;bool throttle=false,movement=false;};
        std::map<size_t,Trip> trips;
        for(unsigned n=0;n<7200&&world.conquestState()->playing();++n){
            step();
            for(size_t i=0;i<bots.botCount();++i){auto& b=bots.bot(i);
                if(!b.player.alive||!b.soldier()||!b.soldier()->seated())continue;
                for(size_t car=0;car<world.modelCount();++car){
                    if(world.modelDefinition(car).name!=name)continue;
                    auto& object=world.dynamics(car).graph.nodes[0]->object;
                    if(b.controlledObject()!=&object)continue;
                    auto [entry,newTrip]=trips.try_emplace(i,Trip{car,object.worldPosition()});
                    if(newTrip)std::cout<<"Natural "<<name<<" driver bot "<<i<<" on "<<r->terrain.name<<" at tick "<<bots.ticks()<<std::endl;
                    auto& trip=entry->second;if(trip.model!=car)trip={car,object.worldPosition()};
                    auto at=object.worldPosition()+bf::V3{10,0,10};at.y=r->terrain.facetedCollisionSurfaceAt(at.x,at.z).height+1;
                    human.state().object.setPhysicsPosition(at);
                    const auto observation=bots.botObservation(i);
                    trip.movement|=observation.planBehavior==1||observation.changingEquipment;
                    trip.throttle|=std::fabs(b.aiInput.get(3))>.1f;
                    const auto delta=object.worldPosition()-trip.start;const float distance=std::hypot(float(delta.x),float(delta.z));
                    if(trip.movement&&trip.throttle&&distance>5){
                        std::cout<<"PASS natural hosted "<<r->terrain.name<<" "<<name<<" autonomous selection, boarding, original Full throttle and "<<distance<<" m travel at tick "<<bots.ticks()<<std::endl;return;
                    }
                }
            }
        }
        throw std::runtime_error("Natural hosted car observation ended without a complete Full driving trip; observed drivers="+std::to_string(trips.size()));
    }
    size_t slot=SIZE_MAX;
    for(unsigned n=0;n<800&&slot==SIZE_MAX;++n){
        step();
        for(size_t i=0;i<bots.botCount();++i){auto& b=bots.bot(i);
            if(b.player.alive&&b.soldier()&&!b.soldier()->seated()&&b.player.team==int(world.modelDefinition(model).team)){slot=i;break;}}
    }
    bf::demand(slot!=SIZE_MAX,"No deployed friendly infantry for car entry");
    auto& bot=bots.bot(slot);
    bot.soldier()->state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
    unsigned choiceTicks=0;
    for(;choiceTicks<120&&bot.player.alive&&!bot.soldier()->seated();++choiceTicks){observe();step();}
    const bool chose=bot.controlledObject()==&root;
    if(!chose){
        if(bot.soldier()->seated())bf::demand(bots.auditBotVehicleExit(slot),"Could not leave differently selected equipment");
        bot.soldier()->state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
        bf::demand(bots.auditBotVehicleEntry(slot,model),"Original server entry still rejects Car's AI providers");
    }
    const auto start=root.worldPosition();bool movement=false,throttle=false;float travelled=0;
    for(unsigned n=0;n<1800&&bot.player.alive&&bot.controlledObject()==&root;++n){
        const auto before=root.worldPosition();observe();step();
        const auto observation=bots.botObservation(slot);
        movement|=observation.planBehavior==1||observation.changingEquipment;
        throttle|=std::fabs(bot.aiInput.get(3))>.1f;
        const auto delta=root.worldPosition()-before;travelled+=std::hypot(float(delta.x),float(delta.z));
        const auto net=root.worldPosition()-start;const float distance=std::hypot(float(net.x),float(net.z));
        if(movement&&throttle&&distance>5){
            std::cout<<"PASS hosted "<<r->terrain.name<<" "<<name<<" "<<(chose?"autonomous Change entry":"staged normal server entry")
                <<", actual MoveTo/Change input throttle, "<<distance<<" m net travel in "<<n+1<<" updates"<<std::endl;return;
        }
    }
    throw std::runtime_error("Hosted car audit incomplete: chosen="+std::to_string(chose)+" movement="+std::to_string(movement)+
        " throttle="+std::to_string(throttle)+" travel="+std::to_string(travelled)+" seated="+std::to_string(bot.controlledObject()==&root));
}
