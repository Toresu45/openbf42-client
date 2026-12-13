// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_cover_information.hpp"
namespace bf {
AiCoverPolygon originalAiTransformCoverPolygon(const AiCoverPolygon& source,const simd::float4x4& matrix){
    AiCoverPolygon result;
    for(unsigned n=0;n<source.size();++n){
        const auto p=originalTransformPoint(matrix,simd::float3{source[n].x,0,source[n].y});
        result[n]={p.x,p.z};
    }
    return result;
}
struct AiCoverInformation::Impl {
    AiCoverObject& source;bool initialized=false;
    const AiInformationHandles* handles=nullptr;
    struct Record {
        const void* identity;
        std::function<bool()> valid;
        std::function<double()> time;
        std::unique_ptr<AiCoverPolygon> polygon;
    };
    std::map<uint32_t,Record> records;
    explicit Impl(AiCoverObject& cover):source(cover){}
    void bindWorld(const AiInformationHandles& value){
        demand(!handles||handles==&value,"Cover Information cannot mix distinct generation pools");handles=&value;
    }
    Record& resolve(uint32_t handle){
        auto i=records.find(handle);demand(i!=records.end()&&i->second.valid(),"Cover Information generation is absent or retired");
        return i->second;
    }
    std::unique_ptr<AiCoverPolygon> transformed()const{
        // Assembly gets the shared polygon, then the actual AIObject matrix.
        const auto& polygon=source.shared().boundingPolygon();
        const auto& matrix=source.owner().worldTransform();
        return std::make_unique<AiCoverPolygon>(originalAiTransformCoverPolygon(polygon,matrix));
    }
    void create(uint32_t handle,const void* identity,std::function<bool()> valid,std::function<double()> time){
        demand(initialized&&source.shared().initialized(),"Cover Information factory preceded object initialization");
        demand(identity&&valid&&valid()&&time,"Cover Information requires actual parent generation and timer");
        demand(!records.count(handle),"Duplicate Cover Information generation");
        records.emplace(handle,Record{identity,std::move(valid),std::move(time),transformed()});
    }
    void update(uint32_t handle){
        auto& record=resolve(handle);
        // Original deletes the old polygon BEFORE re-querying the Cover owner.
        // A missing provider is not allowed to leave the previous polygon live.
        record.polygon.reset();record.polygon=transformed();
    }
    void destroy(uint32_t handle){demand(records.erase(handle)==1,"Cover Information destroyed twice");}
};
AiCoverInformation::AiCoverInformation(AiCoverObject& source):impl(std::make_shared<Impl>(source)){}
AiLiveObjectPlugin AiCoverInformation::livePlugin(AiLiveInformationWorld& world,std::function<double()> time){
    demand(bool(time),"Cover Information needs the original AI timer");auto source=impl;source->bindWorld(world.handles());
    AiLiveObjectPlugin result;
    result.initialize=[source]{source->source.initialize();source->initialized=true;};
    result.positionChanged=[]{}; // Actual AIObjectPlugIn::positionChanged8dbb48.
    auto create=[source,&world,time](uint32_t sourceHandle,uint32_t handle)->std::optional<AiLiveInformationPlugin>{
        const auto* parent=world.lookup(handle);const auto* original=world.lookup(sourceHandle);
        demand(parent&&original&&original->object==&source->source.owner(),"Cover factory parent belongs to another actual object");
        source->create(handle,parent,[&world,parent,original]{return world.lookup(parent->handle)==parent&&world.lookup(original->handle)==original;},time);
        auto key=std::make_shared<uint32_t>(handle);
        return AiLiveInformationPlugin{1,[source,key](float){source->update(*key);},[source,key]{source->destroy(*key);},
            [source,key](uint32_t destination){auto node=source->records.extract(*key);demand(!node.empty(),"Cover migration lost retained polygon");node.key()=destination;demand(source->records.insert(std::move(node)).inserted,"Cover destination collision");*key=destination;}};
    };
    result.createInformation=[create](uint32_t h){return create(h,h);};result.createLinkedInformation=std::move(create);
    return result;
}
std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t)>
AiCoverInformation::knownFactory(AiKnownInformationWorld& world,std::function<double()> time){
    auto factory=knownLinkedFactory(world,std::move(time));
    return [factory](AiKnownInformation& info,uint32_t h){return factory(info,h,h);};
}
std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t,uint32_t)>
AiCoverInformation::knownLinkedFactory(AiKnownInformationWorld& world,std::function<double()> time){
    demand(bool(time),"Known Cover Information needs the original AI timer");auto source=impl;source->bindWorld(world.handles());
    return [source,&world,time](AiKnownInformation& parent,uint32_t handle,uint32_t sourceHandle)->std::optional<AiKnownOwnedPlugin>{
        auto* original=world.lookup(sourceHandle);
        demand(original && &original->object()==&source->source.owner()&&world.lookup(handle)==&parent,
            "Known Cover factory lost actual object or published parent generation");
        auto* identity=&parent;
        source->create(handle,identity,[&world,handle,identity,sourceHandle,original]{return world.lookup(handle)==identity&&world.lookup(sourceHandle)==original;},time);
        return AiKnownOwnedPlugin{1,[source,identity,handle](AiKnownInformationServices& services){
            auto& record=source->resolve(handle);demand(record.identity==identity&&!services.pluginUpdates[1],"Known Cover binding identity/type collision");
            // The factory retains the mutable parent; source validity was checked
            // before publishing Information type1, independently of object slot0.
            identity->publishPlugin(1);
            services.pluginUpdates[1]=[source,handle](double){source->update(handle);};
        },[source,handle]{source->destroy(handle);}};
    };
}
bool AiCoverInformation::initialized()const{return impl->initialized;}
size_t AiCoverInformation::informationCount()const{return impl->records.size();}
bool AiCoverInformation::hasInformation(const AiLiveInformation& value)const{
    auto i=impl->records.find(value.handle);return i!=impl->records.end()&&i->second.identity==&value&&i->second.valid();
}
bool AiCoverInformation::hasInformation(const AiKnownInformation& value,uint32_t handle)const{
    auto i=impl->records.find(handle);return i!=impl->records.end()&&i->second.identity==&value&&i->second.valid();
}
const AiCoverPolygon& AiCoverInformation::polygon(uint32_t handle)const{
    const auto& record=impl->resolve(handle);demand(bool(record.polygon),"Cover polygon is absent after failed original update");return *record.polygon;
}
void AiCoverInformation::refresh(uint32_t handle){auto& record=impl->resolve(handle);(void)record.time();impl->update(handle);}
}
