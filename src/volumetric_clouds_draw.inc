// SPDX-License-Identifier: GPL-3.0-or-later
- (simd::float3)cloudAmbient { return fog.color*.9f+standardMeshLighting.ambient*.3f; }
- (simd::float3)cloudSunColour { return standardMeshLighting.diffuse*1.15f; }
// Volumetric: the field from the map's picture (hills and noise, made here once), as GPU textures.
- (void)loadModCloudVolume:(const bf::Image&)image {
    if(image.width!=image.height||!image.width)return;
    std::vector<float> alpha(size_t(image.width)*image.height);
    for(size_t i=0;i<alpha.size();++i)alpha[i]=image.rgba[i*4+3]/255.f;
    cloudField=bf::CloudField::make(alpha,int(image.width),modSky.cloud.tiling,modSky.cloud.speed,
        modSky.cloudAltitude->x,modSky.cloudAltitude->y,{},bf::VolumetricCloudLook::noiseSize,
        [](int count,const std::function<void(int)>& work){
            dispatch_apply(size_t(count),dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^(size_t z){work(int(z));});
        });
    cloudField.extinction*=modSky.opacity;
    const int size=cloudField.hillsSize,n=cloudField.noiseSize; // the picture laid out over several, so it doesn't repeat tile after tile
    auto hills=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float width:size height:size mipmapped:NO];
    hills.storageMode=MTLStorageModeShared;hills.usage=MTLTextureUsageShaderRead;
    cloudHillsTexture=[device newTextureWithDescriptor:hills];
    std::vector<__fp16> half(cloudField.hills.begin(),cloudField.hills.end());
    [cloudHillsTexture replaceRegion:MTLRegionMake2D(0,0,size,size) mipmapLevel:0 withBytes:half.data() bytesPerRow:size*sizeof(__fp16)];
    auto noise=[MTLTextureDescriptor new];noise.textureType=MTLTextureType3D;noise.pixelFormat=MTLPixelFormatR8Unorm;
    noise.width=noise.height=noise.depth=n;noise.storageMode=MTLStorageModeShared;noise.usage=MTLTextureUsageShaderRead;
    cloudNoiseTexture=[device newTextureWithDescriptor:noise];
    std::vector<uint8_t> bytes(cloudField.noise.size());
    for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(std::lround(std::clamp(cloudField.noise[i],0.f,1.f)*255));
    [cloudNoiseTexture replaceRegion:MTLRegionMake3D(0,0,0,n,n,n) mipmapLevel:0 slice:0 withBytes:bytes.data() bytesPerRow:n bytesPerImage:size_t(n)*n];
    cloudHistoryValid=false;
}
// Volumetric, each frame, after the solid world and the water: march the clouds into the reduced-size
// buffers on their own command buffer (committed now, so the GPU runs it before this frame's), then
// lay the result over the picture with the depth test (cloudCompositeFragment).
- (void)drawVolumetricClouds:(id<MTLRenderCommandEncoder>)enc camera:(const bf::M4&)camera projection:(const bf::M4&)proj width:(float)w height:(float)h {
    id<MTLCommandQueue> frameQueue=cloudQueue?:queue;cloudQueue=nil; // handed over for this one draw only
    if(!cloudHillsTexture||!cloudNoiseTexture||!cloudMarchPipeline||!cloudResolvePipeline||!cloudCompositePipeline)return;
    const bool strong=[device supportsFamily:MTLGPUFamilyApple7];
    const auto size=bf::cloudBuffer(int(w),int(h),strong);
    if(!cloudTargets[0]||cloudTargets[0].width!=NSUInteger(size.width)||cloudTargets[0].height!=NSUInteger(size.height)){
        auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:size.width height:size.height mipmapped:NO];
        td.storageMode=MTLStorageModePrivate;td.usage=MTLTextureUsageShaderRead|MTLTextureUsageRenderTarget;
        cloudTargets[0]=[device newTextureWithDescriptor:td];cloudTargets[1]=[device newTextureWithDescriptor:td];
        td.pixelFormat=MTLPixelFormatR16Float; // how far along each ray the cloud starts
        cloudDistances[0]=[device newTextureWithDescriptor:td];cloudDistances[1]=[device newTextureWithDescriptor:td];
        cloudCurrentDistance=[device newTextureWithDescriptor:td];td.pixelFormat=MTLPixelFormatRGBA16Float;cloudCurrent=[device newTextureWithDescriptor:td]; // this frame's raw clouds
        if(!cloudTargets[0]||!cloudTargets[1]||!cloudDistances[0]||!cloudDistances[1]||!cloudCurrent||!cloudCurrentDistance){cloudTargets[0]=cloudTargets[1]=nil;return;}
        cloudTarget=0;cloudHistoryValid=false; // a new size starts afresh, never stretched
        std::cout<<"[clouds] buffer "<<size.width<<"x"<<size.height<<" ("<<(strong?"half":"quarter")<<" size), "<<size.steps<<" steps"<<std::endl;
    }
    const simd::float3 eye=camera.columns[3].xyz;
    simd::float3 sun=simd_length_squared(modSky.sun)>0?modSky.sun:standardMeshLighting.sunDirection;sun=simd_length(sun)>1e-4f?simd_normalize(sun):simd::float3{0,1,0};
    if(sun.y<0)sun=-sun; // lit from where the sun is drawn
    const simd::float3 ambient=[self cloudAmbient],sunColour=[self cloudSunColour];
    simd::float4 frame[17];
    frame[0]=camera.columns[0]/proj.columns[0].x;frame[1]=camera.columns[1]/proj.columns[1].y;
    frame[2]=camera.columns[2];frame[2].w=float(size.steps);
    frame[3]={eye.x,eye.y,eye.z,surfaceState.x};
    frame[4]=cloudPrevBasis[0];frame[5]=cloudPrevBasis[1];frame[6]=cloudPrevBasis[2];
    using Look=bf::VolumetricCloudLook;
    const float elapsed=surfaceState.x-cloudPrevTime;
    cloudPrevTime=surfaceState.x;
    const bool fresh=!cloudHistoryValid||elapsed<0||elapsed>1||bf::cloudCameraJumped(simd_distance(eye,cloudPrevEye));
    frame[6].w=fresh?1.f:Look::historyShare; // all of this frame when fresh
    frame[15]={cloudPrevEye.x,cloudPrevEye.y,cloudPrevEye.z,fresh?0.f:elapsed};cloudPrevEye=eye;
    float ownFarSide=0; // the player's vehicle, from its cockpit or from behind: the clouds stay behind all of it
    if(!snapshotCamera&&demoTarget.empty()&&jeepWorld&&jeepWorld->driving())if(const auto model=jeepWorld->drivenModel()){
        auto& graph=jeepWorld->dynamics(*model).graph;auto& root=graph.nodes.front()->object;
        ownFarSide=simd_distance(eye,root.worldPosition())+root.boundingRadius(graph.context)+2; // + 2 m, as for the player's ride
    }
    frame[7]={sun.x,sun.y,sun.z,cloudField.extinction};
    const auto offset=bf::cloudSubPixelOffset(cloudFrame); // the rays' move within their pixel this frame
    frame[16]={offset[0]*2/float(size.width),offset[1]*2/float(size.height),0,0};
    frame[8]={sunColour.x,sunColour.y,sunColour.z,float(cloudFrame++%4096)};
    frame[9]={ambient.x,ambient.y,ambient.z,0};
    frame[10]={cloudField.bottom(),cloudField.top(),cloudField.fadeStart,cloudField.fadeEnd};
    frame[11]={cloudField.hillsPeriod,cloudField.driftX,cloudField.driftZ,cloudField.clearShare};
    frame[12]={cloudField.shapePeriod,cloudField.detailPeriod,cloudField.clearPeriod,cloudField.thickness()};
    frame[13]={cloudField.fill,cloudField.fillPeriod,cloudInside,bf::cloudClearAround(ownFarSide)};
    frame[14]={proj.columns[2].z,proj.columns[2].w,proj.columns[3].z,proj.columns[3].w};
    cloudPrevBasis[0]=camera.columns[0]*proj.columns[0].x;cloudPrevBasis[1]=camera.columns[1]*proj.columns[1].y;cloudPrevBasis[2]=camera.columns[2];
    const int write=cloudTarget^1; // the other buffer holds last frame's clouds
    auto into=[](id<MTLTexture> light,id<MTLTexture> distance){
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture=light;pass.colorAttachments[0].loadAction=MTLLoadActionDontCare;pass.colorAttachments[0].storeAction=MTLStoreActionStore;
        pass.colorAttachments[1].texture=distance;pass.colorAttachments[1].loadAction=MTLLoadActionDontCare;pass.colorAttachments[1].storeAction=MTLStoreActionStore;
        return pass;
    };
    auto command=[frameQueue commandBuffer];command.label=@"Volumetric clouds";
    auto march=[command renderCommandEncoderWithDescriptor:into(cloudCurrent,cloudCurrentDistance)]; // this frame's raw clouds
    [march setRenderPipelineState:cloudMarchPipeline];
    [march setVertexBytes:frame length:sizeof(frame) atIndex:0];[march setFragmentBytes:frame length:sizeof(frame) atIndex:0];
    [march setFragmentTexture:cloudHillsTexture atIndex:0];[march setFragmentTexture:cloudNoiseTexture atIndex:1];
    [march drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[march endEncoding];
    auto resolve=[command renderCommandEncoderWithDescriptor:into(cloudTargets[write],cloudDistances[write])]; // over the last frames', steadied
    [resolve setRenderPipelineState:cloudResolvePipeline];
    [resolve setVertexBytes:frame length:sizeof(frame) atIndex:0];[resolve setFragmentBytes:frame length:sizeof(frame) atIndex:0];
    [resolve setFragmentTexture:cloudCurrent atIndex:0];[resolve setFragmentTexture:cloudCurrentDistance atIndex:1];
    [resolve setFragmentTexture:cloudTargets[cloudTarget] atIndex:2];[resolve setFragmentTexture:cloudDistances[cloudTarget] atIndex:3];
    [resolve drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[resolve endEncoding];
    cloudFrameCommand=command;
    [command commit];
    cloudTarget=write;cloudHistoryValid=true;
    [enc setRenderPipelineState:cloudCompositePipeline];[enc setDepthStencilState:transparentDepthState];[enc setCullMode:MTLCullModeNone];
    [enc setVertexBytes:frame length:sizeof(frame) atIndex:0];[enc setFragmentBytes:frame length:sizeof(frame) atIndex:20];
    [enc setFragmentTexture:cloudTargets[write] atIndex:20];[enc setFragmentTexture:cloudDistances[write] atIndex:21]; // slots nothing else uses
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}
