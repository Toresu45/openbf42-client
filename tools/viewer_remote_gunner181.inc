// SPDX-License-Identifier: GPL-3.0-or-later
if(const auto* channel=std::getenv("OPENBF42_REMOTE_FIRE_COMMANDS")){
    auto request=[&](const std::string& message){
        std::ofstream out(channel,std::ios::app);out<<message<<'\n';out.close();
        bf::demand(!out.fail(),"Could not send local peer fixture command");
    };
    auto* observer=world->localPlayer();auto* localNode=observer->controlState().controlled;
    const auto pos=localNode->worldPosition()+bf::V3{6,0,8};
    std::ostringstream spawn;spawn<<"spawn "<<pos.x<<' '<<pos.y<<' '<<pos.z;request(spawn.str());
    bf::demand(waitFor([&]{auto* p=world->player(39);return p&&p->alive()&&p->controlState().controlled&&world->soldierLife(*p->controlState().controlled);}),
        "Independent peer soldier did not deploy");
    auto* peer=world->player(39);auto* peerSoldier=peer->controlState().controlled;
    bf::ObjectNode* bar=nullptr;
    bf::demand(waitFor([&]{
        for(auto* weapon:world->soldierLife(*peerSoldier)->weapons){
            if(weapon&&bf::canonical(world->simpleOwner(*weapon)->definition()->name)=="bar1918")bar=weapon;
        }
        return bar&&world->simpleOwner(*bar)->firearm()->enabled;
    }),"Peer's assault kit did not equip its BAR");
    const auto rounds=[&](bf::ObjectNode& weapon){
        auto* gun=world->simpleOwner(weapon)->firearm();
        return gun->predicted?gun->predicted->firearms().fireSerial():gun->mountedPrediction?gun->mountedPrediction->fireSerial():0u;
    };
    const auto recording=[&](bf::ObjectNode& gun){
        for(const auto& voice:renderer->remoteSounds->audibleSources(gun,0)){
            if((voice.patch==0||voice.patch==5)&&voice.cursor>0&&(voice.left>0||voice.right>0))return voice.recording;
        }
        return std::string{};
    };
    auto release=[&]{
        request("release");
        bf::demand(waitFor([&]{const auto state=peer->replicatedState();return !state.primaryFireHeld&&!state.alternateFireHeld;}),"Peer trigger release did not arrive");
    };
    request("primary");
    std::string barAudio;
    const bool audibleBar=waitFor([&]{
        if(barAudio.empty())barAudio=recording(*bar);
        return rounds(*bar)>=2&&!barAudio.empty();
    });
    if(!audibleBar)std::cerr<<"Peer BAR diagnostic: held="<<peer->replicatedState().primaryFireHeld
        <<" rounds="<<rounds(*bar)<<" enabled="<<world->simpleOwner(*bar)->firearm()->enabled<<" audio="<<barAudio<<std::endl;
    bf::demand(audibleBar,"Observer did not hear the peer's BAR burst");
    release();const auto burst=rounds(*bar);
    for(int i=0;i<15;++i)advance();
    bf::demand(burst==rounds(*bar),"Peer BAR continued firing after release");
    const auto& announced=world->network().objects();
    const auto tank=std::find_if(announced.begin(),announced.end(),[&](const auto& entry){
        auto* part=world->simpleOwner(*entry.second);return part&&!entry.second->parent&&bf::canonical(part->definition()->name)=="sherman";
    });
    bf::demand(tank!=announced.end(),"Wake peer has no announced Sherman");
    const bf::trackfixture::AudioMotion nearby{pos+bf::V3{3,2,0},bf::V3{0,0,0}};
    const auto payload=bf::trackfixture::driverPayload(*world,tank->first,2048,2048,nullptr,0,{},&nearby);
    std::ostringstream activate;activate<<"active "<<tank->first<<' '<<payload.bitCount<<' '<<std::hex<<std::setfill('0');
    for(const auto byte:payload.bytes)activate<<std::setw(2)<<unsigned(byte);
    request(activate.str());request("station "+std::to_string(tank->first));
    bf::demand(waitFor([&]{return peer->controlState().controlled==tank->second;}),"Peer did not enter the replicated Sherman");
    auto& weapons=world->simpleOwner(*tank->second)->pco()->weapons;
    const auto activeGun=[&](int input)->bf::ObjectNode*{
        for(auto* n:weapons){auto* gun=world->simpleOwner(*n)->firearm();if(gun&&gun->source.inputFire==input)return n;}
        return nullptr;
    };
    auto* cannon=activeGun(8);auto* mg=activeGun(23);
    bf::demand(cannon&&mg,"Received Sherman lacks its two authored trigger bindings");
    const auto shell=bf::canonical(world->simpleOwner(*cannon)->firearm()->source.fire.projectile);
    request("primary");std::string shellAudio;size_t shellPixels=0;
    bf::demand(waitFor([&]{
        if(shellAudio.empty())shellAudio=recording(*cannon);
        if(!shellPixels)for(const auto& shot:renderer->remoteProjectiles->visuals()){
            if(bf::canonical(shot.projectile)!=shell)continue;
            const auto position=shot.world.columns[3].xyz;
            const auto previous=renderer->snapshotCamera;
            renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(position+bf::V3{1,.4f,.3f},position));
            auto picture=[&](NSString* suffix){
                auto path=[output.stringByDeletingPathExtension stringByAppendingString:suffix];
                [renderer snapshot:path width:960 height:640 worldOnly:YES];
                return [NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:path]];
            };
            auto visible=picture(@"-peer-shell.png");
            auto projectiles=std::move(renderer->remoteProjectiles);
            auto hidden=picture(@"-peer-shell-control.png");
            renderer->remoteProjectiles=std::move(projectiles);renderer->snapshotCamera=previous;
            bf::demand(visible&&hidden&&visible.bitsPerPixel==32&&hidden.bitsPerPixel==32&&
                visible.pixelsWide==960&&hidden.pixelsWide==960&&visible.pixelsHigh==640&&hidden.pixelsHigh==640,
                "Observer shell readback is unavailable");
            for(int y=230;y<410;++y)for(int x=390;x<570;++x){
                const auto* a=visible.bitmapData+y*visible.bytesPerRow+4*x;
                const auto* b=hidden.bitmapData+y*hidden.bytesPerRow+4*x;
                if(std::abs(int(a[0])-b[0])+std::abs(int(a[1])-b[1])+std::abs(int(a[2])-b[2])>12)++shellPixels;
            }
            break;
        }
        return rounds(*cannon)&&shellPixels>0&&!shellAudio.empty();
    }),"Peer tank shell did not reach both the projectile renderer and the observer's audio output");
    release();request("alternate");std::string coaxAudio;
    bf::demand(waitFor([&]{if(coaxAudio.empty())coaxAudio=recording(*mg);return rounds(*mg)>=2&&!coaxAudio.empty();}),
        "Peer tank alternate trigger did not play the coaxial machine gun");
    request("disable");bf::demand(waitFor([&]{return (tank->second->flags&1)!=0;}),"Remote tank ghost did not deactivate");
    const auto last=rounds(*mg);for(int i=0;i<15;++i)advance();
    bf::demand(rounds(*mg)==last&&observer->controlState().controlled==localNode,"Inactive peer gun fired or local control changed");
    release();
    std::cout<<"Observer heard remote BAR, Sherman cannon and coaxial MG through AudioQueue: "<<barAudio<<", "<<shellAudio<<", "<<coaxAudio
        <<". Received "<<burst<<" BAR shots and "<<shell<<" changed "<<shellPixels<<" Metal pixels; release and ghost deactivation stopped firing."<<std::endl;
}
