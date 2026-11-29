// SPDX-License-Identifier: GPL-3.0-or-later
static void auditRadio(Renderer* r,NSString* prefix) {
    [r togglePhysicsPreview];bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native radio setup failed");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    bf::V3 inland={r->extent*.65f,0,r->extent*.59f};inland.y=r->terrain.facetedCollisionSurfaceAt(inland.x,inland.z).height+1;
    auto pose=soldier.state().object.worldTransform();pose.columns[3].xyz=inland;soldier.respawn(pose,{0,0,0});[r configureSoldierSounds];
    TerrainView* view=[[TerrainView alloc] initWithFrame:NSMakeRect(0,0,1280,900)];view.renderer=r;
    const unsigned short codes[]={122,120,99,118,96,97,98,100};
    auto event=[&](unsigned key,bool down) {
        auto e=[NSEvent keyEventWithType:down?NSEventTypeKeyDown:NSEventTypeKeyUp location:NSZeroPoint
            modifierFlags:NSEventModifierFlagFunction timestamp:0 windowNumber:0 context:nil
            characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:codes[key-1]];
        if(down)[view keyDown:e];else [view keyUp:e];
    };
    auto tick=[&]{
        [r updateRadioMenu:1.f/30];
        soldier.setFirstPersonAnimation(false);
        world.update(1.0/30,soldier,[&](bool){[r sampleRadioInput];return bf::JeepLiveInput{};});
        [r updateSoldierModels];world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
        [r updateSpawnMenu:1.f/30];
        if(r->vehicleAudio){r->vehicleAudio->moveSounds(r->soldierSoundOwner,soldier.state().object.worldPosition());
            r->vehicleAudio->update(1.f/30,world,world.playerCamera(soldier));}
        r->radioControls.updateMessageTime(1.f/30);
        if(!r->previewProblem.empty()||!soldier.stoppedReason().empty()||soldier.dead())
            throw std::runtime_error("Native radio world stopped: "+r->previewProblem+" "+soldier.stoppedReason()+" dead="+std::to_string(soldier.dead())+" frame="+std::to_string(world.frames()));
    };
    auto press=[&](unsigned key){event(key,true);for(unsigned i=0;i<3;++i)tick();event(key,false);for(unsigned i=0;i<3;++i)tick();};
    for(unsigned n=0;n<45;++n)tick();
    const int base=r->landAnimations.definitions.find("HandSign_Freeze");size_t gestures=0;
    for(const auto& choice:std::vector<std::array<unsigned,3>>{{5,5,31},{5,6,32},{6,1,36},{6,4,39},{6,5,40},{7,2,44},{7,6,48}}) {
        press(choice[0]);bf::demand(r->radioControls.category==int(choice[0]),"Native function key did not open radio category");
        if(!gestures){const auto center=soldier.state().object.worldPosition()+bf::V3{0,1,0};
            r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{3,1,3},center));
            [r snapshot:[prefix stringByAppendingString:@"-menu.png"] width:1280 height:900];r->snapshotCamera.reset();}
        press(choice[1]);auto descriptor=bf::soldierRadioAnimation("UsEnglish",choice[2]);
        bf::demand(descriptor&&soldier.overlayAnimation()&&soldier.overlayAnimation()->current==base+descriptor->handSign,
            "Native radio key delivery failed original hand-sign selection");
        bf::demand(r->radioControls.currentMessage==choice[2]&&r->radioControls.category==0,"Native radio local translation/menu return changed");
        for(unsigned i=0;i<150;++i)tick();++gestures;
    }
    bf::demand(r->audioProblem.empty()&&r->radioPerformances.size()==2,"Native radio voice did not retain both authored team languages");
    press(8);bf::demand(r->radioControls.category==8,"Native radio icon bar did not hide");
    auto hidden=r->radioMenuProfile.paint([r radioMenuView]);bf::demand(hidden.draws.empty(),"Hidden original radio menu still paints");
    press(8);bf::demand(r->radioControls.category==0,"Native radio icon bar did not return");
    std::cout<<"PASS native_radio Cocoa_F1_F8=1 local_gestures="<<gestures<<" original_menu=1 authored_voice_languages=2 persistent_visibility=1\n";
}
