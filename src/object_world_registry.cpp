// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_world_registry.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
ObjectWorldGridParameters originalObjectWorldGridParameters(simd::float2 minimum,simd::float2 maximum) {
    const float x=maximum.x-minimum.x,z=maximum.y-minimum.y;
    const float square=std::fma(z,z,std::fma(x,x,0.f*0.f));
    const float diagonal=float(std::sqrt(double(square)));
    float margin=.5f*x;if(margin>1000.f)margin=1000.f; // PPC ble tests GT==0, including unordered.
    return {{minimum.x+float(x*.5f),0.f,minimum.y+float(z*.5f)},
        .25f*x,32.f,float(float(.5f*diagonal)+margin),x==z};
}
uint32_t originalObjectNameHash(const std::string& name) {
    demand(name.size()<=UINT32_MAX,"Native name length exceeds original uint32");
    uint32_t a=0x38462,b=0x9ba2,result=0,index=0;
    for(unsigned char byte:name) {
        uint32_t letter=uint32_t(byte<128?int(byte):int(byte)-256);
        if(letter>=0x61&&letter<=0x7a)letter-=0x20;
        const auto shiftLetter=(a&7)+16-(b&7),shiftResult=15-(a&3)+(b&3);
        const uint32_t combined=uint32_t(letter<<shiftLetter)+uint32_t(result<<shiftResult);
        result+=index|(combined>>14);
        b+=0x57542289u;a-=0x76dcbaccu;++index;
    }
    return result+(result>>16);
}
struct ObjectWorldRegistry::Impl {
    struct Bound {
        ObjectIdentityEntry* identity;ObjectWorldObjectBindings services;
        GridObject object;GridUpdateEntry grid;
        ObjectFlagCalls previousFlags;std::function<void(ObjectNode&)> previousRefresh;
    };
    struct Named {std::string name;ObjectNode* object;};
    ObjectIdentityRegistry& identities;ObjectWorldRegistryServices services;
    BinSphereGrid collisionBinary;QuadSphereGrid collisionQuad;
    BinSphereGrid otherBinary;QuadSphereGrid otherQuad;
    GridUpdateSchedule schedule{false};ObjectGridRouting routing;
    std::map<ObjectNode*,std::unique_ptr<Bound>> bound;
    std::map<uint32_t,ObjectNode*> updates;
    std::array<std::vector<Named>,3011> names;
    bool updating=false,draining=false;std::vector<ObjectNode*> deferred;
    Impl(ObjectIdentityRegistry& ids,ObjectWorldGridParameters p,ObjectWorldRegistryServices s):
        identities(ids),services(std::move(s)),collisionQuad(p.center,p.minimumRadius,p.extent),
        otherQuad(p.center,p.minimumRadius,p.extent),
        routing(schedule,collisionBinary,collisionQuad,otherBinary,otherQuad){}
    ~Impl(){
        // Native binding lifetime cleanup only. The caller still owns all nodes.
        for(auto& [object,state]:bound){object->flagCalls=std::move(state->previousFlags);object->refreshGrid=std::move(state->previousRefresh);}
    }
    Bound& find(ObjectNode& object) {
        auto i=bound.find(&object);demand(i!=bound.end(),"ObjectManager operation has no actual object binding");
        auto& result=*i->second;demand(result.identity->object==&object,"Object identity binding changed owner");
        result.grid.id=result.identity->id;return result;
    }
    std::string name(ObjectNode& object) {
        auto& actual=find(object);demand(bool(actual.services.name),"Missing actual IObject name getter");return actual.services.name();
    }
    bool sameName(const std::string& a,const std::string& b)const {
        demand(bool(services.namesEqual),"Missing actual original stricmp locale binding");return services.namesEqual(a,b);
    }
    void addName(ObjectNode& object) {
        const auto key=name(object);auto& bucket=names[originalObjectNameHash(key)%names.size()];
        for(const auto& value:bucket)if(sameName(value.name,key))return;
        bucket.insert(bucket.begin(),Named{key,&object});
    }
    void removeName(ObjectNode& object) {
        const auto key=name(object);auto& bucket=names[originalObjectNameHash(key)%names.size()];
        for(auto i=bucket.begin();i!=bucket.end();++i)if(sameName(i->name,key)){bucket.erase(i);return;}
    }
    void removeUpdate(ObjectNode& object) {
        if(updating)deferred.push_back(&object);
        else updates.erase(find(object).identity->id);
    }
};
ObjectWorldRegistry::ObjectWorldRegistry(ObjectIdentityRegistry& identities,ObjectWorldGridParameters parameters,
    ObjectWorldRegistryServices services):impl(std::make_unique<Impl>(identities,parameters,std::move(services))){}
