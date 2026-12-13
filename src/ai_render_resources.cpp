// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_render_resources.hpp"
#include "renderer_vertex_buffer.hpp"
#include "binary.hpp"
#include <algorithm>

namespace bf {
AiLineRenderer::~AiLineRenderer(){if(block_)block_->release();}
AiCircleRenderer::~AiCircleRenderer(){if(block_)block_->release();}
AiRenderResources::AiRenderResources(std::function<RendererVertexBlockRuntime*()> source)
    :publishedRenderer_(std::move(source)){}
AiRenderResources::~AiRenderResources(){
    // Host fallback for allocations retained by a failed construction. Valid
    // original consumers delete their individual resources at their own phase.
    lines_.clear();circles_.clear();
}
RendererVertexBlockRuntime& AiRenderResources::renderer()const{
    demand(bool(publishedRenderer_),"AI render resources require the actual published renderer source");
    auto* owner=publishedRenderer_();
    demand(owner,"AI render resources require a published renderer");
    return *owner;
}
void AiRenderResources::initializeBlock(RendererVertexBlock*& retained,uint32_t count){
    renderer().beginBlockCluster("",0,0,"");
    retained=renderer().createVertexBlock(2,0x41,count);
    renderer().endBlockCluster();
}
AiLineRenderer* AiRenderResources::createLine(uint32_t count,uint8_t flag){
    auto owner=std::unique_ptr<AiLineRenderer>(new AiLineRenderer(count,flag));
    auto* result=owner.get();lines_.push_back(std::move(owner));
    initializeBlock(result->block_,count);result->complete_=true;
    return result;
}
AiCircleRenderer* AiRenderResources::createCircle(uint32_t count,uint8_t flag){
    auto owner=std::unique_ptr<AiCircleRenderer>(new AiCircleRenderer(count,flag));
    auto* result=owner.get();circles_.push_back(std::move(owner));
    initializeBlock(result->block_,count);result->complete_=true;
    return result;
}
void AiRenderResources::deleteLine(AiLineRenderer* resource){
    const auto at=std::find_if(lines_.begin(),lines_.end(),[&](const auto& item){return item.get()==resource;});
    demand(at!=lines_.end(),"AI line destruction requires its actual retained allocation");
    lines_.erase(at);
}
void AiRenderResources::deleteCircle(AiCircleRenderer* resource){
    const auto at=std::find_if(circles_.begin(),circles_.end(),[&](const auto& item){return item.get()==resource;});
    demand(at!=circles_.end(),"AI circle destruction requires its actual retained allocation");
    circles_.erase(at);
}
AiDebugRendererResources AiRenderResources::debugBindings(){
    return {
        [this](uint32_t count,uint8_t flag)->void*{return createLine(count,flag);},
        [this](uint32_t count,uint8_t flag)->void*{return createCircle(count,flag);},
        [this](void* owner){deleteLine(static_cast<AiLineRenderer*>(owner));},
        [this](void* owner){deleteCircle(static_cast<AiCircleRenderer*>(owner));}
    };
}
AiDebugRendererOwner::AiDebugRendererOwner(AiDebugRendererPublication& publication,AiRenderResources& resources)
    :publication_(publication),resources_(resources){
    try{
        state_=std::unique_ptr<AiDebugRendererState>(new AiDebugRendererState(resources_.debugBindings(),
            [this](AiDebugRendererState& state){constructing_=&state;publication_.current=this;}));
        constructing_=nullptr;
    }catch(...){
        // Native guard failure is not a recovered retail exception path. Do
        // not leave a dangling published object; concrete partial allocations
        // remain owned by resources_ until explicit host cleanup.
        if(publication_.current==this)publication_.current=nullptr;
        constructing_=nullptr;throw;
    }
}
AiDebugRendererOwner::~AiDebugRendererOwner(){
    if(!state_)return;
    if(state_->resetFailed()){
        // A native interrupted reset may contain retired pointer slots. Its
        // resource pool owns the remaining allocations; never replay D1.
        publication_.current=nullptr;state_.reset();return;
    }
    close();
}
void AiDebugRendererOwner::close(){
    demand(bool(state_),"AI debug close requires a complete retained owner");
    state_->destroy(resources_.debugBindings());
    publication_.current=nullptr; // Original base D1/D2 clears unconditionally.
    state_.reset();
}

AiRenderUtil::AiRenderUtil(AiRenderResources& resources):resources_(resources){}
AiRenderUtil::~AiRenderUtil(){releaseHostResources();}
int AiRenderUtil::initialize(){
    auto allocated=std::make_unique<AiRenderUtilData>();auto* data=allocated.get();
    allocations_.push_back(std::move(allocated));
    published_=data; // Original global store precedes the first block request.
    for(size_t i=0;i!=8;++i){
        retainedBlocks_.push_back(nullptr);
        auto& block=retainedBlocks_.back();
        resources_.initializeBlock(block,1024);
        if(block){
            demand(published_,"AIRenderUtil data disappeared before a block-slot write");
            published_->vertexBlocks[i]=block;
        }
    }
    demand(published_,"AIRenderUtil data disappeared before cursor initialization");
    published_->cursor=0;
    auto* circle=resources_.createCircle(10,0);retainedCircles_.push_back(circle);
    demand(published_,"AIRenderUtil data disappeared before circle publication");
    published_->circle=circle;
    auto* line=resources_.createLine(10,1);retainedLines_.push_back(line);
    demand(published_,"AIRenderUtil data disappeared before line publication");
    published_->line=line;
    published_->initializationReturned=true;
    return 1;
}
void AiRenderUtil::releaseHostResources(){
    // This is explicit native host ownership, not a recovered retail shutdown
    // or a call to add to AIMain::reset/destruction. Re-init never calls it.
    for(auto* line:retainedLines_)resources_.deleteLine(line);
    retainedLines_.clear();
    for(auto* circle:retainedCircles_)resources_.deleteCircle(circle);
    retainedCircles_.clear();
    for(auto* block:retainedBlocks_)if(block)block->release();
    retainedBlocks_.clear();
    published_=nullptr;allocations_.clear();
}
}
