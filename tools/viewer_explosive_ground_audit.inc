// SPDX-License-Identifier: GPL-3.0-or-later
// Actual engineer input, animated hand transform, shared projectile contacts,
// and Metal draw. No retail data or projectile transforms are overridden.
static void auditExplosiveGround(Renderer* renderer,NSString* prefix) {
    renderer->kitInteraction.selectedKit=4;[renderer togglePhysicsPreview];
    bf::demand(renderer->previewProblem.empty()&&renderer->physicsPreview&&renderer->jeepWorld,"Engineer ground audit initialization failed");
    auto& world=*renderer->jeepWorld;auto& soldier=*renderer->physicsPreview;
    // A still-on-ground assertion requires level ground. The old grenade
    // fixture is on a 14-degree hill: surface alignment there is stable, but
    // the authored contact solver permits downhill translation.
    std::optional<bf::V3> flat;
    for(float z=renderer->extent*.2f;z<renderer->extent*.8f&&!flat;z+=8)
        for(float x=renderer->extent*.2f;x<renderer->extent*.8f&&!flat;x+=8){
            auto center=renderer->terrain.facetedCollisionSurfaceAt(x,z);
            if(center.height<renderer->sea+2)continue;
            bool level=true;
            for(float dz:{-12.f,-6.f,0.f,6.f,12.f})for(float dx:{-12.f,-6.f,0.f,6.f,12.f}){
                auto sample=renderer->terrain.facetedCollisionSurfaceAt(x+dx,z+dz);
                if(sample.normal.y<.99999f||std::abs(sample.height-center.height)>.001f)level=false;
            }
            bf::V3 candidate{x,center.height+1,z};
            if(level&&renderer->scene.canOccupy(candidate,.35f,1.8f))flat=candidate;
        }
    bf::demand(flat.has_value(),"No unmodified level Wake patch for explosive settling audit");
    bf::V3 origin=*flat;
    bf::demand(renderer->scene.canOccupy(origin,.35f,1.8f),"Engineer ground audit origin obstructed");
    auto pose=soldier.state().object.worldTransform();pose.columns[3].xyz=origin;soldier.respawn(pose,{0,0,0});
    auto tick=[&](bf::JeepLiveInput input={}) {
        world.step(soldier,input);soldier.visualUpdate(1.f/30);[renderer updateSoldierModels];
        if(auto* selector=world.soldierWeaponSelection())selector->update(1.f/30);
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[renderer finishSoldierModelFrame];world.finishSoldierWeaponFrame(1.f/30);
        bf::demand(renderer->previewProblem.empty()&&soldier.stoppedReason().empty()&&!soldier.dead(),"Engineer ground audit frame/death failure");
    };
    for(unsigned n=0;n<90;++n)tick();
    for(unsigned slot:{4u,5u}) {
        const std::string name=slot==4?"exppack":"landmine";
        bf::JeepLiveInput input;input.seat=int(slot);tick(input);for(unsigned n=0;n<60;++n)tick();
        bf::demand(bf::canonical(world.soldierInventory()->itemName())==name,"Engineer audit selected wrong item");
        const auto shots=world.weaponShots();input={};input.fire=true;tick(input);
        for(unsigned n=0;n<45&&world.weaponShots()==shots;++n)tick();
        bf::demand(world.weaponShots()==shots+1,"Engineer audit failed delayed explosive throw");
        auto find=[&] {
            auto list=world.projectileVisuals();
            auto found=std::find_if(list.begin(),list.end(),[&](const auto& p){return p.projectile==name+"projectile";});
            bf::demand(found!=list.end(),"Placed explosive disappeared");return found->world;
        };
        for(unsigned n=0;n<600;++n)tick();
        auto settled=find();float displacement=0,turn=0;
        for(unsigned n=0;n<60;++n){tick();auto now=find();
            displacement=std::max(displacement,simd::length(now.columns[3].xyz-settled.columns[3].xyz));
            turn=std::max(turn,simd::length(now.columns[1].xyz-settled.columns[1].xyz));}
        std::cout<<"GROUND_POSE "<<name<<" displacement="<<displacement<<" up_change="<<turn<<" up_y="<<settled.columns[1].y
            <<" position="<<settled.columns[3].x<<','<<settled.columns[3].y<<','<<settled.columns[3].z<<std::endl;
        bf::demand(displacement<.001f&&turn<.001f&&settled.columns[1].y>.9f,"Live placed explosive kept wiggling or flipped over");
        const auto center=settled.columns[3].xyz;
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(center+bf::V3{.7f,.5f,-.9f},center));
        auto path=[prefix stringByAppendingFormat:@"-%s.png",name.c_str()];
        auto without=[prefix stringByAppendingFormat:@"-%s-removed.png",name.c_str()];
        [renderer snapshot:path width:1280 height:900];
        const auto& projectile=renderer->weaponCatalog.projectiles.at(name+"projectile");
        std::map<std::string,std::vector<NSUInteger>> counts;
        for(const auto& node:projectile.model.nodes)if(!node.mesh.empty()&&!counts.count(node.mesh))
            for(auto& batch:renderer->vehicleBatches.at(node.mesh)){counts[node.mesh].push_back(batch.count);batch.count=0;}
        [renderer snapshot:without width:1280 height:900];
        for(const auto& [mesh,list]:counts)for(size_t i=0;i<list.size();++i)renderer->vehicleBatches.at(mesh)[i].count=list[i];
        auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path]];
        auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:without]];
        bf::demand(a&&b&&a.bitsPerPixel==32&&b.bitsPerPixel==32,"Invalid engineer ground captures");
        size_t pixels=0;for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
            auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4;
            pixels+=p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2];}
        bf::demand(pixels>100,"Placed explosive produced no visible native pixels");
        std::cout<<"GROUND_AUDIT "<<name<<" displacement="<<displacement<<" up_change="<<turn<<" up_y="<<settled.columns[1].y<<" pixels="<<pixels<<'\n';
        renderer->snapshotCamera.reset();
    }
    std::cout<<"PASS native engineer throws, settled explosive poses and rendered ground models\n";
}