ObjectWorldRegistry::~ObjectWorldRegistry()=default;
GridUpdateEntry& ObjectWorldRegistry::bind(ObjectIdentityEntry& identity,ObjectWorldObjectBindings services) {
    demand(identity.object&&impl->identities.registeredObject(identity.id)==identity.object,
        "World binding preceded original identity registration");
    demand(!impl->bound.count(identity.object),"Object already has an ObjectManager binding");
    auto state=std::make_unique<Impl::Bound>();state->identity=&identity;state->services=std::move(services);
    auto& object=*identity.object;state->previousFlags=object.flagCalls;state->previousRefresh=object.refreshGrid;
    state->object={&object,[owner=impl.get(),&object]{auto& actual=owner->find(object);
        demand(bool(actual.services.radius),"Missing actual derived object bounding-radius getter");return actual.services.radius();}};
    state->grid={&state->object,0,state->services.aiObject,identity.id};
    auto& entry=state->grid;impl->bound.emplace(&object,std::move(state));
    object.refreshGrid=[owner=impl.get()](ObjectNode& actual){owner->find(actual);owner->identities.refreshGridObject(actual);};
    object.flagCalls.addGrid=[owner=impl.get()](ObjectNode& actual){owner->routing.registerObject(owner->find(actual).grid);};
    object.flagCalls.removeGrid=[owner=impl.get()](ObjectNode& actual){owner->routing.unregisterObject(owner->find(actual).grid);};
    object.flagCalls.addUpdate=[owner=impl.get()](ObjectNode& actual){owner->updates[owner->find(actual).identity->id]=&actual;};
    object.flagCalls.removeUpdate=[owner=impl.get()](ObjectNode& actual){owner->removeUpdate(actual);};
    object.flagCalls.addName=[owner=impl.get()](ObjectNode& actual){owner->addName(actual);};
    object.flagCalls.removeName=[owner=impl.get()](ObjectNode& actual){owner->removeName(actual);};
    return entry;
}
GridUpdateEntry& ObjectWorldRegistry::entry(ObjectNode& object){return impl->find(object).grid;}
void ObjectWorldRegistry::unbindAfterObjectDeletion(ObjectNode& object){
    auto& state=impl->find(object);const auto id=state.identity->id;
    demand(impl->identities.registeredObject(id)!=&object&&!state.grid.handle&&
        !impl->routing.collisionObjects.count(id)&&!impl->routing.otherObjects.count(id)&&!impl->updates.count(id),
        "Object binding cleanup preceded original manager unregistration");
    for(const auto* queued:impl->deferred)demand(queued!=&object,"Object binding cleanup preceded deferred update removal");
    for(const auto& bucket:impl->names)for(const auto& named:bucket)
        demand(named.object!=&object,"Object binding cleanup preceded original name removal");
    object.flagCalls=std::move(state.previousFlags);object.refreshGrid=std::move(state.previousRefresh);
    impl->bound.erase(&object);
}
void ObjectWorldRegistry::drainGrid() {
    demand(!impl->draining,"ObjectManager grid drain cannot reenter");impl->draining=true;
    struct Reset{bool& value;~Reset(){value=false;}} reset{impl->draining};
    auto calls=impl->routing.calls();calls.updateAI=impl->services.updateAI;
    impl->schedule.drainQueuedObjects(impl->identities.queuedGridObjects(),
        [this](ObjectNode& object)->GridUpdateEntry&{return impl->find(object).grid;},calls);
    impl->schedule.updateCollisionMovers(calls);impl->schedule.notifyCollisionMovers(calls);impl->schedule.updateOtherMovers(calls);
}
bool ObjectWorldRegistry::gridInitialized()const{return impl->schedule.initialized;}
const BinSphereGrid& ObjectWorldRegistry::collisionBinary()const{return impl->collisionBinary;}
QuadSphereGrid& ObjectWorldRegistry::collisionQuad(){return impl->collisionQuad;}
const BinSphereGrid& ObjectWorldRegistry::otherBinary()const{return impl->otherBinary;}
QuadSphereGrid& ObjectWorldRegistry::otherQuad(){return impl->otherQuad;}
const std::map<uint32_t,GridUpdateEntry*>& ObjectWorldRegistry::collisionObjects()const{return impl->routing.collisionObjects;}
const std::map<uint32_t,GridUpdateEntry*>& ObjectWorldRegistry::otherObjects()const{return impl->routing.otherObjects;}
const std::map<uint32_t,ObjectNode*>& ObjectWorldRegistry::updateObjects()const{return impl->updates;}
ObjectNode* ObjectWorldRegistry::namedObject(const std::string& name)const {
    const auto& bucket=impl->names[originalObjectNameHash(name)%impl->names.size()];
    for(const auto& value:bucket)if(impl->sameName(value.name,name))return value.object;return nullptr;
}
void ObjectWorldRegistry::dispatchObjectUpdate(ObjectNode& object,float seconds,uint32_t flags){
    const auto& update=impl->find(object).services.update;
    if(update)update(seconds,flags);
}
void ObjectWorldRegistry::dispatchRegisteredUpdates(uint32_t frequency,float seconds,uint32_t updateFlags){
    beginUpdateRegistrationPass();
    try{
        const auto& objects=updateObjects();
        for(auto it=objects.begin();it!=objects.end();){
            auto* object=(it++)->second;
            if(!(object->flags&1)&&object->updateFrequencyType==frequency)
                dispatchObjectUpdate(*object,seconds,updateFlags);
        }
    }catch(...){finishUpdateRegistrationPass();throw;}
    finishUpdateRegistrationPass();
}
void ObjectWorldRegistry::beginUpdateRegistrationPass(){demand(!impl->updating,"Object update registration pass already active");impl->updating=true;}
void ObjectWorldRegistry::finishUpdateRegistrationPass(){
    demand(impl->updating,"Object update registration pass is not active");impl->updating=false;
    for(size_t i=0;i<impl->deferred.size();++i){demand(impl->deferred[i],"Null deferred update-removal object");impl->removeUpdate(*impl->deferred[i]);}
    impl->deferred.clear();
}
bool ObjectWorldRegistry::updateRegistrationPassActive()const{return impl->updating;}
size_t ObjectWorldRegistry::deferredUpdateRemovals()const{return impl->deferred.size();}
}
