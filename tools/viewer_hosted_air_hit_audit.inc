// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step,class Capture> static void auditHostedAirHits(Renderer* r,size_t axis,const Step& step,const Capture& capture,const char* targetName="m3a1"){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    auto& pilot=world.localPlayerOwner();auto& defender=roster.bot(axis);
    auto find=[&](const char* name){
        size_t i=0;while(i<world.modelCount()&&world.modelDefinition(i).name!=name)++i;
        bf::demand(i<world.modelCount(),"Missing original Wake vehicle for damage audit");return i;};
    const auto aircraft=find("corsair"),apc=find(targetName);
    auto& plane=world.dynamics(aircraft);auto& target=world.dynamics(apc);
    const auto planeDoor=bf::vehicleEntryPoint(plane.graph,0),apcDoor=bf::vehicleEntryPoint(target.graph,0);
    bf::demand(planeDoor&&apcDoor,"Missing hostile crew or entrance");
    if(defender.soldier()->seated()){
        for(unsigned i=0;i<120&&defender.player.alive&&defender.soldier()->seated();++i){
            if(roster.auditBotVehicleExit(axis))break;
            step();
        }
        bf::demand(defender.player.alive&&!defender.soldier()->seated(),"Could not exit prematch station");
        for(unsigned i=0;i<31;++i)step();
    }
    defender.soldier()->state().object.setPhysicsPosition(target.graph.nodes.front()->object.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(axis,apc),"Could not seat target through the server");
    if(world.drivenModel()!=aircraft){
        human.state().object.setPhysicsPosition(plane.graph.nodes[*planeDoor]->object.worldPosition());
        bf::JeepLiveInput use;use.use=true;step(use);
    }
    bf::demand(world.drivenModel()==aircraft,"Could not enter the aircraft through its actual entrance");
    auto* armor=target.armorFor(0);bf::demand(armor&&armor->hitpoints>1,"APC is unavailable");
    const auto hp=armor->hitpoints;
    const bool friendly=defender.player.team==pilot.player.team;
    const auto counter=friendly?bf::PlayerScoreTotals::TeamKills:bf::PlayerScoreTotals::Kills;
    const int weight=friendly?r->personalScores.weights.teamKill:r->personalScores.weights.kill;
    const auto before=r->personalScores.player(pilot.player.id)->current;
    const auto initialDeaths=r->personalScores.player(defender.player.id)->current.count[bf::PlayerScoreTotals::Deaths];
    auto& projectiles=world.weaponProjectiles();auto saved=projectiles.aiFired;
    const bool burn=std::getenv("OPENBF42_AUDIT_DELAYED_VEHICLE_CREDIT")!=nullptr;
    const auto messageStart=r->conquestMessages.killMessages().size();
    unsigned shots=0;bool hit=false;
    projectiles.aiFired=[&](const auto& p){
        if(saved)saved(p);
        if(p.firingPlayer!=pilot.player.id||!p.firingWeapon)return;
        if(++shots!=1)return;
        // Stage the occupied target on the *actual* gun line. The aircraft
        // trigger, ballistics, collision dispatch and damage remain live.
        const auto muzzle=p.object->worldTransform();
        auto position=muzzle.columns[3].xyz+muzzle.columns[2].xyz*18.f;
        position.y-=1.f;
        if(std::string(targetName)=="m3a1"){
            target.graph.nodes.front()->object.setPhysicsPosition(position);target.body.linear.position=position;
        }else{
            const auto move=target.graph.nodes.front()->object.worldPosition()-position;
            plane.body.linear.position+=move;plane.graph.nodes.front()->object.setPhysicsPosition(plane.body.linear.position);
        }
    };
    bf::JeepLiveInput fire;fire.fire=true;
    for(unsigned i=0;i<150&&defender.player.alive&&pilot.player.alive;++i){
        step(hit&&burn?bf::JeepLiveInput{}:fire);
        if(!hit&&armor->hitpoints<hp&&world.localHitIndicationTime>0){
            hit=true;capture(@"-cockpit-hit.png");
            // Exercise the lethal continuation of the same gun without requiring
            // this stationary fixture to wait out a complete vehicle magazine.
            armor->setHitpoints(.01f);
            if(burn){
                bf::demand(armor->critical&&armor->parameters.hpLostWhileCriticalDamage>0&&
                    armor->lastHitPlayer==pilot.player.id&&armor->lastHitWeaponKnown,
                    "The first real aircraft hit did not arm the original critical-damage continuation");
                // Advance just the damaged Armor's one-second periodic update
                // before any other in-flight round can reach this staged target.
                target.updateArmorNode(0,1.f);
                bf::demand(armor->destroyed,"Critical Armor tick did not destroy its occupied host");
            }
        }
    }
    projectiles.aiFired=std::move(saved);
    const auto& after=r->personalScores.player(pilot.player.id)->current;
    std::cout<<"Wake Corsair rounds "<<shots<<", "<<targetName<<" HP "<<hp<<" -> "<<armor->hitpoints<<", acknowledged "<<hit
        <<", gunner score "<<before.total<<" -> "<<after.total<<", defender alive "<<defender.player.alive<<std::endl;
    bf::demand(shots&&hit&&!defender.player.alive&&after.total==before.total+weight&&
        after.count[counter]==before.count[counter]+1&&
        r->personalScores.player(defender.player.id)->current.count[bf::PlayerScoreTotals::Deaths]==initialDeaths+1,
        "Aircraft hits did not acknowledge occupied armor and credit its killed occupant exactly once");
    if(burn){
        bf::demand(r->conquestMessages.killMessages().size()>messageStart,"Delayed vehicle kill omitted the kill feed");
        std::cout<<"PASS retained aircraft hit credited the later critical-damage tick to the pilot and produced a kill message\n";
    }
    for(unsigned i=0;i<5;++i)step();
    std::cout<<"PASS hosted human Corsair gun hit indicator, "<<targetName<<" destruction, "<<(friendly?"teamkill":"kill")<<" score, one bot death and continued updates"<<std::endl;
}
