// SPDX-License-Identifier: GPL-3.0-or-later
#include "renderer_vertex_buffer.hpp"
#include "binary.hpp"
#include <algorithm>
#include <exception>

namespace bf {
RendererNativeVertexInfo originalRendererNativeVertexInfo(uint32_t f){
    RendererNativeVertexInfo out;
    auto add=[&](uint32_t source,uint32_t native,uint32_t bytes){
        if(f&source){out.format|=native;out.nativeStride+=bytes;out.engineStride+=bytes;}};
    add(1,2,12);add(4,4,16);
    add(0x200000,6,4);add(0x400000,8,8);add(0x800000,10,12);add(0x1000000,12,16);
    //25030c's bit29 branch adds FOUR to both strides. MemVertexBlock getStride
    // differs here (sixteen): using that separate helper would be incorrect.
    add(0x20000000,4,4);add(0x10,0x10,12);add(0x40,0x40,4);add(0x100,0x80,4);
    constexpr uint32_t masks[4][4]={{0x200,0x400,0x800,0x2000000},
        {0x1000,0x2000,0x4000,0x4000000},{0x8000,0x10000,0x20000,0x8000000},
        {0x40000,0x80000,0x100000,0x10000000}};
    uint32_t coordinates=0;
    for(unsigned group=0;group<4;++group){
        for(unsigned component=0;component<4;++component){
            if(!(f&masks[group][component]))continue;
            const uint32_t encoding[4]={3,0,1,2};
            out.format|=encoding[component]<<(16+2*group);
            out.nativeStride+=4*(component+1);out.engineStride+=4*(component+1);
            ++coordinates;break; // Original first set component wins per group.
        }
    }
    out.format|=coordinates<<8; // Four groups: original unreachable count5 log omitted.
    return out;
}
RendererVertexMapper::RendererVertexMapper(std::shared_ptr<void> device,uint32_t format,uint32_t flags)
    :vertexFormat_(format),blockFormat_(flags),device_(std::move(device)){}
RendererVertexBlock::RendererVertexBlock(RendererVertexBlockRuntime& runtime,uint32_t flags,uint32_t format,uint32_t count)
    :runtime_(runtime),vertices_(count),format_(format),blockFormat_(flags),info_(originalRendererNativeVertexInfo(format)),
    engineBytes_(count*info_.engineStride),nativeBytes_(count*info_.nativeStride){}
uint32_t RendererVertexBlock::addRef(){return ++references_;} //841f98 unsigned word add.
uint32_t RendererVertexBlock::release(){
    const uint32_t result=--references_;
    if(!result)runtime_.destroyBlock(this);
    return result;
}
const RendererVertexMapper& RendererVertexBlock::mapper()const{
    demand(mapper_,"Renderer vertex block has no actual mapped owner");return *mapper_;
}
struct RendererVertexBlockRuntime::Impl {
    struct Cluster {
        bool inProgress=false;
        std::vector<std::unique_ptr<RendererVertexMapper>> mappers;
        std::vector<RendererVertexBlock*> blocks;
    };
    std::shared_ptr<void> device;
    std::unique_ptr<Cluster> defaultCluster;
    Cluster* current=nullptr;
    bool inProgress=false,staticAllocationPending=false;
    uint32_t dynamicBlocks=0;
    explicit Impl(std::shared_ptr<void> d):device(std::move(d)){}
};
RendererVertexBlockRuntime::RendererVertexBlockRuntime(std::shared_ptr<void> device)
    :impl_(std::make_unique<Impl>(std::move(device))){}
RendererVertexBlockRuntime::~RendererVertexBlockRuntime(){
    // This is only native-host allocation cleanup, not the retail manager's
    // ResourceManager/renderer shutdown. Preserve the borrowed lifetime rule.
    if(liveBlockCount())std::terminate();
}
void RendererVertexBlockRuntime::beginBlockCluster(const std::string& name,uint32_t staticVertexBytes,
    uint32_t staticIndexBytes,const std::string& allocationPath){
    impl_->inProgress=true; //24faa0 writes before its name/map lookup.
    demand(name.empty(),"Named renderer clusters require their original resource-manager lifetime");
    // The original unnamed branch ignores all three supplied values, reusing
    // the default cluster or constructing it with empty/0/0/empty arguments.
    (void)staticVertexBytes;(void)staticIndexBytes;(void)allocationPath;
    if(!impl_->defaultCluster)impl_->defaultCluster=std::make_unique<Impl::Cluster>();
    impl_->current=impl_->defaultCluster.get();impl_->current->inProgress=true;
}
RendererVertexBlock* RendererVertexBlockRuntime::createVertexBlock(uint32_t flags,uint32_t format,uint32_t count){
    //24fe10 logs then returns null outside beginBlockCluster, without creating
    // a block. Missing actual current cluster after a prior mutation is distinct.
    if(!impl_->inProgress)return nullptr;
    demand(impl_->current,"Renderer vertex creation reached a null actual current cluster");
    demand(flags==2,"Only the recovered dynamic PCDX8VertexBlock creation branch is admitted");
    auto& cluster=*impl_->current;
    auto* block=new RendererVertexBlock(*this,flags,format,count);++impl_->dynamicBlocks;
    RendererVertexMapper* selected=nullptr;
    //getVertexBlockMapper follows its format-keyed list and rejects allocated
    //mappers. For exact dynamic flags2 it skips the free-byte calculation and
    //returns the first matching unallocated mapper regardless of vertex count.
    for(const auto& candidate:cluster.mappers){
        if(candidate->vertexFormat_==format&&!candidate->nativeBufferAllocated()&&candidate->blockFormat_==flags){
            selected=candidate.get();break;
        }
    }
    std::unique_ptr<RendererVertexMapper> created;
    if(!selected){
        created.reset(new RendererVertexMapper(impl_->device,format,flags));selected=created.get();
    }
    //mapVertexBlock dynamic branch does not assign ranges, reserve bytes,
    //allocate engine storage or create a device buffer. setMapper does not
    //AddRef: its secondary-interface query returns this+4 without a new owner.
    block->mapper_=selected;selected->blocks_.push_back(block);
    if(created)cluster.mappers.push_back(std::move(created));
    cluster.blocks.push_back(block);
    //flags&5 is false, so the manager's static-allocation flag stays unchanged.
    return block;
}
uint32_t RendererVertexBlockRuntime::endBlockCluster(){
    demand(impl_->current,"Renderer endBlockCluster reached a null actual current cluster");
    impl_->current->inProgress=false;impl_->current=nullptr;impl_->inProgress=false;return 0;
}
void RendererVertexBlockRuntime::destroyBlock(RendererVertexBlock* block){
    demand(block && &block->runtime_==this,"Vertex block release selected another manager");
    if(block->mapper_){
        auto& mapper=*block->mapper_;
        const auto found=std::find(mapper.blocks_.begin(),mapper.blocks_.end(),block);
        if(found!=mapper.blocks_.end()){
            mapper.blocks_.erase(found);
            //242f4c subtracts native size unconditionally, including dynamic
            //blocks whose map branch never added it. Retain 32-bit wrap.
            mapper.usageBytes_-=block->nativeBytes_;
            auto& cluster=*impl_->defaultCluster;
            const auto member=std::find(cluster.blocks.begin(),cluster.blocks.end(),block);
            if(member!=cluster.blocks.end())cluster.blocks.erase(member);
            if(cluster.blocks.empty()){
                if(impl_->current==&cluster)impl_->current=nullptr;
                //removeCluster24f9fc searches only the NAMED map. The default
                //cluster and its mapper remain owned, with in-progress unchanged.
            }
        }
    }
    // Engine-format storage is still null on this admitted startup path.
    --impl_->dynamicBlocks;delete block;
}
bool RendererVertexBlockRuntime::inProgress()const{return impl_->inProgress;}
bool RendererVertexBlockRuntime::currentClusterPresent()const{return impl_->current!=nullptr;}
bool RendererVertexBlockRuntime::defaultClusterInProgress()const{return impl_->defaultCluster&&impl_->defaultCluster->inProgress;}
size_t RendererVertexBlockRuntime::clusterCount()const{return impl_->defaultCluster?1:0;}
size_t RendererVertexBlockRuntime::mapperCount()const{return impl_->defaultCluster?impl_->defaultCluster->mappers.size():0;}
size_t RendererVertexBlockRuntime::liveBlockCount()const{return impl_->defaultCluster?impl_->defaultCluster->blocks.size():0;}
uint32_t RendererVertexBlockRuntime::dynamicBlockCount()const{return impl_->dynamicBlocks;}
bool RendererVertexBlockRuntime::staticAllocationPending()const{return impl_->staticAllocationPending;}
const std::shared_ptr<void>& RendererVertexBlockRuntime::deviceOwner()const{return impl_->device;}
}
