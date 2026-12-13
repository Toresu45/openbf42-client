// SPDX-License-Identifier: GPL-3.0-or-later
// Tests the actual renderer's Metal depth states, clear primitive and MSAA
// attachments. Geometry below is a precision fixture, not invented gameplay.
static void auditRendererDepth(Renderer* r,NSString* prefix) {
    auto depth=[](bf::M4 p,float z){const auto v=p*simd::float4{0,0,z,1};return v.z/v.w;};
    unsigned projections=0,separated=0,collapsed=0;
    for(float aspect:{4.f/3,16.f/9})for(float fov:{.1f,.47f,1.f})for(float far:{200.f,1000.f,30000.f}) {
        const auto old=bf::projectionMatrix(aspect,fov,.05f,far),rev=bf::metalReversedProjectionMatrix(aspect,fov,.05f,far);
        bf::demand(std::abs(depth(rev,.05f)-1)<2e-6&&std::abs(depth(rev,far))<2e-6,"Reversed depth changed clip endpoints");
        float last=2;
        for(float z:{.05f,.1f,1.f,10.f,100.f,far}) {
            auto a=old*simd::float4{.3f,-.2f,z,1},b=rev*simd::float4{.3f,-.2f,z,1};
            bf::demand(a.x==b.x&&a.y==b.y&&a.w==b.w,"Depth representation changed image projection");
            bf::demand(depth(rev,z)<last,"Reversed depth lost front/back ordering");last=depth(rev,z);
        }
        bf::demand(depth(rev,.049f)>1&&depth(rev,far*1.01f)<0,"Reversed depth expanded clip volume");++projections;
    }
    const auto projection=bf::metalReversedProjectionMatrix(1,1,.05f,30000.f);
    const auto forward=bf::projectionMatrix(1,1,.05f,30000.f);
    for(float distance:{500.f,1000.f,5000.f,10000.f}) {
        if(depth(forward,distance)==depth(forward,distance+.01f))++collapsed;
        bf::demand(depth(projection,distance)>depth(projection,distance+.01f),"Distant centimeter surfaces collapsed");++separated;
    }
    bf::demand(collapsed>0,"Precision fixture no longer reproduces the old forward-depth loss");
    constexpr NSUInteger size=32;
    auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:size height:size mipmapped:NO];
    td.usage=MTLTextureUsageRenderTarget;td.storageMode=MTLStorageModeShared;
    id<MTLTexture> color=[r->device newTextureWithDescriptor:td];
    td.storageMode=MTLStorageModePrivate;td.sampleCount=r->worldSamples;
    if(r->worldSamples>1)td.textureType=MTLTextureType2DMultisample;
    id<MTLTexture> multisample=r->worldSamples>1?[r->device newTextureWithDescriptor:td]:nil;
    td.pixelFormat=MTLPixelFormatDepth32Float;
    id<MTLTexture> zbuffer=[r->device newTextureWithDescriptor:td];
    bf::demand(color&&zbuffer&&(r->worldSamples==1||multisample),"Depth audit attachment allocation failed");
    const simd::float4 red={1,0,0,1},green={0,1,0,1},blue={0,0,1,1};
    auto fixture=[&](unsigned test,float distance) {
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture=multisample?multisample:color;
        pass.colorAttachments[0].resolveTexture=multisample?color:nil;
        pass.colorAttachments[0].loadAction=MTLLoadActionClear;
        pass.colorAttachments[0].storeAction=multisample?MTLStoreActionMultisampleResolve:MTLStoreActionStore;
        pass.colorAttachments[0].clearColor=MTLClearColorMake(0,0,0,1);
        pass.depthAttachment.texture=zbuffer;pass.depthAttachment.loadAction=MTLLoadActionClear;
        pass.depthAttachment.clearDepth=bf::metalDepthClearValue;pass.depthAttachment.storeAction=MTLStoreActionDontCare;
        auto command=[r->queue commandBuffer];auto enc=[command renderCommandEncoderWithDescriptor:pass];
        [enc setCullMode:MTLCullModeNone];
        auto draw=[&](float z,simd::float4 tint,id<MTLDepthStencilState> state) {
            HudVertex triangle[3];const bf::V2 points[]={{-1,-1},{3,-1},{-1,3}};
            for(unsigned i=0;i<3;++i)triangle[i]={projection*simd::float4{points[i].x*z/projection.columns[0].x,points[i].y*z/projection.columns[1].y,z,1},tint};
            [enc setRenderPipelineState:r->crosshairPipeline];[enc setDepthStencilState:state];
            [enc setVertexBytes:triangle length:sizeof(triangle) atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        };
        switch(test) {
        case 0:draw(distance+.01f,red,r->depthState);draw(distance,green,r->depthState);break;
        case 1:draw(distance,green,r->depthState);draw(distance+.01f,red,r->depthState);break;
        case 2: // Water/particles/propellers test depth but do not write it.
            draw(1500,blue,r->depthState);draw(500,red,r->transparentDepthState);draw(1000,green,r->depthState);break;
        case 3:draw(500,green,r->depthState);draw(1000,red,r->transparentDepthState);break;
        case 4: // Actual in-pass world-to-hands clear, preserving color.
            draw(1,red,r->depthState);
            [enc setRenderPipelineState:r->clearDepthPipeline];[enc setDepthStencilState:r->clearDepthState];
            [enc setVertexBytes:depthClearTriangle length:sizeof(depthClearTriangle) atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            draw(1000,green,r->depthState);draw(1500,red,r->depthState);break;
        case 5:draw(1,red,r->depthState);draw(10000,green,r->skyDepthState);break; // HUD always visible.
        case 6:draw(1,red,r->skyDepthState);draw(1000,green,r->depthState);break; // Sky cannot occlude world.
        }
        [enc endEncoding];[command commit];[command waitUntilCompleted];
        bf::demand(command.status!=MTLCommandBufferStatusError,"Depth audit GPU command failed");
        uint8_t pixel[4];[color getBytes:pixel bytesPerRow:4 fromRegion:MTLRegionMake2D(size/2,size/2,1,1) mipmapLevel:0];
        bf::demand(pixel[0]<3&&pixel[1]>252&&pixel[2]<3,"Metal depth state/clear/order regression");
    };
    unsigned gpuCases=0;
    for(float distance:{500.f,1000.f,5000.f,10000.f})for(unsigned order=0;order<2;++order){fixture(order,distance);++gpuCases;}
    for(unsigned test=2;test<=6;++test){fixture(test,1000);++gpuCases;}
    [r snapshot:[prefix stringByAppendingString:@"-overview.png"] width:1280 height:900];
    std::ostringstream report;report<<"PASS native_depth projections="<<projections<<" preserved_xy_w=1 preserved_clip_volume=1 centimeter_pairs="<<separated
        <<" old_collapsed_pairs="<<collapsed<<" gpu_cases="<<gpuCases<<" samples="<<r->worldSamples
        <<" transparent_no_write=1 transparent_occlusion=1 first_person_clear=1 hud=1 sky_no_write=1 snapshot=1\n";
    std::ofstream output([[prefix stringByAppendingString:@".txt"] UTF8String]);output<<report.str();std::cout<<report.str();
}
