// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedPilot(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;
    size_t slot=0;while(slot<roster.botCount()&&roster.bot(slot).player.team!=2)++slot;
    bf::demand(slot<roster.botCount(),"Pilot audit needs an Allied bot");
    auto& player=roster.bot(slot);
    size_t id=0;while(id<world.modelCount()&&world.modelDefinition(id).name!="corsair")++id;
    bf::demand(id<world.modelCount(),"Wake has no Corsair");
    auto& plane=world.dynamics(id);auto& graph=plane.graph;
    auto& root=graph.nodes.front()->object;
    auto* actor=player.soldier();bf::demand(actor&&player.player.alive,"Missing pilot");
    bool organic=true;
    if(player.controlledObject()!=&root){
        auto entry=bf::vehicleEntryPoint(graph,0);bf::demand(bool(entry)&&!actor->seated(),"Missing available aircraft entry");
        auto stage=[&]{actor->state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());};
        stage();
        for(unsigned t=0;t<90&&!actor->seated()&&player.player.alive;++t)step();
        if(player.controlledObject()!=&root){
            bf::demand(!actor->seated()&&player.player.alive,"Pilot selected other equipment");
            stage();organic=false;bf::demand(roster.auditBotVehicleEntry(slot,id),"Hosted pilot failed normal entry");
        }
    }
    auto origin=root.worldPosition();float maxTravel=0,maxHeight=0;bool movement=false;int last=-1;
    for(unsigned t=0;t<900&&player.player.alive&&player.controlledObject()==&root;++t){
        step();const auto observation=roster.botObservation(slot);
        const auto delta=root.worldPosition()-origin;
        maxTravel=std::max(maxTravel,float(std::hypot(delta.x,delta.z)));
        maxHeight=std::max(maxHeight,float(delta.y));
        movement|=observation.planBehavior==1&&player.aiInput.get(3)>.5f;
        if(last!=observation.planBehavior){last=observation.planBehavior;
            std::cout<<"Hosted pilot plan "<<last<<" at update "<<roster.ticks()<<std::endl;}
        if(maxHeight>60&&movement)break;
    }
    std::cout<<"Hosted Wake Corsair "<<(organic?"chosen by Change":"staged seat via server entry")
        <<", pilot alive "<<player.player.alive<<", MoveTo throttle "<<movement<<", horizontal travel "<<maxTravel<<" m, height gain "<<maxHeight<<" m"<<std::endl;
    bf::demand(movement&&maxTravel>10&&maxHeight>15,"Pilot did not fly a hosted strategic order");
}
