// SPDX-License-Identifier: GPL-3.0-or-later
// Exercises production Metal depth and HUD pose consumers. The near red plane
// is a test-only world occluder; all hands/weapons come from unchanged assets.
static void auditViewFidelity(Renderer* r,NSString* prefix) {
    [r togglePhysicsPreview];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"View audit setup failed");
    auto& world=*r->jeepWorld;auto& soldier=*r->physicsPreview;
    auto tick=[&](bf::JeepLiveInput input={}) {
        world.update(1.0/30,soldier,[&](bool){return input;});[r updateSoldierModels];
        world.finishCameraFrame(1.f/30);soldier.finishAnimationFrame();[r finishSoldierModelFrame];
    };
    for(unsigned n=0;n<90;++n)tick();[r updateSpawnMenu:1];
    auto path=[&](const char* suffix){return [prefix stringByAppendingFormat:@"-%s.png",suffix];};
    auto camera=world.playerCamera(soldier);auto saved=r->batches;
    std::vector<Vertex> plane;
    for(auto uv:std::vector<bf::V2>{bf::V2{-4,-4},bf::V2{4,-4},bf::V2{4,4},bf::V2{-4,4}}) {
        auto p=camera*simd::float4{uv.x,uv.y,.1f,1};p.x-=r->extent/2;p.z-=r->extent/2;
        plane.push_back({p,{.8f,.1f,.1f,1},{0,0,0,0},{0,0,0,0}});
    }
    const uint32_t triangles[]={0,1,2,0,2,3};DrawBatch blocker;
    blocker.vertices=[r->device newBufferWithBytes:plane.data() length:plane.size()*sizeof(Vertex) options:MTLResourceStorageModeShared];
    blocker.indices=[r->device newBufferWithBytes:triangles length:sizeof(triangles) options:MTLResourceStorageModeShared];
    // This synthetic screen occluder must face the camera independently of
    // the production scenery material's now-authored back-face culling.
    blocker.count=6;blocker.texture=r->whiteTexture;blocker.alphaTest=false;blocker.twoSided=true;r->batches.push_back(blocker);
    auto& hands=r->soldierModels.at(world.playerState().team);
    bf::demand(hands.active&&hands.renderEnabled,"First-person audit has no visible hands");
    const auto serial=soldier.visualFrames();
    [r snapshot:path("depth-fixed") width:1280 height:900];
    auto clear=r->clearDepthState;r->clearDepthState=r->skyDepthState;
    [r snapshot:path("depth-old") width:1280 height:900];r->clearDepthState=clear;
    hands.renderEnabled=false;
    [r snapshot:path("depth-no-hands") width:1280 height:900];hands.renderEnabled=true;
    auto occluder=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path("depth-no-hands")]];
    bf::demand(occluder&&occluder.bitsPerPixel==32,"Invalid depth occluder image");
    size_t redPixels=0;
    for(NSInteger row=0;row<occluder.pixelsHigh;++row)for(NSInteger col=0;col<occluder.pixelsWide;++col){
        const auto* p=occluder.bitmapData+row*occluder.bytesPerRow+col*4;
        redPixels+=p[0]>150&&p[1]<80&&p[2]<80;
    }
    bf::demand(redPixels>size_t(occluder.pixelsWide*occluder.pixelsHigh/2),"Depth test fixture occluder was not rendered");
    auto pixels=[&](NSString* a,NSString* b){
        auto x=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:a]];
        auto y=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:b]];
        bf::demand(x&&y&&x.bitsPerPixel==32&&y.bitsPerPixel==32,"Invalid view audit image");
        size_t n=0;for(NSInteger row=0;row<x.pixelsHigh;++row)for(NSInteger col=0;col<x.pixelsWide;++col){
            auto p=x.bitmapData+row*x.bytesPerRow+col*4,q=y.bitmapData+row*y.bytesPerRow+col*4;
            n+=p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2];}
        return n;
    };
    auto fixed=pixels(path("depth-fixed"),path("depth-no-hands"));
    auto old=pixels(path("depth-old"),path("depth-no-hands"));
    bf::demand(fixed>1000&&old<fixed/4,"First-person pass remains occluded by world depth");
    bf::demand(soldier.visualFrames()==serial,"Depth audit advanced animation on repeated rendering");
    r->batches=std::move(saved);
    std::cout<<"PASS first_person_world_occlusion fixed_pixels="<<fixed<<" previous_depth_pixels="<<old<<" repeated_render_clock_stable=1\n";
    [r visitVehicle:std::string("willy")];
    bf::demand(r->jeepWorld&&r->physicsPreview,"Map audit setup failed");
    auto& mounted=*r->jeepWorld;auto& driver=*r->physicsPreview;
    const auto model=mounted.jeeps.front()->modelIndex;
    auto entry=bf::vehicleEntryPoint(mounted.dynamics(model).graph,0);bf::demand(bool(entry),"Map audit has no entry");
    // This is fixture relocation, not a new life: retain the current Kit and
    // ObjectNode ownership while moving to the authored entry point.
    auto entryPose=driver.state().object.worldTransform();entryPose.columns[3].xyz=mounted.modelWorld(model,*entry).columns[3].xyz;
    const auto* generation=&driver.state().object;driver.relocateLiving(entryPose);driver.inheritVehicleExitVelocity({0,0,0});
    bf::demand(&driver.state().object==generation,"View fixture replaced its deployed soldier generation");
    bf::JeepLiveInput use;use.use=true;mounted.step(driver,use);
    bf::demand(mounted.drivenModel()==model,"Map audit vehicle entry failed");
    mounted.selectCamera(bf::VehicleCameraCommand::Cockpit);[r updateSpawnMenu:1.f/30];
    const auto center=r->spawnMap.mapCenter;
    for(auto mode:{bf::VehicleCameraCommand::Chase,bf::VehicleCameraCommand::Front,bf::VehicleCameraCommand::Flyby}){
        mounted.selectCamera(mode);[r updateSpawnMenu:1.f/30];
        bf::demand(simd::all(r->spawnMap.mapCenter==center),"Camera choice moved minimap center");
    }
    mounted.selectCamera(bf::VehicleCameraCommand::Chase);bf::JeepLiveInput drive;drive.soldier.forward=1;
    for(unsigned n=0;n<45;++n){mounted.step(driver,drive);[r updateSpawnMenu:1.f/30];}
    auto expected=r->spawnMap;expected.setCameraCenter(mounted.controlledObjectWorld(driver).columns[3].xyz);
    bf::demand(simd::all(r->spawnMap.mapCenter==expected.mapCenter)&&simd::length(r->spawnMap.mapCenter-center)>1e-6f,"Chase minimap did not follow moving vehicle");
    bf::JeepLiveInput seat;seat.seat=2;mounted.step(driver,seat);[r updateSpawnMenu:1.f/30];
    bf::demand(mounted.seatNumber()==2,"Map audit passenger switch failed");
    expected.setCameraCenter(mounted.modelWorld(model,*mounted.occupiedControlNode()).columns[3].xyz);
    bf::demand(simd::all(r->spawnMap.mapCenter==expected.mapCenter),"Passenger minimap uses root instead of controlled PCO");
    std::cout<<"PASS minimap_control_pose cockpit_chase_front_flyby_invariant=1 moving_vehicle_follow=1 passenger_pco=1\n";
    auto radar=std::find_if(r->scene.instances.begin(),r->scene.instances.end(),[](const auto& i){return i.object=="radarbun_tower_m1";});
    bf::demand(radar!=r->scene.instances.end()&&radar->moving,"Static radar is not an animated scenery instance");
    const size_t radarIndex=size_t(radar-r->scene.instances.begin());
    auto gpu=std::find_if(r->movingScenery.begin(),r->movingScenery.end(),[&](const auto& d){return d.instance==radarIndex;});
    bf::demand(gpu!=r->movingScenery.end()&&!gpu->batches.empty(),"Radar lacks native draw batches");
    auto centerRadar=radar->matrix.columns[3].xyz;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(centerRadar+bf::V3{13,5,13},centerRadar));
    [r snapshot:path("radar-before") width:1280 height:900];
    auto matrixBefore=radar->matrix;auto revision=radar->poseRevision;
    for(unsigned n=0;n<60;++n)mounted.step(driver,{});
    bf::demand(radar->poseRevision>revision&&simd::length(radar->matrix.columns[0]-matrixBefore.columns[0])>.05f,"Radar did not rotate through normal world updates");
    [r snapshot:path("radar-after") width:1280 height:900];
    bf::demand(gpu->revision==radar->poseRevision&&pixels(path("radar-before"),path("radar-after"))>100,"Radar moving pose did not reach rendered geometry");
    auto serialBefore=r->scene.poseSerial;
    [r snapshot:path("radar-repeat") width:1280 height:900];
    bf::demand(serialBefore==r->scene.poseSerial&&pixels(path("radar-after"),path("radar-repeat"))==0,"Repeated rendering advances scenery animation");
    std::cout<<"PASS radar_native_render shared_pose_revision="<<serialBefore<<" repeated_render_clock_stable=1\n";
    std::cout<<"PASS native view fidelity: first-person depth, controlled-object map center and rotating airfield radar\n";
}
