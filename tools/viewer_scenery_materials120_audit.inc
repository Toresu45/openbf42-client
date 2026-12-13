// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit unchanged No Fly Zone fixture. Only camera and negative-control
// draw switches are artificial; scene construction/materials use live paths.
static void auditSceneryMaterials120(Renderer* r,NSString* prefix){
    bf::demand(r->jeepWorld&&r->physicsPreview,"Scenery audit needs deployed local world");
    [r updateSpawnMenu:0];r->spawnMenu.activate(false);
    const auto frames=r->jeepWorld->frames();size_t towers=0,clouds=0;std::string cloudTexture;
    for(const auto& instance:r->scene.instances){
        if(instance.object=="air_control_towerinterior"){
            ++towers;const auto& mesh=r->scene.meshes.at(instance.mesh);
            bf::demand(mesh.parts.size()==14&&!mesh.collision.empty(),"Tower mesh/collision missing from client");
            const auto eye=bf::originalTransformPoint(instance.matrix,{75,35,-85});
            const auto target=bf::originalTransformPoint(instance.matrix,{0,30,0});
            r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(eye,target));
            [r snapshot:[prefix stringByAppendingFormat:@"-tower%zu.png",towers] width:1920 height:1080];
        }
        if(instance.object=="nfz-clouds1_m1"){
            ++clouds;const auto& part=r->scene.meshes.at(instance.mesh).parts.at(0);
            bf::demand(part.transparent&&!part.depthWrite&&part.twoSided&&!part.lighting,"Scene lost authored cloud states");
            cloudTexture=part.texture;
        }
    }
    bf::demand(towers==2&&clouds==25,"Actual No Fly Zone scene fixture incomplete");
    DrawBatch* cloudBatch=nullptr;
    for(auto& batch:r->batches)if([batch.texture.label isEqualToString:[NSString stringWithUTF8String:cloudTexture.c_str()]]){
        bf::demand(!cloudBatch,"Unexpected cloud batch split");cloudBatch=&batch;
    }
    bf::demand(cloudBatch&&cloudBatch->transparent&&!cloudBatch->depthWrite&&cloudBatch->twoSided,
        "Static batching dropped cloud material flags");
    const auto* vertices=static_cast<const Vertex*>(cloudBatch->vertices.contents);
    for(size_t i=0;i<cloudBatch->vertices.length/sizeof(Vertex);++i)
        bf::demand(simd_all(vertices[i].color==float4{1,1,1,1}),"Unlit cloud was shaded by scenery normals");
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix({1024,120,1024},{1024,250,1124}));
    NSString* actual=[prefix stringByAppendingString:@"-clouds.png"];
    NSString* legacy=[prefix stringByAppendingString:@"-clouds-old-opaque.png"];
    NSString* absent=[prefix stringByAppendingString:@"-clouds-omitted.png"];
    [r snapshot:actual width:1920 height:1080];
    const auto saved=*cloudBatch;
    cloudBatch->transparent=false;cloudBatch->depthWrite=true;cloudBatch->alphaTestRef=.45f;
    [r snapshot:legacy width:1920 height:1080];
    *cloudBatch=saved;cloudBatch->count=0;
    [r snapshot:absent width:1920 height:1080];*cloudBatch=saved;r->snapshotCamera.reset();
    auto a=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:actual]];
    auto b=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:legacy]];
    auto c=[[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:absent]];
    bf::demand(a&&b&&c&&a.bitsPerPixel==32&&b.bitsPerPixel==32&&c.bitsPerPixel==32,"Invalid cloud GPU captures");
    size_t visible=0,changed=0,softCoverage=0;
    for(NSInteger y=0;y<a.pixelsHigh;++y)for(NSInteger x=0;x<a.pixelsWide;++x){
        const auto p=a.bitmapData+y*a.bytesPerRow+x*4,q=b.bitmapData+y*b.bytesPerRow+x*4,bg=c.bitmapData+y*c.bytesPerRow+x*4;
        bool actualVisible=false,different=false,legacyVisible=false;
        for(unsigned channel=0;channel<3;++channel){actualVisible|=p[channel]!=bg[channel];different|=p[channel]!=q[channel];legacyVisible|=q[channel]!=bg[channel];}
        visible+=actualVisible;changed+=different;softCoverage+=actualVisible&&!legacyVisible;
    }
    bf::demand(visible>100&&changed>100&&softCoverage>100,"Cloud alpha blending/low-alpha coverage not visible on GPU");
    bf::demand(r->jeepWorld->frames()==frames,"Scenery snapshots advanced simulation");
    std::cout<<"PASS native No Fly Zone scenery: two complete tower meshes, 25 authored clouds, unlit/two-sided/transparent/depthWrite0; visible_pixels="
        <<visible<<" changed_from_opaque="<<changed<<" restored_low_alpha_pixels="<<softCoverage<<" render_clock_stable=1\n";
}

