// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedVehicleRequest(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    size_t friendly=0;while(friendly<roster.botCount()&&roster.bot(friendly).player.team!=world.playerState().team)++friendly;
    bf::demand(friendly<roster.botCount(),"Vehicle request audit has no friendly bot");
    auto& bot=roster.bot(friendly);
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!="aa_allies")++model;
    bf::demand(model<world.modelCount(),"Vehicle request audit requires an actual stock AA station");
    auto& body=world.dynamics(model);auto& graph=body.graph;auto& station=graph.nodes.front()->object;
    const auto door=bf::vehicleEntryPoint(graph,0);bf::demand(bool(door),"AA has no original door");
    if(bot.soldier()->seated()){
        bf::demand(roster.auditBotVehicleExit(friendly),"Friendly bot could not leave its prior vehicle");
        for(unsigned n=0;n<31;++n)step();
    }
    bot.soldier()->state().object.setPhysicsPosition(station.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(friendly,model),"Friendly AA entry failed");
    bf::demand(bot.controlledObject()==&station,"Fixture did not establish a real bot occupant");
    const int botId=bot.player.id;const auto generation=bot.soldier()->worldGridObjectId();
    auto saved=world.hostedVehicleRequest;unsigned requests=0;bool requestedWhileOccupied=false,changed=false;
    world.hostedVehicleRequest=[&](auto& requester,auto& occupant){
        if(occupant.player.id==botId){++requests;requestedWhileOccupied|=occupant.controlledObject()==&station&&!world.driving();}
        saved(requester,occupant);
    };
    bf::JeepLiveInput use;use.use=true;unsigned ticks=0;
    try{
        for(;ticks<600&&!world.driving()&&bot.player.alive;++ticks){
            human.state().object.setPhysicsPosition(graph.nodes[*door]->object.worldPosition());
            step(use);changed|=roster.botObservation(friendly).changingEquipment;
        }
    }catch(...){world.hostedVehicleRequest=std::move(saved);throw;}
    world.hostedVehicleRequest=std::move(saved);
    std::cout<<"Human requested friendly AA "<<requests<<" times, Change plan "<<changed<<", entry after "<<ticks<<" updates"<<std::endl;
    bf::demand(requests&&requestedWhileOccupied&&world.drivenModel()==model&&bot.player.alive&&
        bot.controlledObject()!=&station&&bot.soldier()->worldGridObjectId()==generation,
        "Friendly bot did not yield through original Change and permit ordinary human entry");
    for(unsigned i=0;i<60;++i)step();
    bf::demand(world.drivenModel()==model&&bot.player.alive,"Yielded station or living bot was lost after transfer");
    std::cout<<"PASS actual human Use, friendly AI vehicle request, scheduled Change/exit, same living bot, human seat ownership and60 continued updates"<<std::endl;
}
