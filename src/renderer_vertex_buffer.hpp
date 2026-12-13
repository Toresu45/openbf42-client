// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace bf {
// DX8BlockManager25030c, not the different MemVertexBlock getStride helper.
struct RendererNativeVertexInfo {uint32_t format=0,nativeStride=0,engineStride=0;};
RendererNativeVertexInfo originalRendererNativeVertexInfo(uint32_t engineFormat);
class RendererVertexBlockRuntime;
class RendererVertexBlock;
class RendererVertexMapper {
    friend class RendererVertexBlockRuntime;
    friend class RendererVertexBlock;
    uint32_t vertexFormat_,blockFormat_,usageBytes_=0,systemUsageBytes_=0;
    uint32_t systemAllocationBytes_=0,allocationBytes_=0x80000;
    bool byte48_=false,byte49_=true;
    std::shared_ptr<void> device_;
    std::vector<RendererVertexBlock*> blocks_;
    RendererVertexMapper(std::shared_ptr<void>,uint32_t vertexFormat,uint32_t blockFormat);
public:
    uint32_t vertexFormat()const{return vertexFormat_;}
    uint32_t blockFormat()const{return blockFormat_;}
    uint32_t usageBytes()const{return usageBytes_;}
    uint32_t systemUsageBytes()const{return systemUsageBytes_;}
    uint32_t allocationBytes()const{return allocationBytes_;}
    uint32_t systemAllocationBytes()const{return systemAllocationBytes_;}
    bool nativeBufferAllocated()const{return false;} // Deferred ctor/map branch.
    bool systemBufferAllocated()const{return false;}
    bool field48()const{return byte48_;}
    bool field49()const{return byte49_;}
    const auto& blocks()const{return blocks_;}
    const auto& deviceOwner()const{return device_;}
};
// Actual PCDX8VertexBlock metadata, initial reference count1, with deferred
// backing storage. Caller releases each obtained reference; its runtime must
// outlive it. No MemVertexBlock, heap vertex bytes or GPU success is substituted.
class RendererVertexBlock {
    friend class RendererVertexBlockRuntime;
    RendererVertexBlockRuntime& runtime_;
    RendererVertexMapper* mapper_=nullptr;
    uint32_t references_=1,vertices_,format_,blockFormat_,start_=0,end_=0;
    RendererNativeVertexInfo info_;
    uint32_t engineBytes_,nativeBytes_;
    bool baseByte_=false,byte34_=true;
    RendererVertexBlock(RendererVertexBlockRuntime&,uint32_t,uint32_t,uint32_t);
    ~RendererVertexBlock()=default;
public:
    RendererVertexBlock(const RendererVertexBlock&)=delete;
    uint32_t addRef();
    uint32_t release();
    uint32_t referenceCount()const{return references_;}
    uint32_t vertexFormat()const{return format_;}
    uint32_t blockFormat()const{return blockFormat_;}
    uint32_t vertexCount()const{return vertices_;}
    uint32_t vertexStride()const{return info_.engineStride;}
    uint32_t sizeBytes()const{return engineBytes_;}
    uint32_t nativeVertexFormat()const{return info_.format;}
    uint32_t nativeVertexStride()const{return info_.nativeStride;}
    uint32_t nativeSizeBytes()const{return nativeBytes_;}
    uint32_t startIndex()const{return start_;}
    uint32_t endIndex()const{return end_;}
    bool nativeBufferAllocated()const{return false;}
    bool engineStorageAllocated()const{return false;}
    bool field0c()const{return baseByte_;}
    bool field34()const{return byte34_;}
    const RendererVertexMapper& mapper()const;
};
// Concrete recovered renderer+BlockManager creation subgroup. The explicit
// actualDevice retains an existing native device; nullptr is ONLY an established
// pre-device checkpoint. No default or fake device is created. This is not the
// full renderer, and does not implement lock/draw/validate/device allocation.
// This slice admits the unnamed cluster and exact dynamic flags2 branch. Other
// cluster/backend paths guard before they can claim a completed allocation.
class RendererVertexBlockRuntime {
    friend class RendererVertexBlock;
    struct Impl;std::unique_ptr<Impl> impl_;
    void destroyBlock(RendererVertexBlock*);
public:
    explicit RendererVertexBlockRuntime(std::shared_ptr<void> actualDevice);
    // Native host teardown only: callers must release blocks first. The retail
    // cluster destructor also removes its ResourceManager registration, which
    // is a separate unresolved shutdown dependency, not a no-op callback here.
    ~RendererVertexBlockRuntime();
    RendererVertexBlockRuntime(const RendererVertexBlockRuntime&)=delete;
    void beginBlockCluster(const std::string& name,uint32_t staticVertexBytes,
        uint32_t staticIndexBytes,const std::string& allocationPath);
    RendererVertexBlock* createVertexBlock(uint32_t flags,uint32_t format,uint32_t count);
    uint32_t endBlockCluster();
    bool inProgress()const;
    bool currentClusterPresent()const;
    bool defaultClusterInProgress()const;
    size_t clusterCount()const;
    size_t mapperCount()const;
    size_t liveBlockCount()const;
    uint32_t dynamicBlockCount()const;
    bool staticAllocationPending()const;
    const std::shared_ptr<void>& deviceOwner()const;
};
}