// Berlin's two Soviet machine-gun positions come from Conquest/ObjectSpawns.con.
static void auditBerlinScenery(Renderer* r,NSString* prefix){
    const bf::V3 cityBuilding={1833.01f,38.5159f,1912.79f};
    const bf::V3 gunPosition={1837.54f,47.8984f,1995.49f};
    size_t interiors=0;
    for(const auto& i:r->scene.instances)if(i.object=="citymesh4interior"){
        const auto& mesh=r->scene.meshes.at(i.mesh);
        bf::demand(!mesh.parts.empty()&&!mesh.collision.empty(),"Berlin open building lost render or collision geometry");
        ++interiors;
    }
    bf::demand(interiors==3,"Berlin should retain the three placed open apartment buildings");
    const auto saved=r->snapshotCamera;const bool menu=r->spawnMenu.visible;r->spawnMenu.visible=false;
    auto picture=[&](bf::V3 eye,bf::V3 target,NSString* suffix){
        r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(eye,target));
        NSString* file=[prefix stringByAppendingString:suffix];[r snapshot:file width:960 height:640];
        return [[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:file]];
    };
    auto compareBuilding=[&](bf::V3 rootPosition,bf::V3 eye,bf::V3 target,NSString* tag){
        uint64_t root=0;
        for(const auto& object:r->scene.objects)if(object.parent<0&&simd::distance(object.world.columns[3].xyz,rootPosition)<.05f)root=object.rootId;
        bf::demand(root,"Berlin landmark has no placed root");
        auto normal=picture(eye,target,[tag stringByAppendingString:@".png"]);
        // Follow the existing material batching order to remove only the chosen
        // root's indices in the comparison frame. Preserve its collision mesh.
        using Material=std::tuple<std::string,bool,bool,bool,bool,float>;
        struct Range {size_t begin,count;bool visible;};std::map<Material,std::vector<Range>> all;
        for(const auto& i:r->scene.instances)if(!i.moving)for(const auto& part:r->scene.meshes.at(i.mesh).parts){
            if(part.indices.empty())continue;
            auto& ranges=all[{part.texture,part.transparent,part.depthWrite,part.twoSided,part.alphaTest,part.alphaTestRef}];
            const size_t start=ranges.empty()?0:ranges.back().begin+ranges.back().count;
            ranges.push_back({start,part.indices.size(),i.rootId!=root});
        }
        const auto batches=r->batches;size_t batch=0;
        for(const auto& [material,ranges]:all){
            auto& draw=r->batches.at(batch++);const auto* indices=static_cast<const uint32_t*>(draw.indices.contents);
            bf::demand(draw.count==ranges.back().begin+ranges.back().count,"Berlin comparison needs the same material batches");
            if(std::all_of(ranges.begin(),ranges.end(),[](const Range& range){return range.visible;}))continue;
            std::vector<uint32_t> retained;
            for(const auto& range:ranges)if(range.visible)retained.insert(retained.end(),indices+range.begin,indices+range.begin+range.count);
            draw.count=retained.size();
            if(draw.count)draw.indices=[r->device newBufferWithBytes:retained.data() length:draw.count*sizeof(uint32_t) options:MTLResourceStorageModeShared];
        }
        auto hidden=picture(eye,target,[tag stringByAppendingString:@"-hidden.png"]);r->batches=batches;
        bf::demand(normal.bitsPerPixel==32&&hidden.bitsPerPixel==32,"Missing Berlin comparison frames");
        unsigned changed=0;for(int y=0;y<640;++y)for(int x=0;x<960;++x)
            changed+=bool(std::memcmp(normal.bitmapData+y*normal.bytesPerRow+4*x,hidden.bitmapData+y*hidden.bytesPerRow+4*x,3));
        bf::demand(changed>1000,"Berlin building does not contribute visible pixels");
        std::cout<<"Berlin landmark "<<tag.UTF8String<<" visible pixels="<<changed<<std::endl;
    };
    compareBuilding(cityBuilding,cityBuilding+bf::V3{-20,5,16},cityBuilding+bf::V3{0,6,0},@"-apartments");
    compareBuilding(bf::V3{1831.81f,38.4035f,2001.25f},gunPosition+bf::V3{-19,-4,-18},gunPosition,@"-gunhouse");
    picture(bf::V3{1800,42,1965},bf::V3{1805.49f,40.9833f,1958.22f},@"-gun-nest.png");
    r->snapshotCamera=saved;r->spawnMenu.visible=menu;
    std::cout<<"Remote Berlin scenery: "<<interiors<<" apartment interiors, both Soviet gun positions captured"<<std::endl;
}

