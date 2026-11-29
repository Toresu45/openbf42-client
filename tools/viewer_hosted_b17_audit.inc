// SPDX-License-Identifier: GPL-3.0-or-later
// Test-only fixture: original aircraft trigger/projectile, live hosted victims,
// authoritative damage/score/messages, and the real Metal HUD text path.
static void auditHostedB17Bombing(Renderer* r,NSString* prefix){
    bf::demand(r->wakeRoster&&r->jeepWorld&&r->physicsPreview,"B-17 audit requires a hosted map");
    auto& world=*r->jeepWorld;auto& bots=*r->wakeRoster;auto& human=*r->physicsPreview;
    auto hex=[](const std::string& s){std::string result;constexpr char digits[]="0123456789abcdef";
        for(unsigned char c:s){if(!result.empty())result+=' ';result+=digits[c>>4];result+=digits[c&15];}return result;};
    auto step=[&](bf::JeepLiveInput input={}){
        world.step(human,input);bots.updateDisplayFrame(1.f/30);bots.finishDisplayFrame(1.f/30);
        world.finishCameraFrame(1.f/30);human.finishAnimationFrame();world.finishSoldierWeaponFrame(1.f/30);
        [r updateSpawnMenu:1.f/30];
    };
    size_t aircraft=0;while(aircraft<world.modelCount()&&world.modelDefinition(aircraft).name!="b17")++aircraft;
    bf::demand(aircraft<world.modelCount(),"Selected map has no authored B-17");
    auto& plane=world.dynamics(aircraft);auto& root=plane.graph.nodes.front()->object;
    auto door=bf::vehicleEntryPoint(plane.graph,0);bf::demand(bool(door),"B-17 has no authored entrance");
    bool selected=false;
    for(const auto& group:world.spawnMenuGroups())if(group.active&&group.team==world.playerState().team){selected=world.chooseSpawnGroup(group.id);if(selected)break;}
    bf::demand(selected,"No friendly human deployment group");r->spawnMenu.visible=false;
    // Use the level's configured opening respawn wave. The retail defaults
    // can place the first human well after the old five-second fixture.
    for(unsigned i=0;i<3900&&!world.playerState().alive;++i)step();
    bf::demand(world.playerState().alive,"B-17 pilot did not deploy");
    human.state().object.setPhysicsPosition(plane.graph.nodes[*door]->object.worldPosition());
    bf::JeepLiveInput use;use.use=true;step(use);
    bf::demand(world.drivenModel()==aircraft,"Human did not enter the B-17 through its original door");
    // Isolate a short bombing encounter over original open terrain. This is
    // fixture placement, not a new flight or explosion implementation.
    auto airborne=root.worldPosition()+bf::V3{0,45,0};
    auto holdPlane=[&]{plane.body.linear.position=airborne;plane.body.linear.velocity={0,0,0};root.setPhysicsPosition(airborne);};
    holdPlane();
    for(unsigned i=0;i<120;++i){holdPlane();step();}
    std::vector<size_t> victims;
    for(size_t i=0;i<bots.botCount();++i){
        const auto& name=bots.botName(i);const bool extended=std::any_of(name.begin(),name.end(),[](unsigned char c){return c>=128;});
        if(extended)std::cout<<"Hosted bot name bytes "<<bots.bot(i).player.id<<": "<<hex(name)<<std::endl;
        auto& bot=bots.bot(i);
        if(extended&&bot.player.team!=world.playerState().team&&bot.player.alive&&bot.soldier())victims.push_back(i);
    }
    bf::demand(!victims.empty(),"Roster has no living non-ASCII enemy name for the B-17 regression");
    victims.resize(1);
    for(size_t i=0;i<bots.botCount()&&victims.size()<3;++i){
        auto& b=bots.bot(i);if(b.player.team!=world.playerState().team&&b.player.alive&&b.soldier()&&!b.soldier()->seated()&&i!=victims.front())victims.push_back(i);
    }
    for(auto i:victims)if(bots.bot(i).soldier()->seated())bf::demand(bots.auditBotVehicleExit(i),"Bomb victim could not leave original station");
    const auto initial= r->personalScores.player(world.playerState().id)->current;
    const auto priorMessages=r->conquestMessages.killMessages().size();
    auto& projectiles=world.weaponProjectiles();auto saved=projectiles.aiFired;
    std::vector<uint64_t> bombs;std::optional<bf::V3> bombOrigin;bool hitIndication=false;
    projectiles.aiFired=[&](const auto& p){
        if(saved)saved(p);
        if(p.firingPlayer!=world.playerState().id||!p.firingWeapon||p.firingWeapon->name!="b17bombrack")return;
        bf::demand(p.definition&&p.definition->name=="heavybomberbomb","B-17 trigger produced an unexpected projectile");
        bf::demand(p.damageTemplate==plane.graph.model.nodes.front().authoredName&&
            p.damageSource(world.frames()/30.).weaponTemplate==plane.graph.model.nodes.front().authoredName,
            "Actual mounted bomb retained part name instead of parent vehicle kill source");
        bombs.push_back(p.identity);bombOrigin=p.object->worldPosition();
        std::cout<<"Actual B-17 altFire: "<<p.firingWeapon->authoredName<<" -> "<<p.definition->name
            <<" at "<<bombOrigin->x<<","<<bombOrigin->y<<","<<bombOrigin->z<<" owned by "<<*p.firingPlayer<<std::endl;
    };
    auto holdVictims=[&]{if(!bombOrigin)return;for(size_t j=0;j<victims.size();++j){
        auto& bot=bots.bot(victims[j]);if(!bot.player.alive)continue;
        auto p=*bombOrigin;p.x+=2.f+float(j)*1.5f;p.y=r->terrain.facetedCollisionSurfaceAt(p.x,p.z).height+1.f;
        bot.soldier()->state().object.setPhysicsPosition(p);bot.soldier()->inheritVehicleExitVelocity({0,0,0});
    }};
    bf::JeepLiveInput drop;drop.altFire=true;holdPlane();step(drop);
    bf::demand(!bombs.empty(),"Original B-17 alternate-fire input did not release bombs");
    bool dead=false;
    for(unsigned i=0;i<300&&!dead;++i){
        holdPlane();holdVictims();step();hitIndication|=world.localHitIndicationTime>0;
        dead=!bots.bot(victims.front()).player.alive;
    }
    projectiles.aiFired=std::move(saved);
    unsigned deaths=0;for(auto i:victims){deaths+=!bots.bot(i).player.alive;
        std::cout<<"Bomb victim "<<bots.bot(i).player.id<<" name bytes "<<hex(bots.botName(i))<<" alive "<<bots.bot(i).player.alive<<std::endl;}
    const auto& after=r->personalScores.player(world.playerState().id)->current;
    std::cout<<"B-17 bombs "<<bombs.size()<<", staged enemy deaths "<<deaths<<", pilot score "<<initial.total<<" -> "<<after.total<<", hit indication "<<hitIndication<<std::endl;
    for(size_t i=priorMessages;i<r->conquestMessages.killMessages().size();++i)
        std::cout<<"B-17 kill-feed bytes: "<<hex(r->conquestMessages.killMessages()[i].text)<<std::endl;
    bf::demand(dead&&deaths&&after.count[bf::PlayerScoreTotals::Kills]>=initial.count[bf::PlayerScoreTotals::Kills]+int(deaths),
        "Original heavy bomber blast did not kill and credit its staged bots");
    [r snapshot:[prefix stringByAppendingString:@"-kill-feed.png"] width:1280 height:720];
    r->scoreboardHeld=true;[r snapshot:[prefix stringByAppendingString:@"-scoreboard.png"] width:1280 height:720];r->scoreboardHeld=false;
    for(unsigned i=0;i<90;++i){holdPlane();step();}
    bf::demand(r->previewProblem.empty()&&human.stoppedReason().empty(),"B-17 bombing stopped the hosted round");
    std::cout<<"PASS actual El Alamein B-17 bomb input, live bot blast deaths, score, kill-feed and full scoreboard Metal rendering, then 90 continued server updates"<<std::endl;
}
