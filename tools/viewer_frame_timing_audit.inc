// Native port performance diagnostic. Fixed display/input samples isolate CPU
// work; these are not original-game timings or an interactive FPS claim.
static void auditFrameTiming(Renderer* renderer,NSString* output) {
    [renderer togglePhysicsPreview];
    bf::demand(renderer->physicsPreview&&renderer->jeepWorld&&renderer->previewProblem.empty(),"Frame timing setup failed");
    renderer->focused=true;renderer->mouseCaptured=true;
    auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:1280 height:900 mipmapped:NO];
    td.usage=MTLTextureUsageRenderTarget;td.storageMode=MTLStorageModePrivate;
    auto color=[renderer->device newTextureWithDescriptor:td];td.pixelFormat=MTLPixelFormatDepth32Float;
    auto depth=[renderer->device newTextureWithDescriptor:td];
    bf::demand(color&&depth,"Frame timing texture allocation failed");
    auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture=color;pass.colorAttachments[0].loadAction=MTLLoadActionClear;
    pass.colorAttachments[0].storeAction=MTLStoreActionStore;
    pass.depthAttachment.texture=depth;pass.depthAttachment.loadAction=MTLLoadActionClear;pass.depthAttachment.clearDepth=bf::metalDepthClearValue;
    std::array<std::vector<double>,5> samples;
    using Clock=std::chrono::steady_clock;
    auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    for(unsigned frame=0;frame<240;++frame){@autoreleasepool {
        auto begin=Clock::now();renderer->previous=begin-std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0/60));
        [renderer updateMovement];auto simulated=Clock::now();
        [renderer updateSoldierModels];[renderer updateVehicleTracks];[renderer updateCanopyModels];auto animated=Clock::now();
        auto command=[renderer->queue commandBuffer];auto encoder=[command renderCommandEncoderWithDescriptor:pass];
        [renderer encode:encoder width:1280 height:900];[encoder endEncoding];[command commit];auto encoded=Clock::now();
        renderer->jeepWorld->finishCameraFrame(1.f/60);renderer->physicsPreview->finishAnimationFrame();
        [renderer finishSoldierModelFrame];renderer->jeepWorld->finishSoldierWeaponFrame(1.f/60);
        [command waitUntilCompleted];
        bf::demand(command.status!=MTLCommandBufferStatusError&&renderer->previewProblem.empty()&&renderer->physicsPreview->stoppedReason().empty(),"Frame timing runtime failure");
        if(frame>=60){samples[0].push_back(ms(begin,simulated));samples[1].push_back(ms(simulated,animated));
            samples[2].push_back(ms(animated,encoded));samples[3].push_back(ms(begin,encoded));
            samples[4].push_back(1000*(command.GPUEndTime-command.GPUStartTime));}
    }}
    std::ofstream out(output.UTF8String);bf::demand(bool(out),"Cannot write frame timing report");
    out<<"{\"width\":1280,\"height\":900,\"warmup\":60,\"samples\":180,\"fixed_display_hz\":60,\"phases_ms\":{";
    const char* names[]={"simulation_audio","visual_upload","encode","cpu_total","gpu"};
    for(unsigned i=0;i<samples.size();++i){auto& s=samples[i];std::sort(s.begin(),s.end());
        const double median=s[s.size()/2],p95=s[size_t(.95*(s.size()-1))],maximum=s.back();
        if(i)out<<',';out<<'"'<<names[i]<<"\":{\"median\":"<<median<<",\"p95\":"<<p95<<",\"maximum\":"<<maximum<<'}';
        std::cout<<"FRAME_TIMING "<<names[i]<<" median_ms="<<median<<" p95_ms="<<p95<<" max_ms="<<maximum<<'\n';}
    out<<"}}\n";std::cout<<"PASS native frame timing diagnostic (fixed samples, no PNG encoding in timed frames)\n";
}