static void auditRemoteCloth(Renderer* r,NSString* prefix){
    auto* world=r->remoteLevel->remoteWorld();
    // The loopback database contains authored placements; supply one normal
    // team update as a server does after creating a changeable control point.
    std::optional<uint16_t> point;
    for(const auto& [id,descriptor]:world->network().descriptors()){
        auto* root=descriptor->rootNetworkable().vehiclePart();
        if(root&&root->object()->templateClass==0x94a5){point=id;break;}
    }
    bf::demand(point.has_value(),"No server-announced ControlPoint in cloth fixture");
    bf::net::NetworkBitWriter property(16);property.writeUnsigned(3,2);property.writeSigned(2,4);property.writeBool(true);
    bf::net::NetworkGhostBatch ghost;ghost.simulationFrame=1;
    ghost.records.push_back({bf::net::NetworkGhostRecord::Action::Update,*point,false,{property.bytes(),property.bitSize()}});
    world->applyGhosts(ghost);
    [r prepareRemoteModels];
    world->updateLocalInfantryView(1.f/30);
    bf::ObjectNode* cloth=nullptr;const bf::StandardMeshInstance* geometry=nullptr;
    world->visitMeshes([&](bf::ObjectNode& node,const bf::StandardMeshInstance& mesh){
        if(!cloth&&node.parent&&node.parent->templateClass==0x94a5&&mesh.hasSampledAnimationPose){
            cloth=&node;geometry=&mesh;
        }
    },true);
    bf::demand(cloth&&geometry&&geometry->skinnedMesh,"No visible team cloth sampled its own animation");
    const auto pole=cloth->parent->worldTransform();
    const auto attachment=bf::originalTransformPoint(pole,cloth->relativeTransform().columns[3].xyz);
    bf::demand(simd::distance(attachment,cloth->worldPosition())<.001f&&
        simd::distance(cloth->relativeTransform().columns[3].xyz,bf::V3{0,8.2f,0})<.001f,
        "Wake flag lost its authored attachment above the pole");
    const auto camera=r->snapshotCamera;
    const bool menu=r->spawnMenu.visible;r->spawnMenu.visible=false;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(attachment+bf::V3{5,0,-5},attachment));
    auto snapshot=[&](NSString* suffix){
        NSString* path=[prefix stringByAppendingString:suffix];[r snapshot:path width:960 height:640];
        return [[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:path]];
    };
    auto before=snapshot(@"-flag-a.png");
    const auto vertices=geometry->skinnedMesh->mesh.parts.front().vertices;
    for(unsigned i=0;i<12;++i)world->updateLocalInfantryView(1.f/30);
    auto after=snapshot(@"-flag-b.png");
    const auto& latest=geometry->skinnedMesh->mesh.parts.front().vertices;
    float motion=0;for(size_t i=0;i<vertices.size();++i)motion+=simd::distance(vertices[i].position,latest.at(i).position);
    bf::demand(motion>.001f,"Flag skeleton did not move its installed mesh vertices");
    cloth->updateFlags(1);auto absent=snapshot(@"-flag-hidden.png");cloth->updateFlags(0,1);
    bf::demand(before.bitsPerPixel==32&&after.bitsPerPixel==32&&absent.bitsPerPixel==32,"Missing remote flag frame");
    unsigned visible=0,moved=0;
    for(int y=0;y<640;++y)for(int x=0;x<960;++x){
        const auto a=before.bitmapData+y*before.bytesPerRow+x*4,b=after.bitmapData+y*after.bytesPerRow+x*4,c=absent.bitmapData+y*absent.bytesPerRow+x*4;
        if(std::memcmp(a,c,3)||std::memcmp(b,c,3)){++visible;if(std::memcmp(a,b,3))++moved;}
    }
    r->snapshotCamera=camera;r->spawnMenu.visible=menu;
    bf::demand(visible>100&&moved>100,"Animated flag pixels did not reach Metal");
    std::cout<<"Remote cloth attachment="<<cloth->relativeTransform().columns[3].y
        <<" visible pixels="<<visible<<" moving pixels="<<moved<<" vertex motion="<<motion<<std::endl;
}

