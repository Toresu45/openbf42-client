// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedShipRespawn(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& human=*r->physicsPreview;auto& roster=*r->wakeRoster;
    // Leave the destroyer and its departing AI launch alone.
    size_t id=0;
    while(id<world.modelCount()&&world.modelDefinition(id).name!="shokaku")++id;
    bf::demand(id<world.modelCount(),"Wake Coop is missing its authored carrier");
    const auto& ship=world.modelDefinition(id);const auto& slot=ship.spawnPlacement;
    for(size_t n=0;n<roster.botCount();++n)if(auto* o=roster.bot(n).controlledObject())
        bf::demand(&o->root()!=&roster.vehicle(id)->graph.nodes.front()->object,"Carrier fixture is occupied");
    std::vector<unsigned> spawnPoints;
    for(unsigned n=0;n<r->spawnCatalog.points.size();++n)if(r->spawnCatalog.points[n].vehicle==int(id))
        spawnPoints.push_back(n);
    bf::demand(!spawnPoints.empty()&&!ship.spawnChildren.empty(),"Carrier lacks mounted spawn or child craft fixtures");
    const auto firstTick=roster.ticks();
    auto* old=roster.vehicle(id);auto* armor=old->armorFor(0);
    bf::demand(armor&&armor->damage(armor->hitpoints+1),"Could not destroy unoccupied carrier");
    const unsigned timeout=unsigned(std::ceil(std::max(slot->definition.minDelay,slot->definition.maxDelay)*30))+5;
    std::optional<size_t> fresh;bool shipAbsent=false;
    for(unsigned n=0;n<timeout;++n){
        step();
        auto generation=world.latestVehicleForPlacement(id);
        if(generation&&*generation!=id){fresh=generation;break;}
        if(old->removed()){
            shipAbsent=true;
            bf::demand(!world.vehicleForSpawnPoint(r->spawnCatalog.points[spawnPoints.front()]),
                "Inactive carrier still published a mounted spawn");
        }
    }
    bf::demand(fresh&&shipAbsent&&roster.ticks()-firstTick>=unsigned(slot->definition.minDelay*30),
        "Carrier missed its authored respawn delay");
    auto* newHull=roster.vehicle(*fresh);
    bf::demand(newHull==&world.dynamics(*fresh)&&newHull!=old&&!newHull->destroyed(0),
        "Carrier host and client failed to share a fresh hull");
    const unsigned shipRespawnFrames=roster.ticks()-firstTick;
    const auto& declarations=world.modelDefinition(*fresh).spawnChildren;
    std::vector<std::optional<size_t>> children(declarations.size());
    // Freshly registered child spawners visit their own authored start-delay gates.
    unsigned childTimeout=5;
    for(const auto& child:declarations)childTimeout=std::max(childTimeout,
        unsigned(std::ceil(std::max(child->definition.minDelay,child->definition.maxDelay)*30))+5);
    for(unsigned n=0;n<childTimeout;++n){
        step();
        for(size_t i=*fresh+1;i<world.modelCount();++i){
            const auto& model=world.modelDefinition(i);const auto& p=model.spawnPlacement;
            if(!p||p->parent!=slot)continue;
            for(size_t k=0;k<declarations.size();++k){
                const auto& decl=*declarations[k];
                if(p->name!=decl.name||p->parentNode!=decl.parentNode||
                   simd_any(p->relative.columns[3]!=decl.relative.columns[3]))continue;
                auto name=decl.definition.templates.find(decl.team);
                bf::demand(name!=decl.definition.templates.end()&&model.name==name->second&&
                    roster.vehicle(i)==&world.dynamics(i),"Carrier child template or shared hull differs");
                if(!children[k])children[k]=i;
            }
        }
        if(std::all_of(children.begin(),children.end(),[](auto i){return i.has_value();}))break;
    }
    bf::demand(std::all_of(children.begin(),children.end(),[](auto i){return i.has_value();}),
        "Replacement carrier did not produce all authored child craft");
    std::set<size_t> childIds;
    for(size_t k=0;k<children.size();++k){
        const auto child=*children[k];const auto& decl=*declarations[k];
        bf::demand(childIds.insert(child).second,"Two carrier spawners claimed one child");
        bf::demand(!decl.holdObject||world.modelHeldBySpawner(child),"Newly spawned carrier craft lost its hold");
    }
    std::optional<int> shipGroup;
    for(auto pointId:spawnPoints){
        const auto& p=r->spawnCatalog.points[pointId];
        bf::demand(world.vehicleForSpawnPoint(p)==fresh&&
            simd_distance(world.spawnWorld(p).columns[3].xyz,newHull->graph.nodes.at(p.node)->object.worldPosition())<.001f,
            "Ship-mounted spawn did not resolve to the replacement");
        const auto& group=r->spawnCatalog.groups.at(p.group);
        if(group.team==1&&!group.disableHumans&&group.active&&std::all_of(group.points.begin(),group.points.end(),
            [&](auto n){return r->spawnCatalog.points[n].vehicle==int(id);}))shipGroup=p.group;
    }
    bf::demand(shipGroup&&world.changeTeam(human,1)&&world.chooseSpawnGroup(*shipGroup),"Cannot select replacement carrier spawn");
    for(unsigned n=0;n<150&&!world.playerState().alive;++n)step();
    bf::demand(world.playerState().alive,"Human did not redeploy on the replacement ship");
    bool atPoint=false;
    for(auto n:r->spawnCatalog.groups.at(*shipGroup).points)
        atPoint|=simd_distance(human.state().object.worldPosition(),world.spawnWorld(r->spawnCatalog.points[n]).columns[3].xyz)<5.f;
    bf::demand(atPoint,"Human deployed away from requested replacement ship");
    auto entry=bf::vehicleEntryPoint(newHull->graph,0);
    bf::demand(bool(entry)&&!world.driving(),"Replacement carrier lacks an enterable bridge fixture");
    human.state().object.setPhysicsPosition(newHull->graph.nodes[*entry]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;step(use);
    bf::demand(world.drivenModel()==fresh,"Japanese soldier could not enter replacement bridge");
    std::cout<<"PASS restored carrier "<<id<<" to "<<*fresh<<" after "<<shipRespawnFrames<<" frames, "<<children.size()
             <<" child craft, mounted deployment and bridge entry at tick "<<roster.ticks()<<std::endl;
}
