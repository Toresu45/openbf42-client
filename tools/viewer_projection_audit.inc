// SPDX-License-Identifier: GPL-3.0-or-later
// Original settings and actual equipped-item zoom through the native viewer.
static void auditWorldProjection(Renderer* r,NSString* prefix) {
    r->kitInteraction.selectedKit=0;[r togglePhysicsPreview];
    bf::demand(r->physicsPreview&&r->jeepWorld&&r->previewProblem.empty(),"Projection fixture setup failed");
    auto& w=*r->jeepWorld;auto& s=*r->physicsPreview;
    auto pose=s.state().object.worldTransform();bf::V3 position={r->extent*.65f,0,r->extent*.59f};
    position.y=r->terrain.facetedCollisionSurfaceAt(position.x,position.z).height+1;pose.columns[3].xyz=position;
    // Move the already-deployed life, preserving its bound kit and weapon.
    const auto* generation=&s.state().object;s.relocateLiving(pose);s.inheritVehicleExitVelocity({0,0,0});
    bf::demand(&s.state().object==generation,"Projection fixture replaced its deployed soldier generation");
    auto tick=[&](bf::JeepLiveInput input={}) {
        w.step(s,input);s.visualUpdate(1.f/30);[r updateSoldierModels];
        [r updateSpawnMenu:1.f/30];[r updateRadioMenu:1.f/30];
        w.finishCameraFrame(1.f/30);s.finishAnimationFrame();[r finishSoldierModelFrame];w.finishSoldierWeaponFrame(1.f/30);
        if(auto* selector=w.soldierWeaponSelection())selector->update(1.f/30);
        bf::demand(!s.dead()&&s.stoppedReason().empty(),"Projection fixture soldier died or stopped");
    };
    auto settle=[&]{for(unsigned n=0;n<40;++n)tick();};
    auto fov=[&]{return w.soldierZoomView()->fieldOfView;};
    auto path=[&](const char* suffix){return [prefix stringByAppendingFormat:@"-%s.png",suffix];};
    settle();
    bf::demand(r->startupWorldFieldOfView==r->vehicleViewSettings.fieldOfView&&fov()==r->startupWorldFieldOfView&&fov()==1,"Soldier ignored executed original startup FOV");
    bf::demand(r->soldierModels.at(w.playerState().team).model->definition.firstPersonFov==.47f,"World FOV overwrote original hands FOV");
    [r snapshot:path("foot-4x3") width:1440 height:1080];[r snapshot:path("foot-wide") width:1920 height:1080];
    bf::demand(cockpitCenterDifference(path("foot-4x3"),path("foot-wide"))<1440*1080/100,"Widescreen changed centered world/hand proportions");
    bf::JeepLiveInput select;select.seat=2;tick(select);settle();
    bf::demand(w.soldierInventory()->selectedIndex()==2,"Actual pistol selection failed");
    const float target=w.soldierInventory()->selectedItem()->definition().zoom.fieldOfView;
    bf::demand(target==.7f&&target<fov(),"Original pistol aim does not narrow world FOV");
    [r snapshot:path("pistol") width:1920 height:1080];
    bf::JeepLiveInput aim;aim.altFire=true;tick(aim);settle();
    bf::demand(fov()==target,"Actual pistol zoom missed authored target");[r snapshot:path("pistol-aim") width:1920 height:1080];
    tick(aim);settle();bf::demand(fov()==r->startupWorldFieldOfView,"Pistol unzoom did not restore original startup FOV");
    select.seat=3;tick(select);settle();tick(aim);settle();
    bf::demand(fov()==.1f&&[r scopeHud].scopeIndex==1,"Original sniper target/scope changed");
    [r snapshot:path("sniper") width:1920 height:1080];tick(aim);settle();
    bf::demand(fov()==r->startupWorldFieldOfView&&r->audioProblem.empty()&&r->particleProblem.empty(),"Projection check did not restore or broke presentation");
    std::cout<<"PASS native_projection startup_world_fov="<<fov()<<" hands_fov=0.47 centered_widescreen_proportions=1 actual_pistol_zoom=0.7 sniper_zoom=0.1 restore=1\n";
}