static void auditRemoteSandbag(Renderer* r,NSString* prefix){
    auto& level=*r->remoteLevel;
    auto& shots=*r->remoteProjectiles;auto& emit=level.constructionServices().common.projectile.localShot;
    const auto weapon=std::find_if(r->weaponCatalog.weapons.begin(),r->weaponCatalog.weapons.end(),[&](const auto& entry){
        auto projectile=r->weaponCatalog.projectiles.find(entry.second.projectile);
        return projectile!=r->weaponCatalog.projectiles.end()&&projectile->second.material==218&&
            projectile->second.pointPhysics&&projectile->second.networkableInfo.empty()&&entry.second.velocity>0;
    });
    bf::demand(weapon!=r->weaponCatalog.weapons.end(),"No stock rifle projectile in the Wake kit catalogue");
    bf::VehicleWeaponShot shot;shot.weapon=weapon->first;shot.projectile=weapon->second.projectile;
    level.worldObjects().drainGrid();
    std::optional<bf::V3> contact;bf::ObjectNode probe;probe.templateClass=0x9495;
    for(const auto& i:r->scene.instances){
        if(i.object.find("sandbag")==std::string::npos)continue;
        for(const auto& tri:r->scene.meshes.at(i.mesh).collision){
            if(tri.material!=107)continue;
            const auto a=bf::originalTransformPoint(i.matrix,tri.a),b=bf::originalTransformPoint(i.matrix,tri.b),c=bf::originalTransformPoint(i.matrix,tri.c);
            const auto p=(a+b+c)/3.f,direction=simd::normalize(simd::cross(b-a,c-a));
            if(!std::isfinite(direction.x)||std::abs(direction.y)>.6f)continue;
            for(float sign:{1.f,-1.f}){
                const auto normal=direction*sign,velocity=-normal*weapon->second.velocity;
                const auto launch=p+normal*2,finish=launch+velocity/30;
                bf::PointProjectileContacts hits;level.gatherLocalProjectileContacts({finish,finish,velocity,1.f/30},probe,0,hits);
                if(!hits.pending()||hits.pending()->targetMaterial!=107)continue;
                shot.world=bf::originalRigidInverse(bf::viewMatrix(launch,p));shot.velocity=velocity;contact=p;break;
            }
            if(contact)break;
        }
        if(contact)break;
    }
    bf::demand(bool(contact),"No level-owned Wake sandbag accepted the point projectile");
    bool arrived=false;const auto original=shots.impact;
    shots.impact=[&](auto id,const auto& def,bf::V3 launch,bf::ObjectNode& source,const auto& hit,bf::VehicleDynamics* target,size_t index,bool object){
        if(object&&hit.targetMaterial==107&&hit.sourceMaterial==218)arrived=true;
        original(id,def,launch,source,hit,target,index,object);
    };
    emit(shot,level.remoteWorld()->localPlayer()->identity().id());shots.integrate();shots.gatherWorld();shots.solveWorld();shots.finishFrame();shots.impact=original;
    bf::demand(arrived&&r->particles&&r->particleProblem.empty(),"Remote rifle round did not present a sandbag impact");
    auto old=r->snapshotCamera;const bool menu=r->spawnMenu.visible;r->spawnMenu.visible=false;
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(shot.world.columns[3].xyz+bf::V3{0,.6f,0},*contact));
    size_t sprites=0,grains=0;
    for(unsigned n=0;n<10;++n){
        r->particles->update(1.f/30,bf::Player::gravity);r->particles->integrateObjects(1.f/30,bf::Player::gravity);
        for(const auto& mesh:r->particles->meshes())if(mesh.mesh.find("sandcorn")!=std::string::npos)++grains;
        sprites+=r->particles->sprites(*r->snapshotCamera).size();
        if(grains&&sprites)break;
    }
    bf::demand(grains&&sprites,"Remote sandbag impact did not release grains and sprites");
    [r snapshot:[prefix stringByAppendingString:@"-sandbag.png"] width:960 height:640];r->snapshotCamera=old;r->spawnMenu.visible=menu;
    std::cout<<"Remote projectile "<<shot.projectile<<" hit 107 with 218, emitted "<<grains<<" sand grains and "<<sprites<<" sprites"<<std::endl;
}
