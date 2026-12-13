// SPDX-License-Identifier: GPL-3.0-or-later
// Paired rendering fixture: actual authored aircraft and material graph;
// only observer/whole-aircraft height are arranged for unobstructed glass.
static void auditAircraftGlass123(Renderer* r,const std::string& name,NSString* prefix){
    [r createPhysicsWorldAwaitingSpawn:NO];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Glass fixture world failed");
    auto& world=*r->jeepWorld;size_t model=0;
    for(;model<world.modelCount()&&world.modelDefinition(model).name!=name;++model){}
    bf::demand(model<world.modelCount(),"Authored aircraft missing from glass fixture");
    bf::demand(r->environmentTexture&&!r->authoredEnvironment.source.empty(),"Original environment parameter not loaded");
    auto& body=world.dynamics(model);auto& object=body.graph.nodes.front()->object;
    auto raised=object.worldPosition()+bf::V3{0,15,0};object.setPhysicsPosition(raised);body.body.linear.position=raised;
    const auto root=world.modelWorld(model,0);
    const auto eye=bf::originalTransformPoint(root,bf::V3{4,3,5}),target=bf::originalTransformPoint(root,bf::V3{0,1.25f,.3f});
    r->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(eye,target));r->spawnMenu.visible=false;
    size_t transparent=0,reflected=0;
    for(const auto& node:world.modelDefinition(model).nodes){
        if(node.mesh.empty()||!r->vehicleBatches.count(node.mesh))continue;
        for(const auto& batch:r->vehicleBatches.at(node.mesh))if(batch.transparent){
            ++transparent;if(batch.environmentMap){++reflected;bf::demand(batch.normals!=nil,"Environment batch has no normals");}
            std::cout<<"GLASS_BATCH mesh="<<node.mesh<<" environment="<<batch.environmentMap<<" depth_write="<<batch.depthWrite
                <<" lit="<<batch.originalTransparentLighting<<" specular_power="<<batch.materialSpecularPower<<" two_sided="<<batch.twoSided<<" alpha_reference="<<batch.alphaTestRef<<" indices="<<batch.count<<'\n';
        }
    }
    bf::demand(transparent&&reflected,"Aircraft lacks authored reflected transparent materials");
    const auto serial=r->physicsPreview->visualFrames();
    auto on=[prefix stringByAppendingString:@"-environment.png"],off=[prefix stringByAppendingString:@"-unbound.png"];
    [r snapshot:on width:1280 height:900];
    const auto environmentDraws=r->environmentDrawBatches,environmentMatrixBuilds=r->environmentViewMatrixBuilds;
    bf::demand(environmentDraws>1&&environmentMatrixBuilds==1,"Environment view transform was not reused across actual mesh draws");
    auto environment=r->environmentTexture;r->environmentTexture=nil;
    [r snapshot:off width:1280 height:900];r->environmentTexture=environment;
    const auto pixels=presentationPixelDifference(on,off,1);
    const auto legacy=[prefix stringByAppendingString:@"-legacy-lighting.png"];
    std::vector<DrawBatch*> lit;
    for(auto& [mesh,batches]:r->vehicleBatches)for(auto& batch:batches)if(batch.originalTransparentLighting){lit.push_back(&batch);batch.originalTransparentLighting=false;}
    [r snapshot:legacy width:1280 height:900];for(auto* batch:lit)batch->originalTransparentLighting=true;
    const auto lightingPixels=presentationPixelDifference(on,legacy,1);
    bf::demand(lightingPixels>100,"Recovered glass lighting did not reach the Metal draw path");
    bf::demand(pixels>100,"Authored environment is not visible on aircraft in Metal");
    bf::demand(serial==r->physicsPreview->visualFrames(),"Paired glass render advanced actor animation");
    std::cout<<"PASS AIRCRAFT_GLASS model="<<name<<" cube="<<r->authoredEnvironment.source<<" changed_pixels="<<pixels
        <<" lighting_changed_pixels="<<lightingPixels<<" environment_draws="<<environmentDraws<<" view_matrix_builds="<<environmentMatrixBuilds
        <<" transparent_batches="<<transparent<<" environment_batches="<<reflected<<" samples="<<r->worldSamples
        <<" eye="<<eye.x<<'/'<<eye.y<<'/'<<eye.z<<" target="<<target.x<<'/'<<target.y<<'/'<<target.z
        <<" fov="<<r->startupWorldFieldOfView<<" near=.05 far="<<r->fog.viewDistance<<" animation_clock_unchanged=1\n";
}
