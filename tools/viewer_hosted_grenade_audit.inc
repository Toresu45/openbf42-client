// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedGrenade(Renderer* r,size_t botIndex,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& bot=roster.bot(botIndex);
    auto& human=*r->physicsPreview;
    bf::demand(world.changeTeam(human,1),"Grenade encounter requires opposing human team");
    for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==1&&world.chooseSpawnGroup(group.id))break;
    for(unsigned n=0;n<240&&!world.playerState().alive;++n)step();
    bf::demand(world.playerState().alive&&bot.player.alive,"Grenade encounter needs living players");
    if(bot.soldier()->seated()){
        bf::demand(roster.auditBotVehicleExit(botIndex),"Grenade encounter could not leave initial vehicle");
        for(unsigned n=0;n<31;++n)step();
    }
    size_t tank=0;while(tank<world.modelCount()&&world.modelDefinition(tank).name!="sherman")++tank;
    bf::demand(tank<world.modelCount(),"Grenade encounter lacks stock Sherman");
    auto& body=world.dynamics(tank);const auto hatch=bf::vehicleEntryPoint(body.graph,0);
    bf::demand(bool(hatch),"Grenade encounter tank lacks entry point");
    human.state().object.setPhysicsPosition(body.graph.nodes[*hatch]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;step(use);
    bf::demand(world.drivenModel()==tank,"Grenade encounter human failed to enter tank");
    auto& items=bot.hand.inventory->items();
    auto* grenade=items.at(4).get();const auto definition=grenade->firearms().definition();
    bf::demand(grenade->firearms().totalAmmo()>0,"Authored kit has no grenades");
    // Exhaust ordinary ammunition using its actual finite-magazine lifecycle.
    // Discard these preparation shots before the encounter. AI input, weapon
    // selection, aim, throwing and live projectiles are untouched below.
    for(auto& [slot,item]:items)if(slot!=4&&item->firearms().totalAmmo()>0){
        auto& gun=item->firearms();bf::VehicleWeaponFireContext preparation;
        preparation.inputIndex=1;preparation.cameraObjectWorld=bot.soldier()->cameraWorld();
        preparation.realizeProjectiles=[](const std::vector<bf::VehicleWeaponShot>&){};
        for(unsigned n=0;n<30000&&gun.totalAmmo()>0;++n){
            gun.update(1.f/30,30);
            if(gun.ammo()==0)gun.reload();
            gun.trigger(true,*preparation.cameraObjectWorld,{0,0,0},bf::Player::gravity,30,&preparation);
        }
        gun.trigger(false,*preparation.cameraObjectWorld,{0,0,0},bf::Player::gravity,30,&preparation);
        bf::demand(gun.totalAmmo()==0,"Could not exhaust the ordinary fixture weapon");
    }
    const auto start=bot.soldier()->state().object.worldPosition();
    auto forward=bot.soldier()->cameraWorld().columns[2].xyz;forward.y=0;forward=simd_normalize(forward);
    bf::V3 position{},target{};float clearance=-1;
    for(float dx:{-80.f,-60.f,-40.f,40.f,60.f,80.f})for(float dz:{-60.f,-30.f,0.f,30.f,60.f}){
        auto p=start+bf::V3{dx,0,dz};auto t=p+forward*9.f;
        p.y=r->terrain.facetedCollisionSurfaceAt(p.x,p.z).height+.05f;
        t.y=r->terrain.facetedCollisionSurfaceAt(t.x,t.z).height+.05f;
        if(p.y<r->terrain.waterLevel+1||t.y<r->terrain.waterLevel+1)continue;
        float nearest=1000;
        for(size_t i=0;i<world.modelCount();++i)if(i!=tank)
            nearest=std::min(nearest,simd_length(world.dynamics(i).graph.nodes.front()->object.worldPosition()-p));
        if(nearest>clearance){clearance=nearest;position=p;target=t;}
    }
    bf::demand(clearance>0,"No dry grenade encounter placement");
    bot.soldier()->state().object.setPhysicsPosition(position);bot.soldier()->inheritVehicleExitVelocity({0,0,0});
    body.graph.nodes.front()->object.setPhysicsPosition(target);body.body.linear.position=target;
    const auto shots=bot.shotsFired(definition);
    const auto explosions=world.vehicleExplosions();
    const auto ammunition=grenade->firearms().totalAmmo();auto remaining=ammunition;
    bool seen=false,selected=false;unsigned fire=0;std::map<int,unsigned> plans;
    for(unsigned n=0;n<2400&&bot.player.alive&&world.playerState().alive;++n){
        if(bot.soldier()->seated())break;
        bot.soldier()->state().object.setPhysicsPosition(position);bot.soldier()->inheritVehicleExitVelocity({0,0,0});
        step();const auto observation=roster.botObservation(botIndex);++plans[observation.planBehavior];
        if(bot.player.alive)remaining=grenade->firearms().totalAmmo();
        seen|=observation.seenLocalControlled;selected|=bot.hand.inventory->selectedIndex()==4;
        fire+=observation.planBehavior==3;
        if(bot.shotsFired(definition)>shots&&remaining<ammunition&&world.vehicleExplosions()>explosions)break;
    }
    for(auto [plan,count]:plans)std::cout<<"plan "<<plan<<" ticks "<<count<<"; ";
    std::cout<<"\nGrenade AI saw "<<seen<<", selected "<<selected<<", Fire updates "<<fire
        <<", throws "<<bot.shotsFired(definition)-shots<<", ammunition "<<ammunition<<" -> "<<remaining
        <<", explosions "<<world.vehicleExplosions()-explosions<<std::endl;
    bf::demand(seen&&selected&&bot.shotsFired(definition)>shots&&remaining<ammunition&&
        world.vehicleExplosions()>explosions,"Autonomous grenade choice, delayed throw and actual explosion did not complete");
    std::cout<<"PASS actual infantry AI selected and threw an authored grenade at an occupied hostile tank through input, normal weapon update and live explosion"<<std::endl;
}
