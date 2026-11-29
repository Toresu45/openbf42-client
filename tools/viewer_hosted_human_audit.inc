// SPDX-License-Identifier: GPL-3.0-or-later
template<class Step> static void auditHostedHuman(Renderer* renderer,size_t enemyIndex,const Step& step){
    auto& roster=*renderer->wakeRoster;auto& world=*renderer->jeepWorld;
    auto& human=*renderer->physicsPreview;auto& enemy=roster.bot(enemyIndex);
    // Wake's defender starts on land. Switch the real human through a death
    // and redeployment so the sight test is independent of the invasion route.
    bf::demand(world.changeTeam(human,1),"Could not choose the attacking team");
    auto deploy=[&]{
        for(const auto& g:world.spawnMenuGroups())if(g.team==world.playerState().team&&g.active&&world.chooseSpawnGroup(g.id))break;
        for(unsigned n=0;n<180&&!world.playerState().alive;++n)step();
        bf::demand(world.playerState().alive,"Local player failed to deploy");
    };
    deploy();
    bf::demand(world.playerState().team!=enemy.player.team&&enemy.player.alive&&!enemy.soldier()->seated(),
        "Perception check needs opposing teams and a deployed defender");
    auto forward=enemy.soldier()->cameraObjectWorld().columns[2].xyz;forward.y=0;
    auto pos=enemy.soldier()->state().object.worldPosition()+simd_normalize(forward)*12.f;
    pos.y=renderer->terrain.facetedCollisionSurfaceAt(pos.x,pos.z).height+.8f;
    human.state().object.setPhysicsPosition(pos);
    const float initial=human.obstacleArmor()->hitpoints;
    auto fired=[&]{
        unsigned count=0;
        for(const auto& [slot,item]:enemy.hand.inventory->items()){
            (void)slot;count+=enemy.shotsFired(item->firearms().definition());
        }
        return count;
    };
    const auto initialShots=fired();
    bool seen=false;unsigned observed=0;
    for(unsigned n=0;n<1800&&world.playerState().alive&&enemy.player.alive;++n){
        step();
        if(!seen&&roster.botObservation(enemyIndex).seenLocalSoldier){seen=true;observed=roster.ticks();}
        if(seen&&human.obstacleArmor()->hitpoints<initial)break;
    }
    bf::demand(seen,"Allied bot never spotted local Japanese soldier");
    bf::demand(fired()>initialShots&&human.obstacleArmor()->hitpoints<initial,"Spotted local soldier took no damage from the unprompted Allied bot");
    std::cout<<"PASS live enemy saw local soldier at "<<observed<<" and hit the player at "<<roster.ticks()<<" after "<<fired()-initialShots<<" shots"<<std::endl;
    if(const char* prefix=std::getenv("OPENBF42_AUDIT_DAMAGE_CAPTURE"))
        captureDamageHud(renderer,[NSString stringWithUTF8String:prefix],"bot-bullet");
    auto* old=&human.state().object;
    if(world.playerState().alive)human.damageAt(human.obstacleArmor()->hitpoints+1,human.state().object.worldPosition());
    for(unsigned n=0;n<650&&!human.objectDestructionComplete();++n)step();
    bf::demand(!world.playerState().alive&&human.removed()&&human.objectDestructionComplete(),
        "Current human corpse did not expire before requested redeployment");
    auto victimMessage=[&]{
        bf::SpawnMenuView hud;hud.numbers=renderer->messageProfile.numericDefaults();
        hud.alive=world.playerState().alive;hud.shown=renderer->spawnMenu.visible;
        renderer->conquestMessages.bind(hud,renderer->conquestRoundText,renderer->spawnMapProfile.teams.at(2).teamFlagIcon,
            renderer->spawnMapProfile.teams.at(1).teamFlagIcon);
        const auto& text=hud.strings.at("KillMessage/KillMessage");
        if(!hud.numbers.at("KillMessage/ShowKillMessage"))return std::string{};
        const auto frame=renderer->messageProfile.paint(hud);
        bf::demand(!text.empty()&&std::any_of(frame.draws.begin(),frame.draws.end(),[&](const auto& draw){return draw.text==text;}),
            "Local death HUD did not paint the victim's message after the public feed expired");
        return text;
    };
    for(size_t remaining=renderer->conquestMessages.killMessages().size();remaining;--remaining)[renderer updateRadioMenu:6.f];
    bf::demand(renderer->conquestMessages.killMessages().empty(),"Public kill feed failed to expire");
    bf::demand(victimMessage().find(renderer->localPlayerName)!=std::string::npos,"Missing local death text");
    deploy();
    [renderer updateRadioMenu:0];
    bf::demand(victimMessage().empty(),"Local kill message survived redeployment");
    std::cout<<"PASS local victim message persists while dead and clears at deployment"<<std::endl;
    bf::demand(world.playerState().alive && &human.state().object!=old&&!roster.botObservation(enemyIndex).seenLocalSoldier,
        "Respawn inherited the old soldier's observer-side generation");
    // Fire the human's actual kit weapon near the defender. The two projectile
    // managers own distinct pools, so the bot must receive this firing event
    // from the local pool without indexing it as the bot's own shot.
    auto near=enemy.soldier()->state().object.worldPosition();near.x+=18;
    near.y=renderer->terrain.facetedCollisionSurfaceAt(near.x,near.z).height+.8f;
    human.state().object.setPhysicsPosition(near);
    auto received=roster.botObservation(enemyIndex).incomingProjectiles;
    auto before=world.weaponShots();bool heardShot=false;
    for(unsigned n=0;n<90&&world.playerState().alive&&!heardShot;++n){
        bf::JeepLiveInput in;in.fire=n>8;step(in);
        heardShot=world.weaponShots()>before&&roster.botObservation(enemyIndex).incomingProjectiles>received;
    }
    bf::demand(heardShot,"Player's live shot failed to reach the nearby enemy's incoming-fire memory");
    for(unsigned n=0;n<180;++n)step();
    std::cout<<"PASS human corpse expired, new life deployed with separate memory, human shot entered bot incoming-fire memory"<<std::endl;
}
