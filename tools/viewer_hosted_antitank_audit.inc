// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedAntiTank(Renderer* r,size_t botIndex,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& gunner=roster.bot(botIndex);
    auto& human=*r->physicsPreview;
    const bool captured=std::getenv("OPENBF42_AUDIT_CAPTURED_VEHICLE")!=nullptr;
    const int enemyTeam=3-gunner.player.team;
    const std::string tankName=gunner.player.team==2?"sherman":"chi-ha";
    size_t tank=0;while(tank<world.modelCount()&&world.modelDefinition(tank).name!=tankName)++tank;
    if(captured&&tank==world.modelCount()){
        // Co-op Wake starts its land flags Allied. Exercise the original
        // ObjectSpawner alternative/factory, rather than injecting a tank.
        size_t original=0;
        for(;original<world.modelCount();++original){
            const auto& p=world.modelDefinition(original).spawnPlacement;if(!p)continue;
            const auto i=p->definition.templates.find(gunner.player.team);
            if(p->groupId>=0&&i!=p->definition.templates.end()&&i->second==tankName)break;
        }
        bf::demand(original<world.modelCount(),"No authored spawner alternative for captured tank fixture");
        const auto placement=world.modelDefinition(original).spawnPlacement;
        world.setVehicleSpawnerGroup(placement->groupId,gunner.player.team,true);
        auto* armor=world.dynamics(original).armorFor(0);
        bf::demand(armor&&armor->damage(armor->hitpoints+1),"Could not retire original tank for authored alternative");
        const unsigned timeout=unsigned(std::ceil(std::max(placement->definition.minDelay,placement->definition.maxDelay)*30))+120;
        std::optional<size_t> replacement;
        for(unsigned n=0;n<timeout;++n){
            step();auto latest=world.latestVehicleForPlacement(original);
            if(latest&&*latest!=original){replacement=latest;break;}
        }
        bf::demand(replacement&&world.modelDefinition(*replacement).name==tankName,
            "Original spawner failed to create its authored captured-tank alternative");
        tank=*replacement;
        std::cout<<"Captured-vehicle fixture spawned original "<<tankName<<" alternative through live ObjectSpawner"<<std::endl;
    }
    bf::demand(tank<world.modelCount(),"Missing stock tank for actual team fixture");
    auto& body=world.dynamics(tank);const auto hatch=bf::vehicleEntryPoint(body.graph,0);
    bf::demand(bool(hatch),"Tank lacks its authored entry");
    if(captured&&std::getenv("OPENBF42_AUDIT_CAPTURED_DRIVER")){
        bf::demand(gunner.player.alive&&gunner.soldier(),"Captured driver fixture needs a living bot");
        if(gunner.soldier()->seated())bf::demand(roster.auditBotVehicleExit(botIndex),"Bot could not leave its initial vehicle");
        for(unsigned n=0;n<31;++n)step();
        auto& root=body.graph.nodes.front()->object;
        gunner.soldier()->state().object.setPhysicsPosition(root.worldPosition());
        bf::demand(roster.auditBotVehicleEntry(botIndex,tank)&&gunner.controlledObject()==&root,
            "Bot failed the original driver transfer into the spawner's captured alternative");
        step();
        bf::demand(gunner.soldier()->seated()&&gunner.controlledObject()==&root,"Bot lost the replacement driver's control on update");
        std::cout<<"PASS staged bot driver entered the post-capture "<<tankName<<" at model "<<tank<<" through server transfer"<<std::endl;
        return;
    }
    auto changeTeam=[&](int team){
        if(world.playerState().team!=team)bf::demand(world.changeTeam(human,team),"Anti-tank audit could not select team");
        for(const auto& g:world.spawnMenuGroups())if(g.team==team&&g.active&&world.chooseSpawnGroup(g.id))break;
        for(unsigned n=0;n<240&&!world.playerState().alive;++n)step();
        bf::demand(world.playerState().alive,"Anti-tank human failed to deploy");
    };
    auto enterTank=[&]{
        human.state().object.setPhysicsPosition(body.graph.nodes[*hatch]->object.worldPosition());
        bf::JeepLiveInput use;use.use=true;step(use);
        bf::demand(world.drivenModel()==tank,"Tank fixture entry failed");
        // Chi-Ha's authored driver and MG doors overlap. E can legitimately
        // choose the MG; use the ordinary number-key action for this driver test.
        bf::JeepLiveInput driver;driver.seat=1;step(driver);
        bf::demand(world.occupiedControlNode()==0&&world.playerControlledObject(world.playerState().id)==&body.graph.nodes.front()->object,
            "Tank fixture failed to select the original driver station");
    };
    if(captured){
        changeTeam(gunner.player.team);enterTank();
        bf::JeepLiveInput use;use.use=true;
        for(unsigned n=0;n<31;++n)step();
        step(use);bf::demand(!world.driving(),"Original-team tank exit failed");step();
        std::cout<<"Captured-vehicle fixture established prior team "<<gunner.player.team<<" through ordinary entry/exit of "<<tankName<<std::endl;
    }
    changeTeam(enemyTeam);
    bf::demand(world.playerState().alive&&gunner.player.alive,"Anti-tank audit needs living players");
    if(gunner.soldier()->seated()){
        bf::demand(roster.auditBotVehicleExit(botIndex),"Anti-tank audit could not exit initial vehicle");
        for(unsigned n=0;n<31;++n)step();
    }
    const auto* rocket=gunner.hand.inventory->items().at(3).get();
    const auto& weapon=rocket->firearms().definition();
    bf::demand(weapon.name==(gunner.player.team==2?"bazooka":"panzershreck"),"Original spawn did not equip its authored anti-tank weapon");
    enterTank();
    // Axis may have deployed aboard a ship; isolate combat on dry land by
    // searching around the real tank placement, never changing AI navigation.
    const auto start=captured?body.graph.nodes.front()->object.worldPosition():gunner.soldier()->state().object.worldPosition();
    auto forward=gunner.soldier()->cameraWorld().columns[2].xyz;forward.y=0;forward=simd_normalize(forward);
    bf::V3 position{},target{};float clearance=-1;
    for(float dx:{-60.f,-40.f,40.f,60.f})for(float dz:{-40.f,0.f,40.f}){
        auto p=start+bf::V3{dx,0,dz};auto t=p+forward*28.f;
        p.y=r->terrain.facetedCollisionSurfaceAt(p.x,p.z).height+.8f;
        t.y=r->terrain.facetedCollisionSurfaceAt(t.x,t.z).height+.8f;
        if(p.y<r->terrain.waterLevel+1.f||t.y<r->terrain.waterLevel+1.f)continue;
        float nearest=1000;
        for(size_t i=0;i<world.modelCount();++i)if(i!=tank)
            nearest=std::min(nearest,simd::length(world.dynamics(i).graph.nodes.front()->object.worldPosition()-p));
        if(nearest>clearance){clearance=nearest;position=p;target=t;}
    }
    bf::demand(clearance>0,"No dry close anti-tank engagement fixture");
    gunner.soldier()->state().object.setPhysicsPosition(position);gunner.soldier()->inheritVehicleExitVelocity({0,0,0});
    std::cout<<"Anti-tank staging land "<<position.x<<","<<position.y<<","<<position.z
        <<", tank "<<target.x<<","<<target.y<<","<<target.z<<", nearest other vehicle "<<clearance<<std::endl;
    body.graph.nodes.front()->object.setPhysicsPosition(target);body.body.linear.position=target;
    const auto before=gunner.shotsFired(weapon);const auto hp=body.armorFor(0)->hitpoints;
    unsigned firePlans=0,triggers=0;std::map<int,unsigned> plans;bool seen=false,selected=false;
    for(unsigned n=0;n<1800&&gunner.player.alive&&world.playerState().alive&&(gunner.shotsFired(weapon)==before||body.armorFor(0)->hitpoints>=hp);++n){
        if(gunner.soldier()->seated())break;
        gunner.soldier()->state().object.setPhysicsPosition(position);gunner.soldier()->inheritVehicleExitVelocity({0,0,0});
        step();const auto obs=roster.botObservation(botIndex);
        ++plans[obs.planBehavior];seen|=obs.seenLocalControlled;firePlans+=obs.planBehavior==3;triggers+=gunner.aiInput.test(8);
        selected|=gunner.hand.inventory->selectedIndex()==3;
    }
    for(auto [id,n]:plans)std::cout<<"plan "<<id<<" ticks "<<n<<"; ";
    std::cout<<"seated "<<gunner.soldier()->seated()<<", kit "<<gunner.hand.inventory->kit()->name<<"\n";
    std::cout<<"Anti-tank AI saw "<<seen<<", Fire updates "<<firePlans<<", triggers "<<triggers
        <<", selected rocket "<<selected<<", shots "<<gunner.shotsFired(weapon)-before
        <<", "<<tankName<<" HP "<<hp<<" -> "<<body.armorFor(0)->hitpoints<<std::endl;
    bf::demand(seen&&selected&&gunner.shotsFired(weapon)>before&&body.armorFor(0)->hitpoints<hp,
        "Actual anti-tank soldier failed to select, aim and damage the hostile tank");
    std::cout<<(captured?"PASS captured formerly friendly tank: actual hostile classification, original anti-tank target/weapon choice, aim and live rocket damage":"PASS authored anti-tank kit, original target/weapon choice, aim and actual rocket damage to occupied tank")<<std::endl;
}
