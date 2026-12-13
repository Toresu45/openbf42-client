// SPDX-License-Identifier: GPL-3.0-or-later
// A real hostile bot observes and attacks the human's exposed AA crew through
// its ordinary sense, weapon selection, aim, projectile and damage paths.
template<class Step> static void auditHostedMountedTarget(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    size_t enemy=0;while(enemy<roster.botCount()&&roster.bot(enemy).player.team==world.playerState().team)++enemy;
    bf::demand(enemy<roster.botCount(),"Mounted target audit requires a hostile bot");
    auto& bot=roster.bot(enemy);
    if(bot.soldier()->seated()){
        bf::demand(roster.auditBotVehicleExit(enemy),"Mounted target audit could not release prior vehicle");
        for(unsigned n=0;n<31;++n)step();
    }
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!="aa_allies")++model;
    bf::demand(model<world.modelCount(),"Mounted target audit has no Allied AA");
    auto& body=world.dynamics(model);auto& graph=body.graph;
    const auto door=bf::vehicleEntryPoint(graph,0);bf::demand(bool(door),"AA lacks original entry");
    human.state().object.setPhysicsPosition(graph.nodes[*door]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;step(use);
    bf::demand(world.drivenModel()==model&&human.seated(),"Human AA entry failed");
    // Keep the static emplacement at its authored location. Arrange only the
    // shooter's initial pose, with a clear eye-to-crew line and ordinary root
    // height above terrain. Static AI records do not follow fixture teleports.
    const auto target=human.state().object.worldPosition();
    bf::VehicleStaticContacts fixtureScenery(r->scene,r->terrain.worldSize);
    bf::V3 position{};float best=1e30f;
    for(float distance:{4.f,6.f,8.f,12.f,18.f,24.f})for(unsigned angle=0;angle<16;++angle){
        const float radians=angle*2.f*3.14159265358979323846f/16.f;
        auto p=target+bf::V3{std::sin(radians)*distance,0,std::cos(radians)*distance};
        if(p.x<target.x+2.f)continue;
        p.y=r->terrain.facetedCollisionSurfaceAt(p.x,p.z).height+1.f;
        if(p.y<=r->terrain.waterLevel+1.2f)continue;
        const auto eye=p+bf::V3{0,.6f,0},head=target+bf::V3{0,.5f,0};
        bool blocked=fixtureScenery.intersectsLine(eye,head);
        for(unsigned n=1;n<20&&!blocked;++n){auto sample=eye+(head-eye)*(float(n)/20.f);
            blocked=sample.y<=r->terrain.facetedCollisionSurfaceAt(sample.x,sample.z).height+.1f;}
        if(blocked)continue;
        const float score=std::abs(eye.y-head.y)+.01f*distance;
        if(score<best){best=score;position=p;}
    }
    bf::demand(best<1e30f,"Mounted target audit found no clear authored AA approach");
    const auto direction=target-position;
    const float heading=std::atan2(direction.x,direction.z)*180.f/3.14159265358979323846f+3.f*bot.soldier()->look().yaw;
    bot.soldier()->relocateLiving(bf::transform(position,bf::V3{heading,0,0}));
    bot.soldier()->inheritVehicleExitVelocity({0,0,0});
    auto shots=[&]{unsigned count=0;for(const auto& [slot,item]:bot.hand.inventory->items())if(item)count+=bot.shotsFired(item->firearms().definition());return count;};
    const auto before=shots();const float hp=human.obstacleArmor()->hitpoints;
    unsigned firing=0,ticks=0;bool seen=false,seenStation=false;std::map<int,unsigned> plans;
    std::cout<<"Mounted target fixture bot "<<position.x<<","<<position.y<<","<<position.z<<", AA "<<target.x<<","<<target.y<<","<<target.z<<", crew "<<human.state().object.worldPosition().x<<","<<human.state().object.worldPosition().y<<","<<human.state().object.worldPosition().z<<std::endl;
    for(;ticks<1800&&bot.player.alive&&world.playerState().alive&&human.obstacleArmor()->hitpoints>=hp;++ticks){
        bot.soldier()->state().object.setPhysicsPosition(position);bot.soldier()->inheritVehicleExitVelocity({0,0,0});
        step();const auto observation=roster.botObservation(enemy);seen|=observation.seenLocalSoldier;seenStation|=observation.seenLocalControlled;firing+=observation.planBehavior==3;++plans[observation.planBehavior];
        if(bot.soldier()->seated())break;
    }
    for(auto [plan,count]:plans)std::cout<<"plan "<<plan<<" ticks "<<count<<"; ";
    std::cout<<"Human AA target: station seen "<<seenStation<<", crew seen "<<seen<<", Fire updates "<<firing<<", shots "<<shots()-before<<", HP "<<hp<<" -> "<<human.obstacleArmor()->hitpoints<<", ticks "<<ticks<<std::endl;
    bf::demand(seen&&shots()>before&&human.obstacleArmor()->hitpoints<hp,"Bot did not aim, fire and damage the human's exposed AA crew");
    for(unsigned n=0;n<30;++n)step();
    std::cout<<"PASS original bot sight, weapon choice, aim, live projectile hits and human damage while occupying AA, then 30 continued updates"<<std::endl;
}
