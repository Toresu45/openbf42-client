// SPDX-License-Identifier: GPL-3.0-or-later
// Fixture entry/input only; all construction, networks, AI notifications,
// physics and player-return callbacks are the actual hosted services.
#include "../src/vehicle_registered_weapons.hpp"
// Full native local Conquest fixture, entered after the frontend deployed its
// human. Only relocation to the authored entry point is artificial; creation,
// input mapping, frames and presentation remain the live client services.
static void auditLocalGuided(Renderer* r,NSString* prefix){
    bf::demand(r->jeepWorld&&r->physicsPreview,"Guided audit requires deployed human Conquest");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    const char* requested=r->wakeRoster?std::getenv("OPENBF42_AUDIT_GUIDED"):nullptr;
    const std::string mode=requested?requested:"manual";
    bf::demand(mode=="manual"||mode=="missile"||mode=="launcher"||mode=="dead","Unknown human guided return mode");
    bf::demand(world.playerState().alive&&!world.driving(),"Local guided audit requires a living on-foot player");
    [r updateSpawnMenu:0];r->spawnMenu.activate(false);
    const char* rootName=std::getenv("OPENBF42_AUDIT_GUIDED_ROOT");
    const std::string wanted=rootName?bf::canonical(rootName):"fletcher";
    size_t model=0;while(model<world.modelCount()&&(world.modelDefinition(model).name!=wanted||
        (world.modelDefinition(model).team&&int(world.modelDefinition(model).team)!=world.playerState().team)))++model;
    bf::demand(model<world.modelCount(),"Local guided audit has no friendly authored launcher");
    auto& graph=world.dynamics(model).graph;size_t station=SIZE_MAX;float authoredFireDelay=0;
    for(size_t i=0;i<graph.model.nodes.size();++i)if(graph.model.nodes[i].type=="playercontrolobject")
        bf::forEachMountedWeapon(graph,i,[&](size_t n,const auto&){auto* weapon=world.mountedFirearm(graph,n);
            if(weapon&&weapon->definition().guidedControlTarget){station=i;authoredFireDelay=weapon->definition().fireDelay;}});
    bf::demand(station!=SIZE_MAX,"Local launcher has no registered guided FireArms");
    const auto entry=bf::vehicleEntryPoint(graph,station);bf::demand(bool(entry),"Local guided launcher entry missing");
    // Relocate this life; respawn would replace the soldier ObjectNode while
    // its real kit/weapon ownership still belongs to the deployed generation.
    soldier.state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
    bool expectAlive=true;const auto hostedStart=r->wakeRoster?r->wakeRoster->ticks():0;
    auto step=[&](bf::JeepLiveInput input={}){
        soldier.setFirstPersonAnimation(!soldier.dead()&&(!world.driving()||world.firstPersonVehicleCamera()));
        world.step(soldier,input);soldier.visualUpdate(1.f/30);
        [r updateSoldierModels];[r updateRetainedSoldiers:1.f/30];[r updateConquestFlags:1.f/30];
        if(r->wakeRoster){r->wakeRoster->updateDisplayFrame(1.f/30);[r updateWakeRosterVisuals];}
        [r updateSpawnMenu:1.f/30]; // Owns this frame's single camera read with dt.
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        for(auto& draw:r->retainedSoldierDraws)draw->soldier->finishAnimationFrame();
        world.finishSoldierWeaponFrame(1.f/30);
        if(r->wakeRoster)r->wakeRoster->finishDisplayFrame(1.f/30);
        if(r->vehicleAudio)r->vehicleAudio->update(1.f/30,world,world.playerCamera(soldier));
        bf::demand(soldier.stoppedReason().empty(),soldier.stoppedReason().c_str());
        if(expectAlive)bf::demand(world.playerState().alive,"Human guided player died during fixture");
    };
    bf::JeepLiveInput input;input.use=true;step(input);
    bf::demand(world.drivenModel()==model&&world.occupiedControlNode()==station,"Local Use selected wrong launcher station");
    for(unsigned n=0;n<2;++n)step(); // Separate entry from a new fireOnce press.
    const auto shots=world.weaponShots(),before=world.modelCount();
    input={};input.fire=true;step(input);
    for(unsigned n=0;world.weaponShots()==shots&&n<=unsigned(std::ceil(authoredFireDelay*30));++n)step();
    bf::demand(world.modelCount()==before+1&&world.weaponShots()==shots+1&&world.drivenModel()==before,
        "Local primary fire did not create/control its guided PCO");
    auto& target=world.dynamics(before);auto& root=target.graph.nodes.front()->object;
    bf::demand(world.occupiedControlMap()==bf::VehicleControlMap::Air&&world.playerState().returnVehicleId!=UINT32_MAX,
        "Local guided launch lost authored Air map or return ID");
    const auto start=root.worldPosition(),forward=root.worldTransform().columns[2].xyz;
    bf::AircraftControlKeys keys;keys.arrowUp=true;keys.right=true;
    const auto sampled=bf::sampleVehicleControls(*world.occupiedControlMap(),keys,0,0,1.f/30,
        r->airViewSettings.mouseSensitivity,r->airViewSettings.invert);
    input={};input.aircraft={sampled.channels.throttle,sampled.channels.yaw,sampled.channels.pitch,sampled.channels.roll};
    for(unsigned n=0;n<20;++n)step(input);
    bf::demand(world.drivenModel()==before&&simd::length(root.worldPosition()-start)>1&&
        simd::length(root.worldTransform().columns[2].xyz-forward)>.0001f,"Local missile failed actual flight or mapped Wing steering");
    auto capture=[&](const char* label){
        if(!prefix)return;
        if(world.playerState().alive)bf::demand(!r->spawnMenu.visible,"Deployed guided audit retained the spawn chooser");
        const auto tick=world.frames();const auto camera=world.playerCamera(soldier);
        for(unsigned c=0;c<4;++c)for(unsigned row=0;row<4;++row)bf::demand(std::isfinite(camera.columns[c][row]),"Guided camera is nonfinite");
        [r snapshot:[prefix stringByAppendingFormat:@"-guided-%s.png",label] width:1920 height:1080];
        bf::demand(world.frames()==tick,"Guided screenshot advanced simulation");
    };
    capture("flight");
    const auto positions=bf::vehiclePositions(target.graph);
    if(positions.front().seatless){
        bf::demand((soldier.state().object.flags&1)!=0,"Seatless missile failed to disable associated soldier");
        world.selectCamera(bf::VehicleCameraCommand::Chase);step();capture("external");
        bf::demand(!world.firstPersonVehicleCamera()&&r->soldierBody.active,"Missile external body admission fixture did not reach third person");
        world.selectCamera(bf::VehicleCameraCommand::Cockpit);step();
    }
    const auto hud=bf::VehicleHudDefinition::fromProperties(target.graph.model.nodes.front().properties);
    bf::SpawnMenuView bindings;bf::bindVehicleHud(bindings,hud,world.weaponHudSamples(),{});
    std::cout<<"GUIDED_HUD authored_primary_bar="<<hud.primaryAmmoBar<<" bound_primary_bar="<<bindings.numbers.at("Ammo/PrimaryAmmoBar")
        <<" authored_weapon_icons="<<hud.weaponIcons<<" soldier_disabled="<<bool(soldier.state().object.flags&1)<<std::endl;
    if(mode=="manual"){
        for(unsigned n=0;n<15;++n)step();
        input={};input.use=true;step(input);
    }else if(mode=="missile")target.armorFor(0)->damage(1000);
    else{
        expectAlive=false;
        if(mode=="launcher")world.dynamics(model).armorFor(0)->damage(10000);
        else bf::demand(world.suicide(soldier),"Hosted human guided suicide rejected");
    }
    bf::demand(world.playerState().returnVehicleId==UINT32_MAX&&target.destroyed(0),"Human guided return left ID or missile Armor alive");
    if(expectAlive)bf::demand(world.drivenModel()==model&&world.occupiedControlNode()==0&&soldier.seated()&&world.playerState().alive&&
        world.vehicleCameraMode()==(mode=="missile"?bf::VehicleCameraMode::Target:bf::VehicleCameraMode::Cockpit),
        "Human guided return did not restore launcher root and correct camera");
    else bf::demand(!world.playerState().alive&&!world.driving()&&soldier.dead(),"Human guided death retained vehicle control");
    for(unsigned n=0;n<3;++n)step();
    if(r->wakeRoster)bf::demand(r->wakeRoster->ticks()>hostedStart,"Guided human test did not advance ordinary server/bot phases");
    capture("return");
    std::cout<<"PASS "<<(r->wakeRoster?"hosted human":"local client")<<" guided "<<mode<<" "<<wanted
        <<": authored entry/fire, dynamic model presentation, Air input/Wing flight, missile camera, canonical return and continued full frames"
        <<(prefix?", native screenshots":"")<<"\n";
}
template<class Step> static void auditHostedGuided(Renderer* r,const Step& step){
    auto& world=*r->jeepWorld;auto& roster=*r->wakeRoster;auto& human=*r->physicsPreview;
    if(!std::getenv("OPENBF42_AUDIT_GUIDED_BOT")){
        for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==world.playerState().team&&world.chooseSpawnGroup(group.id))break;
        for(unsigned n=0;n<900&&!world.playerState().alive;++n)step();
        const char* output=std::getenv("OPENBF42_AUDIT_GUIDED_SNAPSHOT");
        auditLocalGuided(r,output?[NSString stringWithUTF8String:output]:nil);return;
    }
    const char* rootName=std::getenv("OPENBF42_AUDIT_GUIDED_ROOT");
    const std::string wanted=rootName?bf::canonical(rootName):"fletcher";
    const char* requested=std::getenv("OPENBF42_AUDIT_GUIDED");const std::string mode=requested?requested:"missile";
    bf::demand(mode=="manual"||mode=="missile"||mode=="launcher"||mode=="dead","Unknown guided audit return mode");
    size_t model=0;while(model<world.modelCount()&&world.modelDefinition(model).name!=wanted)++model;
    bf::demand(model<world.modelCount(),"Guided audit launcher absent from actual map");
    auto& body=world.dynamics(model);auto& graph=body.graph;
    size_t station=SIZE_MAX,gun=SIZE_MAX;
    for(size_t i=0;i<graph.model.nodes.size();++i)if(graph.model.nodes[i].type=="playercontrolobject")
        bf::forEachMountedWeapon(graph,i,[&](size_t n,const auto&){
            auto* weapon=world.mountedFirearm(graph,n);
            if(weapon&&weapon->definition().guidedControlTarget){station=i;gun=n;}
        });
    bf::demand(station!=SIZE_MAX,"Authored launcher lacks registered guided FireArms");
    const auto entry=bf::vehicleEntryPoint(graph,station);bf::demand(bool(entry),"Guided launcher lacks original entrypoint");
    for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==world.playerState().team&&world.chooseSpawnGroup(group.id))break;
    r->spawnMenu.visible=false;
    size_t slot=SIZE_MAX;
    for(unsigned n=0;n<900&&slot==SIZE_MAX;++n){
        step();
        for(size_t i=0;i<roster.botCount();++i){auto& owner=roster.bot(i);
            if(owner.player.alive&&owner.soldier()&&!owner.soldier()->seated()&&owner.player.team==int(graph.model.team)){slot=i;break;}
        }
    }
    bf::demand(slot!=SIZE_MAX,"No living matching-team hosted player for guided entry");
    auto& owner=roster.bot(slot);owner.soldier()->state().object.setPhysicsPosition(graph.nodes[*entry]->object.worldPosition());
    bf::demand(roster.auditBotVehicleEntry(slot,model,station),"Canonical hosted guided launcher entry failed");
    auto* gunState=world.mountedFirearm(graph,gun);const auto& definition=gunState->definition();
    const size_t before=world.modelCount();const auto shots=owner.shotsFired(definition);
    const auto oldInput=owner.aiInput;owner.aiInput.enabled|=uint64_t(1)<<8;owner.aiInput.values[8]=1;
    const auto positions=bf::vehiclePositions(graph);const auto position=std::find_if(positions.begin(),positions.end(),[&](const auto& p){return p.owner==station;});
    bf::demand(position!=positions.end(),"Guided launcher camera owner missing");
    world.inputIndependentVehicleWeapons(owner,graph,station,graph.nodes[position->camera]->object.worldTransform(),{});
    owner.aiInput=oldInput;
    bf::demand(world.modelCount()==before+1&&owner.shotsFired(definition)==shots+1,"Hosted FireArms failed dynamic PCO construction");
    auto& missile=world.dynamics(before);auto& missileRoot=missile.graph.nodes.front()->object;
    bf::demand(owner.controlledObject()==&missileRoot&&owner.player.returnVehicleId!=UINT32_MAX&&owner.player.alive,
        "Hosted fake transfer lost controlled pointer/return ID/alive state");
    const auto ids=world.weaponProjectiles().objectRegistry();
    bf::demand(ids&&ids->registeredObject(owner.player.returnVehicleId)==&graph.nodes.front()->object,"Hosted return ID is not canonical shared ObjectManager root");
    const float forwardMod=missile.graph.model.nodes.front().scalar("setforwardmod");
    bf::demand(std::fabs(simd::length(missile.body.linear.velocity)-forwardMod)<.001f,"Hosted ForwardMod did not precede first physics phase");
    const auto start=missileRoot.worldPosition();
    for(unsigned n=0;n<3;++n)step();
    bf::demand(owner.controlledObject()==&missileRoot&&simd::length(missileRoot.worldPosition()-start)>0,"Hosted missile did not survive ordinary controlled/world phases");
    if(mode=="manual")world.hostedGuidedExit(owner,false);
    else if(mode=="launcher")body.armorFor(0)->damage(10000);
    else if(mode=="dead"){world.hostedGuidedKill(owner);if(!owner.soldier()->dead())owner.soldier()->damage(owner.soldier()->obstacleArmor()->hitpoints);}
    else missile.armorFor(0)->damage(1000);
    bf::demand(owner.player.returnVehicleId==UINT32_MAX&&missile.destroyed(0),"Hosted return did not clear ID/destroy-on-exit missile");
    if(mode=="launcher"||mode=="dead")bf::demand(!owner.player.alive&&owner.controlledObject()!=&missileRoot&&owner.controlledObject()!=&graph.nodes.front()->object,"Hosted dead return retained vehicle control");
    else bf::demand(owner.player.alive&&owner.controlledObject()==&graph.nodes.front()->object&&owner.soldier()->seated(),"Hosted live return lost actual launcher root/associated soldier");
    for(unsigned n=0;n<3;++n)step();
    (void)human;
    std::cout<<"PASS hosted guided "<<mode<<": authored "<<wanted<<" launch, shared identity, fake transfer, ForwardMod, controlled/world flight, canonical return and continued frame\n";
}
