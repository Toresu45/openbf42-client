// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_view_runtime.hpp"
#include "player_construction.hpp"
#include "binary.hpp"
namespace bf {
const EngineClassInfo* EngineClassRegistry::find(uint32_t id)const{
    for(const auto& item:classes_)if(item.id==id)return &item;return nullptr;
}
const EngineClassInfo* EngineClassRegistry::find(const std::string& name)const{
    for(const auto& item:classes_){demand(bool(equals_),"Class lookup requires actual equalsIgnoreCase");if(equals_(item.name,name))return &item;}return nullptr;
}
void EngineClassRegistry::appendClassDeclarations(const void* server,const std::vector<EngineClassDeclaration>& declarations){
    demand(server,"Class declaration phase requires its actual module owner");
    for(const auto& declaration:declarations){
        EngineClassInfo info;static_cast<EngineClassDeclaration&>(info)=declaration;info.server=server;
        // Retail duplicate checks overwrite the same output ClassInfo before
        // append. They log and continue; neither a unique map nor last-wins.
        if(const auto* old=find(declaration.id)){info=*old;diagnostics_.push_back("Duplicate class ID");}
        if(const auto* old=find(declaration.name)){info=*old;diagnostics_.push_back("Duplicate class name");}
        classes_.push_back(std::move(info));
    }
}
std::vector<EngineClassDeclaration> RendererMiscModule::originalClassList(){
    // MiscModule249550 registers these classes, in this order. The separate
    // rend::Module255390 class list is empty; it supplies singletons instead.
    return {{0x0b02c400,"dice.ref2.rend.RenderView.Standard",0x8427e8},
        {0x26a489fb,"dice.ref2.rend.IndexBlock.Memory",0x84275c},
        {0xbfc82d9d,"dice.ref2.rend.VertexBlock.Memory",0x8426d0}};
}
PlayerRenderViewRuntime::Allocation& PlayerRenderViewRuntime::owned(PlayerRenderView* view){
    demand(view,"RenderView reference operation dereferences null");
    for(auto& item:allocations_)if(item.view.get()==view){demand(!item.retired,"RenderView reference operation reached released allocation");return item;}
    throw std::runtime_error("RenderView reference operation requires a live admitted factory allocation");
}
PlayerRenderView* PlayerRenderViewRuntime::create(uint32_t cid,uint32_t iid,const void* outer){
    const auto* info=classes_.find(cid);if(!info)return nullptr;
    demand(info->factoryAddress==0x8427e8,"Registered renderer factory is not yet implemented");
    if(outer)return nullptr;
    auto view=std::make_unique<PlayerRenderView>(shared_);
    //8428b0 compares integer interface IDs, despite misleading float pseudocode.
    if(iid!=1&&iid!=interfaceId)return nullptr; // failed query releases new ref1.
    auto* result=view.get();allocations_.push_back({std::move(view),1});return result;
}
uint32_t PlayerRenderViewRuntime::addRef(PlayerRenderView* view){return ++owned(view).references;}
uint32_t PlayerRenderViewRuntime::release(PlayerRenderView* view){
    auto& allocation=owned(view);const auto count=--allocation.references;
    // Keep native backing storage until owner teardown so reached stale-pointer
    // accesses can be guarded. It no longer counts as a live original object.
    if(!count)allocation.retired=true;return count;
}
size_t PlayerRenderViewRuntime::liveAllocations()const{
    size_t count=0;for(const auto& item:allocations_)count+=!item.retired;return count;
}
void PlayerRenderViewRuntime::createCurrentSingleton(uint32_t cid,uint32_t iid){
    if(current_)release(current_);
    current_=create(cid,iid,nullptr);
    // Original next looks up class name for diagnostics. This is an actual
    // registry lookup; it neither changes selected view nor creates fallback.
    classes_.find(cid);
}
const PlayerRenderView& PlayerRenderViewRuntime::currentView()const{
    demand(current_,"Current RenderView has not been published");
    for(const auto& item:allocations_)if(item.view.get()==current_)demand(!item.retired,"Current RenderView was released before failed publication");
    return *current_;
}
void PlayerRenderViewRuntime::setCurrentFieldOfView(float value){
    const_cast<PlayerRenderView&>(currentView()).setFieldOfView(value);
}
void PlayerRenderViewRuntime::selectPlayerView(const PlayerConstruction& player,const PlayerRenderView* saved,uint8_t renderSetupFlag){
    current_=player.renderView();
    demand(!renderSetupFlag,"renderWorld nonzero setup flag requires original intervening5c7444 consumer");
    demand(current_,"renderWorld dereferences absent player RenderView after selection");
    if(!current_->playerDefinedFovEnabled()){
        demand(saved,"renderWorld requires its actual saved RenderView");current_->setFieldOfView(saved->fieldOfView());
    }
}
}
