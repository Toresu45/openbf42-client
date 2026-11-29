// SPDX-License-Identifier: GPL-3.0-or-later
// Native renderer fixture. Only the soldier/camera are relocated; the shot,
// contact, material lookup, effect construction and clocks use the live world.
// Include after viewer_round_artillery_audit.inc (pixel comparison helper).
static void auditSandbagPresentation(Renderer* r,NSString* prefix) {
    const std::string grainMesh="standardmesh/richo_sandcorn_m1.sm";
    auto path=[&](const char* name){return [prefix stringByAppendingFormat:@"-%s.png",name];};
    r->deploymentTeam=2;r->kitInteraction.selectedKit=4;[r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Sandbag native setup failed");
    bf::demand(r->particles&&r->particleMeshBatches.count(grainMesh)&&!r->particleMeshBatches.at(grainMesh).empty(),"Original sandgrain mesh was not imported by the viewer");
    bf::demand(r->particleDestAlphaPipeline&&r->particleInverseDestAlphaPipeline,"Original destination-alpha renderer pipeline missing");
    auto& w=*r->jeepWorld;auto& s=*r->physicsPreview;
    struct Target {bf::V3 center,normal,feet;float area;size_t instance;};
    std::vector<Target> targets;
    // Select from the installed placed collision data, not a substituted box
    // or manually emitted effect. Material107 is the original sandbag cell.
    for(const auto& collider:r->scene.colliders)for(const auto& t:collider.triangles) {
        if(t.material!=107)continue;
        auto normal=simd::cross(t.b-t.a,t.c-t.a);const float area=simd::length(normal);
        if(area<.15f)continue;normal/=area;if(std::abs(normal.y)>.2f)continue;
        const bf::V3 center=(t.a+t.b+t.c)/3.f;
        auto feet=center+normal*3.f;const auto floor=r->terrain.facetedCollisionSurfaceAt(feet.x,feet.z).height;
        if(floor<=r->terrain.waterLevel+.5f||center.y<floor+.2f||center.y>floor+2.5f)continue;
        feet.y=floor+.15f;if(!r->scene.canOccupy(feet,.35f,1.8f))continue;
        targets.push_back({center,normal,feet,area,collider.sceneInstance});
    }
    std::stable_sort(targets.begin(),targets.end(),[](const auto& a,const auto& b){return a.area>b.area;});
    bf::demand(!targets.empty(),"No approachable authored material107 collision face");
    auto tick=[&](bf::JeepLiveInput input={}) {
        w.update(1.0/30,s,[&](bool){return input;});[r updateSoldierModels];
        w.finishCameraFrame(1.f/30);s.finishAnimationFrame();[r finishSoldierModelFrame];
        w.finishSoldierWeaponFrame(1.f/30);
        if(auto* selection=w.soldierWeaponSelection())selection->update(1.f/30);
        if(r->vehicleAudio)r->vehicleAudio->update(1.f/30,w,w.playerCamera(s));
        bf::demand(r->particles&&r->particleProblem.empty(),("Sandbag particle callback failed: "+r->particleProblem).c_str());
        // This is the normal rendered-frame boundary, separate from repeated
        // zero-time snapshots below. It consumes each pending atlas/rotation step.
        r->particles->sprites(r->snapshotCamera.value_or(w.playerCamera(s)));
        bf::demand(!s.dead()&&s.stoppedReason().empty(),"Sandbag native fixture soldier died or stopped");
    };
    auto present=w.weaponEvent;std::optional<bf::VehicleWeaponEvent> hit;
    size_t muzzles=0,otherHits=0;
    w.weaponEvent=[&](const bf::VehicleWeaponEvent& event){
        if(event.kind==bf::VehicleWeaponEvent::Kind::Muzzle)++muzzles;
        if(event.kind==bf::VehicleWeaponEvent::Kind::Impact) {
            if(event.targetMaterial==107) {
                const auto selected=event.effect.empty()?r->effectSounds.collisionTemplate(event.attackerMaterial,event.targetMaterial,event.effectSelectionAngle):event.effect;
                bf::demand(selected=="e_richosandbag","Actual sandbag material pair selected an unexpected original effect");
                if(!hit)hit=event;
            }else ++otherHits;
        }
        present(event);
    };
    std::optional<Target> selected;const auto shotsBefore=w.weaponShots(),impactsBefore=w.projectileImpacts();
    for(size_t attempt=0;attempt<std::min<size_t>(targets.size(),8)&&!hit;++attempt) {
        const auto& target=targets[attempt];bf::V3 forward=target.center-target.feet;forward.y=0;forward=simd::normalize(forward);
        bf::M4 pose=matrix_identity_float4x4;pose.columns[0].xyz=bf::cameraRight(forward);pose.columns[2].xyz=forward;pose.columns[3].xyz=target.feet;
        s.respawn(pose,{0,0,0});for(unsigned n=0;n<90;++n)tick();
        bf::demand(w.soldierInventory()&&w.soldierInventory()->selectedItem()&&w.soldierInventory()->selectedItem()->firearms().definition().fireInCameraDof,"Sandbag rifle fixture needs the original camera-directed hand weapon");
        // Set pitch through original player input, not a projectile transform.
        // The recovered camera uses 2.5 degrees per soldier pitch unit.
        for(unsigned n=0;n<4;++n) {
            const bf::V3 delta=target.center-s.cameraWorld().columns[3].xyz;
            const float desired=std::atan2(delta.y,std::sqrt(delta.x*delta.x+delta.z*delta.z))*57.29577951308232f/2.5f;
            bf::JeepLiveInput aim;aim.soldier.mouseY=s.look().pitch-desired;tick(aim);
        }
        tick();const auto before=w.weaponShots();bf::JeepLiveInput fire;fire.fire=true;tick(fire);
        for(unsigned n=0;n<8&&!hit;++n)tick();
        std::cout<<"sandbag_attempt="<<attempt<<" object="<<r->scene.instances.at(target.instance).object
            <<" face="<<target.center.x<<','<<target.center.y<<','<<target.center.z
            <<" shots="<<w.weaponShots()-before<<" non_sandbag_hits="<<otherHits<<'\n';
        if(hit)selected=target;
    }
    bf::demand(hit&&selected&&muzzles&&w.weaponShots()>shotsBefore&&w.projectileImpacts()>impactsBefore,"Live rifle did not strike an authored sandbag");
    const bf::V3 impact=hit->world.columns[3].xyz;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(impact+selected->normal*1.6f+bf::V3{0,.35f,0},impact+bf::V3{0,.1f,0}));
    [r updateSpawnMenu:1];
    auto grainVisuals=[&]{std::vector<bf::ParticleMeshVisual> result;for(const auto& mesh:r->particles->meshes())if(mesh.mesh==grainMesh)result.push_back(mesh);return result;};
    auto sameGrains=[&](const auto& a,const auto& b){
        if(a.size()!=b.size())return false;
        for(size_t i=0;i<a.size();++i){if(a[i].alpha!=b[i].alpha||simd::any(a[i].scale!=b[i].scale))return false;for(unsigned c=0;c<4;++c)if(simd::any(a[i].world.columns[c]!=b[i].world.columns[c]))return false;}
        return true;
    };
    auto snapshotPair=[&](const char* name,const char* repeated){
        const auto frame=w.frames(),soldierFrame=s.frames();const auto particles=r->particles->activeParticles(),emitters=r->particles->activeEmitters();const auto meshes=grainVisuals();
        [r snapshot:path(name) width:1280 height:900];[r snapshot:path(repeated) width:1280 height:900];
        bf::demand(w.frames()==frame&&s.frames()==soldierFrame&&r->particles->activeParticles()==particles&&r->particles->activeEmitters()==emitters&&sameGrains(meshes,grainVisuals()),"Sandbag snapshots advanced world or particle state");
        bf::demand(presentationPixelDifference(path(name),path(repeated))==0,"Sandbag repeated snapshots changed pixels without a simulation tick");
    };
    bool smokeCaptured=false,grainsCaptured=false;size_t smokePixels=0,grainPixels=0,maxGrains=0;unsigned lastGrainTick=0;
    for(unsigned n=0;n<150;++n) {
        const auto sprites=r->particles->sprites(*r->snapshotCamera);size_t destinationAlpha=0;
        for(const auto& sprite:sprites)if(sprite.destinationAlpha&&simd::distance(sprite.center,impact)<3) {
            ++destinationAlpha;bf::demand(sprite.texture=="texture/e_muzs1_i"&&!sprite.additive&&!sprite.inverseSourceAlpha,"Sandbag smoke lost original destination-alpha blend state");
        }
        auto grains=grainVisuals();maxGrains=std::max(maxGrains,grains.size());if(!grains.empty())lastGrainTick=n;
        if(!smokeCaptured&&destinationAlpha) {
            snapshotPair("smoke","smoke-repeat");auto saved=std::move(r->particles);
            [r snapshot:path("smoke-no-particles") width:1280 height:900];r->particles=std::move(saved);
            smokePixels=presentationPixelDifference(path("smoke"),path("smoke-no-particles"));
            bf::demand(smokePixels>0,"Real sandbag impact sprites were not visible in native Metal output");
            smokeCaptured=true;
            std::cout<<"sandbag_smoke_tick="<<n<<" destination_alpha_sprites="<<destinationAlpha<<" effect_pixels="<<smokePixels<<'\n';
        }
        if(!grainsCaptured&&grains.size()>=2) {
            snapshotPair("grains","grains-repeat");
            // Render-only ablation: remove the grain draw vectors, leaving all
            // world/effect objects and every other particle layer unchanged.
            auto saved=std::move(r->particleMeshBatches.at(grainMesh));r->particleMeshBatches.at(grainMesh).clear();
            [r snapshot:path("grains-hidden") width:1280 height:900];r->particleMeshBatches.at(grainMesh)=std::move(saved);
            grainPixels=presentationPixelDifference(path("grains"),path("grains-hidden"));
            if(grainPixels>0){grainsCaptured=true;std::cout<<"sandbag_grain_tick="<<n<<" mesh_grains="<<grains.size()<<" grain_pixels="<<grainPixels<<'\n';}
        }
        tick();
    }
    bf::demand(smokeCaptured&&grainsCaptured&&maxGrains>0,"Original sandbag smoke or mesh grains did not reach native rendering");
    bf::demand(grainVisuals().empty()&&lastGrainTick<149,"Sandbag grains did not finish their authored lifetimes");
    for(const auto& sprite:r->particles->sprites(*r->snapshotCamera))bf::demand(!(sprite.destinationAlpha&&simd::distance(sprite.center,impact)<3),"Sandbag destination-alpha smoke outlived its authored lifetime");
    snapshotPair("expired","expired-repeat");w.weaponEvent=present;
    bf::demand(r->audioProblem.empty()&&r->particleProblem.empty(),"Sandbag live impact disrupted native audio or particles");
    std::cout<<"PASS native_sandbag actual_rifle_shots="<<w.weaponShots()-shotsBefore<<" actual_material="<<hit->attackerMaterial<<"/"<<hit->targetMaterial
        <<" original_selected_effect=e_richosandbag max_mesh_grains="<<maxGrains<<" grain_pixels="<<grainPixels
        <<" effect_pixels="<<smokePixels<<" last_grain_tick="<<lastGrainTick<<" lifetime_finished=1 snapshots_stable=1\n";
}
