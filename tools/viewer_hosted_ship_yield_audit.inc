// SPDX-License-Identifier: GPL-3.0-or-later
// Fixture positions isolate a real human request; all selection, AI decisions,
// strategic spawn choice, server transfer and subsequent entry run normally.
template<class Step> static void auditHostedShipYield(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    size_t friendly=0;while(friendly<roster.botCount()&&roster.bot(friendly).player.team!=world.playerState().team)++friendly;
    bf::demand(friendly<roster.botCount(),"Ship yield requires a friendly bot");
    auto& bot=roster.bot(friendly);
    size_t model=0;while(model<world.modelCount()&&(world.modelDefinition(model).name!="hatsuzuki"||int(world.modelDefinition(model).team)!=world.playerState().team))++model;
    bf::demand(model<world.modelCount(),"Ship yield requires the stock team-owned destroyer");
    auto& graph=world.dynamics(model).graph;
    const auto positions=bf::vehiclePositions(graph);
    const auto station=std::find_if(positions.begin(),positions.end(),[&](const auto& p){return graph.model.nodes.at(p.owner).name=="hatsuzukirearpco";});
    bf::demand(station!=positions.end(),"Ship yield requires the authored rear cannon");
    auto& pco=graph.nodes[station->owner]->object;
    const auto door=bf::vehicleEntryPoint(graph,station->owner);bf::demand(bool(door),"Ship cannon has no authored door");
    if(bot.soldier()->seated()){
        bf::demand(roster.auditBotVehicleExit(friendly),"Ship yield could not release the prior vehicle");
        for(unsigned i=0;i<31;++i)step();
    }
    bot.soldier()->state().object.setPhysicsPosition(pco.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(friendly,model,station->owner),"Ship driver entry failed");
    auto* const soldier=bot.soldier();const auto generation=soldier->worldGridObjectId();
    const auto* const kit=bot.hand.inventory->kit();const auto requestedKit=bot.requestedKit;
    const auto before=r->personalScores.player(bot.player.id)->current;
    unsigned requests=0;auto request=world.hostedVehicleRequest;
    world.hostedVehicleRequest=[&](auto& requester,auto& occupant){if(&occupant==&bot)++requests;request(requester,occupant);};
    bf::JeepLiveInput use;use.use=true;unsigned ticks=0;bool transferred=false;
    const bool directTransfer=std::getenv("OPENBF42_AUDIT_SHIP_STRATEGIC_TRANSFER")!=nullptr;
    try{
        if(directTransfer){
            roster.auditBotStrategicTransfer(friendly);
            // The original weighted group can select another marker on this
            // same ship. A >50m test would reject a valid living relocation.
            transferred=bot.controlledObject()!=&pco&&!bot.aiLifecycle.inTransition&&bot.player.alive;
            std::cout<<"Strategic transfer distance from former PCO "<<simd::distance(soldier->state().object.worldPosition(),pco.worldPosition())<<std::endl;
        }
        for(;ticks<600&&!world.driving()&&bot.player.alive;++ticks){
            human.state().object.setPhysicsPosition(graph.nodes[*door]->object.worldPosition());
            step(use);
            if(simd::distance(soldier->state().object.worldPosition(),pco.worldPosition())>50.f)transferred=true;
        }
    }catch(...){world.hostedVehicleRequest=std::move(request);throw;}
    world.hostedVehicleRequest=std::move(request);
    std::cout<<"Ship request count "<<requests<<", entry after "<<ticks<<" updates, strategic transfer "<<transferred<<std::endl;
    bf::demand((directTransfer||requests)&&transferred&&world.drivenModel()==model&&bot.player.alive&&!bot.aiLifecycle.inTransition&&
        bot.soldier()==soldier&&soldier->worldGridObjectId()==generation&&bot.hand.inventory->kit()==kit&&bot.requestedKit==requestedKit,
        "Ship yield did not transfer the same living soldier and kit through strategic spawn selection");
    const auto after=r->personalScores.player(bot.player.id)->current;
    bf::demand(after.total==before.total&&after.count==before.count,"Ship yield generated a false kill/death score");
    for(unsigned i=0;i<90;++i)step();
    bf::demand(world.drivenModel()==model&&bot.player.alive&&bot.soldier()==soldier&&!bot.aiLifecycle.inTransition,
        "Ship or surviving bot lost control after the strategic transfer");
    std::cout<<(directTransfer?"PASS explicit strategic server command (not human E decision), SAI group selection, exit(false), same living soldier/kit/score, human ship-gun entry and 90 subsequent updates":"PASS human E request, original ship Change/SAI group selection, exit(false), living soldier relocation, preserved kit/score, human ship-gun control and 90 subsequent server updates")<<std::endl;
}
