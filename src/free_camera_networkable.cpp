// SPDX-License-Identifier: GPL-3.0-or-later
#include "free_camera_networkable.hpp"
#include "network_ghost.hpp"
#include "networkable_info.hpp"
#include "skeletal_animation.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
struct Pool {
    struct Chunk {
        std::unique_ptr<uint8_t[]> bytes;
        std::vector<size_t> next;
        size_t head=0,used=0;
    };
    size_t block,capacity;std::vector<std::unique_ptr<Chunk>> chunks;
    Pool(uint32_t requested,uint32_t total){
        // MemoryPool::init394300 rounds block to4, then signed-divides total.
        const uint32_t rounded=(requested&~3u)+(requested%4?4u:0u);
        demand(rounded&&rounded<=INT32_MAX&&total<=INT32_MAX,
            "Native guard: original memory-pool signed size/division outside admitted range");
        block=rounded;capacity=total/rounded;
        demand(capacity>0,"Native guard: original memory pool has no usable blocks");
    }
    uint8_t* allocate(size_t requested){
        // Original ignores requested once in the pool. Reject an actual
        // undersized configured block instead of permitting host corruption.
        demand(requested<=block,"Native guard: configured original pool block is smaller than allocation");
        size_t index=0;while(index<chunks.size()&&chunks[index]->used==capacity)++index;
        if(index==chunks.size()){
            auto chunk=std::make_unique<Chunk>();chunk->bytes.reset(new uint8_t[capacity*block]);
            chunk->next.resize(capacity);for(size_t i=0;i<capacity;++i)chunk->next[i]=i+1;
            chunks.push_back(std::move(chunk));
        }
        auto& chunk=*chunks[index];demand(chunk.head<capacity,"Native guard: original pool free head is corrupt");
        const size_t slot=chunk.head;chunk.head=chunk.next[slot];++chunk.used;
        return chunk.bytes.get()+slot*block;
    }
    bool release(uint8_t* value){
        const auto pointer=reinterpret_cast<uintptr_t>(value);
        for(auto& owned:chunks){auto& chunk=*owned;const auto first=reinterpret_cast<uintptr_t>(chunk.bytes.get());
            if(pointer<first||pointer>=first+capacity*block)continue;
            demand((pointer-first)%block==0&&chunk.used,"Native guard: invalid original pool release");
            const size_t slot=(pointer-first)/block;chunk.next[slot]=chunk.head;chunk.head=slot;--chunk.used;return true;
        }
        return false;
    }
};
uint32_t floatBits(float value){uint32_t bits;std::memcpy(&bits,&value,sizeof bits);return bits;}
}
struct FreeCameraNetworkMemory::Impl {
    const PlayerNetworkMemoryState& source;
    Pool objects,updates{0x900,0x120000};
    // This map retains original allocations independently of component host
    // metadata, including the original leaked old baseline on repeated init.
    struct Allocation {bool update=false,pooled=false;std::unique_ptr<uint8_t[]> heap;};
    std::map<uint8_t*,Allocation> allocated;
    explicit Impl(const PlayerNetworkMemoryState& value):source(value),objects(value.blockSize,uint32_t(value.blockSize<<11)){}
    uint8_t* allocateObject(size_t size){
        Allocation a;a.pooled=source.blockSize>size;uint8_t* result;
        if(a.pooled)result=objects.allocate(size);
        else{a.heap.reset(new uint8_t[size]);result=a.heap.get();}
        demand(allocated.emplace(result,std::move(a)).second,"Original object-pool allocation is already live");return result;
    }
    uint8_t* allocateUpdate(size_t requested){
        auto* result=updates.allocate(requested);Allocation a;a.update=true;a.pooled=true;
        demand(allocated.emplace(result,std::move(a)).second,"Original update-pool allocation is already live");return result;
    }
    void releaseUpdate(uint8_t* value){
        auto found=allocated.find(value);demand(found!=allocated.end()&&found->second.update,"Missing actual update-pool allocation");
        demand(updates.release(value),"Original update pointer is outside its actual pool");allocated.erase(found);
    }
    void releaseObject(uint8_t* value,bool usePool){
        auto found=allocated.find(value);demand(found!=allocated.end()&&!found->second.update,"Missing actual networkable object allocation");
        if(usePool){
            const bool accepted=objects.release(value);
            // MemoryPool::free uses heap free when tryFree returns false.
            demand(accepted==found->second.pooled,"Original object-pool ownership changed before release");
        }else demand(!found->second.pooled,"Native guard: original deleting destructor would heap-free a pooled object");
        allocated.erase(found);
    }
    size_t count(bool update)const{size_t result=0;for(const auto& entry:allocated)if(entry.second.update==update)++result;return result;}
};
uint8_t* FreeCameraNetworkMemory::allocateUpdate(size_t size){return impl_->allocateUpdate(size);}
void FreeCameraNetworkMemory::releaseUpdate(uint8_t* pointer){impl_->releaseUpdate(pointer);}
uint8_t* FreeCameraNetworkMemory::allocateObject(size_t size){return impl_->allocateObject(size);}
void FreeCameraNetworkMemory::releaseObject(uint8_t* pointer,bool pooled){impl_->releaseObject(pointer,pooled);}
FreeCameraNetworkMemory::FreeCameraNetworkMemory(const PlayerNetworkMemoryState& source):impl_(std::make_unique<Impl>(source)){}
FreeCameraNetworkMemory::~FreeCameraNetworkMemory()=default;
uint32_t FreeCameraNetworkMemory::currentBlockSize()const{return impl_->source.blockSize;}
size_t FreeCameraNetworkMemory::objectBlockSize()const{return impl_->objects.block;}
size_t FreeCameraNetworkMemory::objectCapacityPerChunk()const{return impl_->objects.capacity;}
size_t FreeCameraNetworkMemory::objectAllocations()const{return impl_->count(false);}
size_t FreeCameraNetworkMemory::updateAllocations()const{return impl_->count(true);}
size_t FreeCameraNetworkMemory::objectChunks()const{return impl_->objects.chunks.size();}
size_t FreeCameraNetworkMemory::updateChunks()const{return impl_->updates.chunks.size();}
template<size_t Stride> void ObjectNetworkBaselineStorage<Stride>::put(size_t index,size_t offset,uint32_t value,size_t width){
    demand(bytes_&&index<count&&width&&width<=4&&offset<=stride&&width<=stride-offset,"Network baseline write outside actual update allocation");
    const size_t start=index*stride+offset;
    for(size_t i=0;i<width;++i){bytes_[start+i]=uint8_t(value>>(8*(width-i-1)));written_.set(start+i);}
}
template<size_t Stride> void ObjectNetworkBaselineStorage<Stride>::putFloat(size_t index,size_t offset,float value){put(index,offset,floatBits(value));}
template<size_t Stride> void ObjectNetworkBaselineStorage<Stride>::copySample(size_t to,size_t from){
    demand(to<count&&from<count,"Network sample index is outside the ring");
    if(to==from)return;
    std::memcpy(bytes_+to*stride,bytes_+from*stride,stride);
    for(size_t i=0;i<stride;++i)written_[to*stride+i]=written_[from*stride+i];
}
template<size_t Stride> bool ObjectNetworkBaselineStorage<Stride>::written(size_t index,size_t offset,size_t width)const{
    demand(index<count&&width&&offset<=stride&&width<=stride-offset,"Network baseline query outside actual allocated slot");
    for(size_t i=0;i<width;++i)if(!written_.test(index*stride+offset+i))return false;return true;
}
template<size_t Stride> uint32_t ObjectNetworkBaselineStorage<Stride>::read(size_t index,size_t offset,size_t width)const{
    demand(width<=4&&written(index,offset,width),"Native guard: network baseline bytes have no established component write");
    uint32_t value=0;for(size_t i=0;i<width;++i)value=(value<<8)|bytes_[index*stride+offset+i];return value;
}
template<size_t Stride> float ObjectNetworkBaselineStorage<Stride>::readFloat(size_t index,size_t offset)const{
    auto bits=read(index,offset,4);float value;std::memcpy(&value,&bits,sizeof value);return value;
}
template class ObjectNetworkBaselineStorage<0x38>;
template class ObjectNetworkBaselineStorage<0x90>;
template class ObjectNetworkBaselineStorage<0x48>;
template class ObjectNetworkBaselineStorage<0x88>;
simd::float4 originalFreeCameraNetworkQuaternion(const simd::float4x4& m){
    simd::float4 q;
    const float first=m.columns[0].x+m.columns[1].y;
    const float trace=m.columns[2].z+first;
    // PPC ble at6bb40 branches !GT, including unordered.
    if(trace>0.f){
        const float sum=1.f+trace;const float root=float(std::sqrt(double(sum)));
        const float scale=.5f/root;q.w=.5f*root;
        const float dx=m.columns[2].y-m.columns[1].z;q.x=scale*dx;
        const float dy=m.columns[0].z-m.columns[2].x;q.y=scale*dy;
        const float dz=m.columns[1].x-m.columns[0].y;q.z=scale*dz;
    }else{
        unsigned i=0;if(m.columns[1].y>m.columns[0].x)i=1;
        if(m.columns[2].z>m.columns[i][i])i=2;
        constexpr unsigned next[]={1,2,0};const unsigned j=next[i],k=next[j];
        const float sum=m.columns[j][j]+m.columns[k][k];
        const float difference=m.columns[i][i]-sum;
        const float radicand=1.f+difference;
        const float root=float(std::sqrt(double(radicand)));q[i]=.5f*root;
        const float scale=.5f/root;
        const float dw=m.columns[k][j]-m.columns[j][k];q.w=scale*dw;
        const float dj=m.columns[j][i]+m.columns[i][j];q[j]=scale*dj;
        const float dk=m.columns[k][i]+m.columns[i][k];q[k]=scale*dk;
    }
    return q;
}
struct FreeCameraNetworkable::Impl {
    FreeCameraNetworkMemory& memory;FreeCameraNetworkState state;
    uint8_t* allocation=nullptr;uint8_t* update=nullptr;
    std::unique_ptr<FreeCameraBaselineStorage> baseline;
    ObjectNode* object=nullptr;uint32_t references=1;bool live=true;
    explicit Impl(FreeCameraNetworkMemory& m):memory(m){
        allocation=m.allocateObject(0x50);
        // This second original read compares base size0x34, independently of
        // the allocation branch's complete derived size0x50.
        state.pooledRelease=uint8_t(m.currentBlockSize()>0x34);
    }
    void requireLive()const{demand(live,"Native guard: FreeCameraNetworkable used after final release");}
};
FreeCameraNetworkable::FreeCameraNetworkable(FreeCameraNetworkMemory& memory):impl_(std::make_unique<Impl>(memory)){}
FreeCameraNetworkable::~FreeCameraNetworkable(){destroy();}
void FreeCameraNetworkable::setCreateObjectFlag(uint8_t value){impl_->requireLive();impl_->state.field14=value;}
void FreeCameraNetworkable::setGhostActive(bool value){impl_->requireLive();impl_->state.field0c=uint8_t(value);}
void FreeCameraNetworkable::destroy(){
    if(!impl_->live)return;
    if(impl_->update){impl_->memory.releaseUpdate(impl_->update);impl_->update=nullptr;impl_->baseline.reset();}
    impl_->memory.releaseObject(impl_->allocation,impl_->state.pooledRelease!=0);impl_->allocation=nullptr;impl_->live=false;
}
bool FreeCameraNetworkable::initialize(ObjectNode& object,const std::function<int32_t()>& field170,const std::function<uint8_t()>& enabled){
    impl_->requireLive();impl_->object=&object;impl_->state.objectInterfacePublished=true;
    uint8_t* update=nullptr;try{update=impl_->memory.allocateUpdate(FreeCameraBaselineStorage::count*FreeCameraBaselineStorage::stride);}catch(const std::bad_alloc&){impl_->update=nullptr;impl_->baseline.reset();return false;}
    // Original init overwrites +4c without freeing the old allocation. The
    // pool owner retains it; only the newest allocation is destructor-owned.
    impl_->update=update;impl_->baseline=std::unique_ptr<FreeCameraBaselineStorage>(new FreeCameraBaselineStorage(update));
    auto& baseline=*impl_->baseline;
    for(size_t i=0;i<FreeCameraBaselineStorage::count;++i){
        for(size_t offset=8;offset<=0x1c;offset+=4)baseline.putFloat(i,offset,0.f);
        baseline.putFloat(i,0x2c,1.f);
        for(size_t offset=0x20;offset<=0x28;offset+=4)baseline.putFloat(i,offset,0.f);
    }
    // These are two separate original virtual selections, not a cached matrix.
    const auto& rotation=object.parent?object.relativeTransform():object.worldTransform();
    const auto q=originalFreeCameraNetworkQuaternion(rotation);
    for(size_t i=0;i<4;++i)baseline.putFloat(0,0x20+i*4,q[i]);
    const auto& position=object.parent?object.relativeTransform():object.worldTransform();
    for(size_t i=0;i<3;++i)baseline.putFloat(0,8+i*4,position.columns[3][i]);
    demand(bool(field170),"FreeCamera baseline requires the actual live camera +170 field");baseline.put(0,0x30,uint32_t(field170()));
    demand(bool(enabled),"FreeCamera baseline requires the actual shared enable-free-camera byte");baseline.put(0,0x34,enabled(),1);
    return true;
}
bool FreeCameraNetworkable::supportsInterface(uint32_t iid)const{impl_->requireLive();return iid==1||iid==0x58165ffe||iid==0x57f7b4d2;}
bool FreeCameraNetworkable::alive()const{return impl_->live;}
uint32_t FreeCameraNetworkable::referenceCount()const{return impl_->references;}
uint32_t FreeCameraNetworkable::addRef(){impl_->requireLive();return ++impl_->references;}
uint32_t FreeCameraNetworkable::release(){impl_->requireLive();const uint32_t result=--impl_->references;if(!result)destroy();return result;}
ObjectNode* FreeCameraNetworkable::object()const{impl_->requireLive();return impl_->object;}
int32_t& FreeCameraNetworkable::ownerPlayerId(){impl_->requireLive();return impl_->state.ownerPlayerId;}
int32_t FreeCameraNetworkable::ownerPlayerId()const{impl_->requireLive();return impl_->state.ownerPlayerId;}
uint16_t FreeCameraNetworkable::networkId()const{impl_->requireLive();return impl_->state.networkId;}
void FreeCameraNetworkable::publishNetworkId(uint16_t value){impl_->requireLive();impl_->state.networkId=value;}
const NetworkableInfo* FreeCameraNetworkable::info()const{impl_->requireLive();return impl_->state.info;}
void FreeCameraNetworkable::setInfo(const NetworkableInfo* value){impl_->requireLive();impl_->state.info=value;}
float FreeCameraNetworkable::priority()const{impl_->requireLive();return impl_->state.priority;}
void FreeCameraNetworkable::setPriority(float value){impl_->requireLive();impl_->state.priority=value;}
const FreeCameraNetworkState& FreeCameraNetworkable::state()const{impl_->requireLive();return impl_->state;}
const FreeCameraBaselineStorage* FreeCameraNetworkable::baseline()const{impl_->requireLive();return impl_->baseline.get();}
void FreeCameraNetworkable::receiveNetworkUpdate(net::NetworkBitReader& source,
    const std::array<float,3>& origin,float milliseconds,bool initial,
    const std::function<void(int32_t)>& field170,const std::function<void(bool)>& enabled){
    impl_->requireLive();demand(impl_->baseline&&impl_->object,"Camera update requires initialized native component");
    demand(std::isfinite(milliseconds),"Invalid remote camera timestamp");
    demand(!impl_->object->parent,"Remote FreeCamera transform requires its actual root owner");
    auto bits=source;const auto start=bits.position();
    const auto update=net::readNetworkFreeCameraUpdate(bits,origin);
    if(update.position)for(float value:*update.position)demand(std::isfinite(value),"Invalid remote camera position");
    if(update.cameraValue)demand(bool(field170),"Camera update requires its actual field170 setter");
    if(update.cameraFlag)demand(bool(enabled),"Camera update requires its actual shared free-camera setting");
    auto& state=impl_->state;auto& baseline=*impl_->baseline;
    initial=initial||state.field1d;state.field1d=0;state.field30=uint32_t(start);
    if(initial)state.field24=0;
    size_t previous=state.baselineIndex;
    if(!state.field24){state.baselineIndex=state.field2c=0;previous=0;state.field24=1;}
    else {
        if(state.field24==16){state.field2c=(state.field2c+1)&15;--state.field24;}
        state.baselineIndex=(state.baselineIndex+1)&15;++state.field24;
    }
    const size_t index=state.baselineIndex;
    if(previous!=index){
        std::memcpy(baseline.bytes_+index*0x38,baseline.bytes_+previous*0x38,0x38);
        for(size_t i=0;i<0x38;++i)baseline.written_.set(index*0x38+i,baseline.written_.test(previous*0x38+i));
    }
    baseline.putFloat(index,0,milliseconds);
    if(update.position)for(size_t i=0;i<3;++i)baseline.putFloat(index,8+i*4,(*update.position)[i]);
    if(update.orientation)for(size_t i=0;i<4;++i)baseline.putFloat(index,0x20+i*4,(*update.orientation)[i]);
    if(update.cameraValue)baseline.put(index,0x30,uint32_t(*update.cameraValue));
    if(update.cameraFlag)baseline.put(index,0x34,*update.cameraFlag,1);
    if(initial){
        simd::float4 q;for(size_t i=0;i<4;++i)q[i]=baseline.readFloat(index,0x20+i*4);
        auto pose=skeletonQuaternionMatrix(q);
        for(size_t i=0;i<3;++i)pose.columns[3][i]=baseline.readFloat(index,8+i*4);
        impl_->object->world=pose;impl_->object->updatePoseFlags(0x00500020);
    }
    if(update.cameraValue)field170(*update.cameraValue);
    if(update.cameraFlag)enabled(*update.cameraFlag);
    source=bits;
}
void FreeCameraNetworkable::predictNetwork(float milliseconds,uint32_t interpolation,uint32_t extrapolation){
    impl_->requireLive();auto& state=impl_->state;
    if(state.field1d)return;
    demand(impl_->baseline&&impl_->object&&state.info,"Camera prediction requires initialized component and authored info");
    demand(std::isfinite(milliseconds),"Invalid remote camera prediction time");
    (void)state.info->predictionMode(); // Original calls getter, then forces mode1.
    auto& baseline=*impl_->baseline;const size_t newest=state.baselineIndex;
    const float target=milliseconds-float(interpolation);
    float interval=0;
    auto position=[&](size_t i){return simd::float3{baseline.readFloat(i,8),baseline.readFloat(i,12),baseline.readFloat(i,16)};};
    auto quaternion=[&](size_t i){return simd::float4{baseline.readFloat(i,0x20),baseline.readFloat(i,0x24),baseline.readFloat(i,0x28),baseline.readFloat(i,0x2c)};};
    simd::float3 velocity{0,0,0};
    if(state.field24>=2){
        const size_t previous=(newest+15)&15;
        interval=baseline.readFloat(newest,0)-baseline.readFloat(previous,0);
        if(interval>0){const float scale=1.f/(interval/1000.f);velocity=(position(newest)-position(previous))*scale;}
    }
    for(size_t i=0;i<3;++i)baseline.putFloat(newest,0x14+i*4,velocity[i]);
    auto resultPosition=position(newest);auto resultQuaternion=quaternion(newest);
    const float newestTime=baseline.readFloat(newest,0);
    if(target>newestTime){
        const double beyond=double(target)-double(newestTime);
        if(beyond<=double(extrapolation)){
            if(interval==0)interval=float(extrapolation);
            // Preserve the original separate rounding, including its zero
            // denominator boundary; invalid resulting poses are rejected below.
            const float scale=interval/1000.f;
            const float fraction=float(beyond/double(interval));
            for(size_t i=0;i<3;++i){const float delta=velocity[i]*scale;resultPosition[i]=resultPosition[i]+delta*fraction;}
        }
    }else if(state.field24>=2&&baseline.readFloat(state.field2c,0)<=target){
        size_t older=state.field2c;
        for(size_t i=1;i<state.field24;++i){
            const size_t newer=(state.field2c+i)&15;
            if(baseline.readFloat(newer,0)>=target){
                const float span=baseline.readFloat(newer,0)-baseline.readFloat(older,0);
                if(span>0&&span<500.f){
                    const float fraction=span<=1.f?1.f:float((double(target)-double(baseline.readFloat(older,0)))/double(span));
                    const auto a=position(older),b=position(newer);
                    for(size_t k=0;k<3;++k){const float difference=b[k]-a[k];const float scaled=difference*fraction;resultPosition[k]=a[k]+scaled;}
                    resultQuaternion=skeletonSlerp(quaternion(older),quaternion(newer),fraction);
                }
                break;
            }
            older=newer;
        }
    }
    demand(simd::all(simd::isfinite(resultPosition)),"Invalid original camera prediction result");
    auto pose=skeletonQuaternionMatrix(resultQuaternion);pose.columns[3].xyz=resultPosition;
    demand(!impl_->object->parent,"Remote FreeCamera prediction requires its actual root owner");
    impl_->object->world=pose;impl_->object->updatePoseFlags(0x00500020);
}
std::unique_ptr<FreeCameraNetworkable> originalCreateFreeCameraNetworkable(uint32_t iid,const void* outer,FreeCameraNetworkMemory& memory){
    if(outer)return nullptr;auto value=std::make_unique<FreeCameraNetworkable>(memory);
    if(!value->supportsInterface(iid)){value->release();return nullptr;}return value;
}
}
