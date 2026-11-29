// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit native presentation fixtures: messages are inserted into the
// recovered category1/0 lists; no retail runtime or gameplay event is claimed.
static void auditMenuReadability(Renderer* r,NSString* prefix) {
    auto path=[&](const char* name){return [prefix stringByAppendingFormat:@"-%s.png",name];};
    [r visitVehicle:std::string("willy")];
    bf::demand(r->jeepWorld&&r->physicsPreview&&r->previewProblem.empty(),"Native menu readability setup failed");
    r->jeepWorld->step(*r->physicsPreview,{});[r updateSpawnMenu:0];[r updateRadioMenu:0];
    bf::demand(!r->spawnMenu.visible,"Readability fixture requires living closed menu");
    r->conquestMessages.clear();r->conquestMessages.gameInfo("Status message readability",2);
    r->conquestMessages.radio("Radio message readability",1);
    // Direct Metal readback distinguishes final RGB from PNG/display alpha
    // handling. Only the original menu pass is drawn over each fixture color.
    auto pixels=[&](double background){
        const NSUInteger width=800,height=600;
        auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:width height:height mipmapped:NO];
        td.usage=MTLTextureUsageRenderTarget;td.storageMode=MTLStorageModeShared;auto color=[r->device newTextureWithDescriptor:td];
        td.pixelFormat=MTLPixelFormatDepth32Float;td.storageMode=MTLStorageModePrivate;auto depth=[r->device newTextureWithDescriptor:td];
        bf::demand(color&&depth,"Native readability texture allocation failed");
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];pass.colorAttachments[0].texture=color;
        pass.colorAttachments[0].loadAction=MTLLoadActionClear;pass.colorAttachments[0].storeAction=MTLStoreActionStore;
        pass.colorAttachments[0].clearColor=MTLClearColorMake(background,background,background,1);
        pass.depthAttachment.texture=depth;pass.depthAttachment.loadAction=MTLLoadActionClear;
        pass.depthAttachment.storeAction=MTLStoreActionDontCare;pass.depthAttachment.clearDepth=bf::metalDepthClearValue;
        auto command=[r->queue commandBuffer];auto encoder=[command renderCommandEncoderWithDescriptor:pass];
        [r encodeMenu:encoder width:width height:height forward:bf::V3{0,0,1}];[encoder endEncoding];[command commit];[command waitUntilCompleted];
        bf::demand(command.status!=MTLCommandBufferStatusError,"Native menu render command failed");
        std::vector<uint8_t> result(width*height*4);[color getBytes:result.data() bytesPerRow:width*4 fromRegion:MTLRegionMake2D(0,0,width,height) mipmapLevel:0];return result;
    };
    auto black=pixels(0),white=pixels(1);size_t foreground=0,edges=0,partialGlyphs=0;
    // Recovered rows5/8 lie in this original Chat subtree; map/health/radio
    // artwork is outside this crop. Authored foreground colors are unchanged.
    for(unsigned y=130;y<225;++y)for(unsigned x=35;x<300;++x){const size_t p=(y*800+x)*4;
        bool same=true;for(unsigned c=0;c<3;++c)same&=black[p+c]==white[p+c];
        if(!same)continue;
        const auto& allied=r->conquestRoundText.messageColors[2];const auto& axis=r->conquestRoundText.messageColors[1];
        auto colorMatches=[&](const auto& rgb){for(unsigned c=0;c<3;++c)if(std::abs(int(white[p+c])-int(std::lround(rgb[c]*255)))>1)return false;return true;};
        if(colorMatches(allied)||colorMatches(axis)){++foreground;partialGlyphs+=white[p+3]>0&&white[p+3]<255;}
        else if(white[p]==0&&white[p+1]==0&&white[p+2]==0)++edges;
    }
    bf::demand(foreground>100&&partialGlyphs>10&&edges>100,"Original chat no-blend glyphs/black outline are not background-independent");
    [r snapshot:path("status") width:1280 height:900];
    const auto frames=r->jeepWorld->frames();const auto clock=r->conquestMessages.clock();auto numbers=r->radioMenuNumbers;
    [r snapshot:path("status-repeat") width:1280 height:900];
    bf::demand(frames==r->jeepWorld->frames(),"Status snapshots advanced world frames");
    bf::demand(clock==r->conquestMessages.clock(),"Status snapshots advanced message clock");
    bf::demand(numbers==r->radioMenuNumbers,"Status snapshots changed radio numbers");
    const auto changed=presentationPixelDifference(path("status"),path("status-repeat"));
    std::cout<<"status_repeat_changed_pixels="<<changed<<'\n';
    // The terrain pixel at (766,389) can round red76/77 between identical
    // Metal draws on this GPU. Keep state checks exact and allow one RGB
    // quantization unit; the direct menu black/white readback above is exact.
    bf::demand(presentationPixelDifference(path("status"),path("status-repeat"),1)==0,"Status snapshots changed pixels beyond RGB quantization without a tick");
    r->gameplayMap.fullscreen=true;[r updateSpawnMenu:1];[r updateRadioMenu:0];
    // Paint the settled expanded state, after the recovered prior-map binding
    // crosses its next update boundary (also hides the capture-point strip).
    [r updateRadioMenu:0];
    bf::demand(r->radioControls.showIcons&&!r->radioMenuProfile.paint([r radioMenuView]).draws.empty(),"Original ordinary enlarged-map radio overlay was hidden");
    [r snapshot:path("expanded-radio") width:1920 height:1080];
    [r menuEnter];[r updateSpawnMenu:1];
    bf::demand(r->spawnMenu.visible&&r->spawnMap.panelReady(),"Native kit/spawn panel did not expand");
    [r finishMenuFrame];
    bf::demand(!r->radioControls.showIcons&&r->radioMenuProfile.paint([r radioMenuView]).draws.empty(),"Original late spawn hide failed");
    auto menu=[r menuFrame];bool footer=false,suicide=false,resume=false;
    for(const auto& draw:menu.draws)if(draw.rectangle==std::array<float,4>{280,550,512,64})footer=true;
    for(const auto& button:menu.buttons){
        if(button.action=="Suicide/Suicide")suicide=button.rectangle==std::array<float,4>{330,557,109,25};
        if(button.action=="Kit/DoneSpawnInterface")resume=button.rectangle==std::array<float,4>{630,557,109,25};
    }
    bf::demand(footer&&suicide&&resume&&r->spawnMap.position().x==280&&r->spawnMap.size().x==512,"Original footer/map parent alignment failed");
    [r snapshot:path("spawn-footer-4x3") width:1280 height:960];[r snapshot:path("spawn-footer-wide") width:1920 height:1080];
    std::cout<<"PASS native_menu_readability opaque_foreground="<<foreground<<" alpha_tested_partial_texels="<<partialGlyphs<<" black_edges="<<edges
        <<" background_independent=1 original_map_radio_overlap=1 spawn_late_hide=1 footer_parent_transform=30 read_only_snapshots=1\n";
}
