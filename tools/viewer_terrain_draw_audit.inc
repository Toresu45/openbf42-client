// SPDX-License-Identifier: GPL-3.0-or-later
static void auditTerrainDraws(Renderer* renderer,NSString* output){
    const auto saved=renderer->snapshotCamera;
    const float extent=renderer->extent,water=renderer->sea;
    const auto ground=renderer->terrain.heightAt(extent*.53f,extent*.51f);
    auto compare=[&](NSString* label,bf::V3 eye,bf::V3 direction,NSUInteger width,NSUInteger height){
        renderer->snapshotCamera=bf::originalRigidInverse(bf::viewMatrix(eye,eye+direction));
        auto prefix=[output.stringByDeletingPathExtension stringByAppendingString:label];
        auto reference=[prefix stringByAppendingString:@"-all.png"],clipped=[prefix stringByAppendingString:@"-visible.png"];
        constexpr unsigned warmup=4,count=16;
        std::array<std::array<double,count>,2> gpu{},cpu{};
        for(unsigned sample=0;sample<warmup+count;++sample)for(unsigned pass=0;pass<2;++pass){@autoreleasepool {
            const auto all=(sample+pass)%2;
            renderer->auditDisableSurfaceCulling=all;
            NSString* capture=sample==0?(all?reference:clipped):nil;
            [renderer snapshot:capture width:width height:height worldOnly:YES];
            if(sample>=warmup){
                gpu[all][sample-warmup]=renderer->snapshotGpuSeconds*1000;
                cpu[all][sample-warmup]=renderer->snapshotEncodeSeconds*1000;
            }
        }}
        renderer->auditDisableSurfaceCulling=false;
        auto a=[NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:reference]];
        auto b=[NSBitmapImageRep imageRepWithData:[NSData dataWithContentsOfFile:clipped]];
        bf::demand(a&&b&&a.bytesPerRow==b.bytesPerRow&&a.pixelsHigh==b.pixelsHigh&&
            !std::memcmp(a.bitmapData,b.bitmapData,a.bytesPerRow*a.pixelsHigh),"Surface clipping changed visible pixels");
        bf::demand(renderer->terrainTrianglesDrawn<renderer->terrainTrianglesAvailable,"View did not omit terrain outside the clip volume");
        for(auto& times:gpu)std::sort(times.begin(),times.end());
        for(auto& times:cpu)std::sort(times.begin(),times.end());
        std::cout<<"Surface draw "<<label.UTF8String<<": identical pixels, terrain "
            <<renderer->terrainTrianglesDrawn<<"/"<<renderer->terrainTrianglesAvailable
            <<" triangles, water "<<renderer->waterCellsDrawn<<"/"<<renderer->waterCellsAvailable
            <<" cells, GPU median (visible/all) "<<gpu[0][count/2]<<"/"<<gpu[1][count/2]
            <<" ms, CPU encoding median "<<cpu[0][count/2]<<"/"<<cpu[1][count/2]<<" ms"<<std::endl;
    };
    compare(@"-ground",bf::V3{extent*.53f,ground+2,extent*.51f},bf::V3{.6f,-.03f,1},960,720);
    compare(@"-airfield",bf::V3{extent*.45f,ground+160,extent*.41f},bf::V3{.8f,-.45f,1},1280,720);
    compare(@"-edge",bf::V3{extent-3.f,water+12,extent*.36f},bf::V3{1,-.08f,.1f},1280,640);
    compare(@"-wrapped",bf::V3{-32,water+55,extent+19},bf::V3{-.8f,-.2f,.7f},960,640);
    // A mod camera can select a 90-degree angle. At 2:1 this previously
    // requested millions of periodic copies and aborted the world draw.
    if(!renderer->remoteWorld){
        const auto ordinary=renderer->startupWorldFieldOfView;
        renderer->startupWorldFieldOfView=1.5707963f;
        compare(@"-wide",bf::V3{extent-2,water+90,extent*.36f},bf::V3{1,-.2f,.2f},1280,640);
        renderer->startupWorldFieldOfView=ordinary;
    }
    renderer->snapshotCamera=saved;
}
