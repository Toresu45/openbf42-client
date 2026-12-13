// SPDX-License-Identifier: GPL-3.0-or-later
#include "portal_manager.hpp"
#include "ai_mobile_runtime.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V3=simd::float3;
bool finite(V3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
V3 worldPoint(const simd::float4x4& m,V3 p){V3 r;for(unsigned n=0;n<3;++n){
    float q=m.columns[1][n]*p.y;q=std::fma(m.columns[0][n],p.x,q);
    q=std::fma(m.columns[2][n],p.z,q);r[n]=m.columns[3][n]+q;}return r;}
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
V3 direction(V3 d){const float q=dot(d,d);constexpr float epsilon=0x1p-23f;
    if(std::fabs(q-1.f)>=epsilon){if(std::fabs(q)<epsilon)d={0,0,0};
        else{const float reciprocal=1.f/float(std::sqrt(double(q)));d*=reciprocal;}}return d;}
V3 after(V3 position,V3 normalDirection){for(unsigned n=0;n<3;++n){const float step=normalDirection[n]*.01f;position[n]=position[n]+step;}return position;}
}
PortalPassingDefinition PortalPassingDefinition::fromProperties(const std::map<std::string,std::string>& p){
    PortalPassingDefinition out;
    if(auto i=p.find("isportalpassing");i!=p.end()){std::istringstream words(i->second);int value;std::string tail;
        demand(bool(words>>value)&&!(words>>tail),"Invalid isPortalPassing declaration");out.enabled=value!=0;}
    if(auto i=p.find("portalpassingposition");i!=p.end()){std::string text=i->second;std::replace(text.begin(),text.end(),'/',' ');std::istringstream words(text);std::string tail;
        float x,y,z;demand(bool(words>>x>>y>>z)&&!(words>>tail),"Invalid portalPassingPosition declaration");out.coordinate={x,y,z};demand(finite(out.coordinate),"Nonfinite portalPassingPosition declaration");}
    return out;
}
void PortalManager::mutableMap()const{demand(!updating_,"dep: corrupting m_portalMap");}
void PortalManager::registerPassing(ObjectNode& object,V3 local){
    mutableMap();demand(!hasPassing(object),"PortalPassing already registered");demand(finite(local),"Nonfinite portal coordinate");
    // Component publication precedes the original IObject position getter.
    auto [i,inserted]=passing_.emplace(&object,Passing{local,{0,0,0},nullptr,{}});(void)inserted;
    i->second.previous=object.worldPosition();
}
void PortalManager::unregisterPassing(ObjectNode& object){mutableMap();demand(passing_.erase(&object)==1,"PortalPassing removal requires its registration");}
void PortalManager::registerSector(ObjectNode& object){demand(!hasSector(object),"Sector already registered");sectors_.emplace(&object,Sector{});}
void PortalManager::unregisterSector(ObjectNode& object){sectors_.erase(&object);}
bool PortalManager::hasPassing(ObjectNode& o)const{return passing_.count(&o)!=0;}
bool PortalManager::hasSector(ObjectNode& o)const{return sectors_.count(&o)!=0;}
ObjectNode* PortalManager::sector(ObjectNode& o)const{auto i=passing_.find(&o);return i==passing_.end()?nullptr:i->second.sector;}
V3 PortalManager::coordinate(ObjectNode& o)const{auto i=passing_.find(&o);demand(i!=passing_.end(),"PortalPassing coordinate absent");return i->second.coordinate;}
V3 PortalManager::previousPosition(ObjectNode& o)const{auto i=passing_.find(&o);demand(i!=passing_.end(),"PortalPassing previous position absent");return i->second.previous;}
void PortalManager::appendSectorObjects(ObjectNode& o,std::vector<ObjectNode*>& out)const{auto i=sectors_.find(&o);demand(i!=sectors_.end(),"Sector membership absent");out.insert(out.end(),i->second.objects.begin(),i->second.objects.end());}
void PortalManager::subscribe(Callbacks& c,unsigned event,const void* identity,PortalCallback call){demand(event<2,"Invalid portal event");c[event].emplace(identity,std::move(call));}
void PortalManager::unsubscribe(Callbacks& c,unsigned event,const void* identity){demand(event<2,"Invalid portal event");c[event].erase(identity);}
void PortalManager::broadcast(Callbacks& c,const PortalEvent& e){demand(e.type<2,"Invalid portal event");for(auto& entry:c[e.type])if(entry.first&&entry.second)entry.second(e);}
void PortalManager::subscribeGlobal(unsigned e,const void* key,PortalCallback call){subscribe(global_,e,key,std::move(call));}
void PortalManager::unsubscribeGlobal(unsigned e,const void* key){unsubscribe(global_,e,key);}
bool PortalManager::subscribePassing(unsigned e,ObjectNode& o,const void* key,PortalCallback call){mutableMap();auto i=passing_.find(&o);if(i==passing_.end())return false;subscribe(i->second.callbacks,e,key,std::move(call));return true;}
bool PortalManager::unsubscribePassing(unsigned e,ObjectNode& o,const void* key){mutableMap();auto i=passing_.find(&o);if(i==passing_.end())return false;unsubscribe(i->second.callbacks,e,key);return true;}
bool PortalManager::subscribeSector(unsigned e,ObjectNode& o,const void* key,PortalCallback call){auto i=sectors_.find(&o);if(i==sectors_.end())return false;subscribe(i->second.callbacks,e,key,std::move(call));return true;}
bool PortalManager::unsubscribeSector(unsigned e,ObjectNode& o,const void* key){auto i=sectors_.find(&o);if(i==sectors_.end())return false;unsubscribe(i->second.callbacks,e,key);return true;}
void PortalManager::update(float seconds,const PortalGeometryServices& geometry){
    (void)seconds;mutableMap();
    if(!passing_.empty())demand(geometry.querySectors&&geometry.firstIntersection,"Portal update requires original ordered sector query and PortalMesh intersection providers");
    struct Reset{bool& value;~Reset(){value=false;}} reset{updating_};updating_=true;
    for(auto& [object,passing]:passing_){
        const V3 current=worldPoint(object->worldTransform(),passing.coordinate);
        demand(finite(current)&&finite(passing.previous),"Nonfinite portal movement");
        const V3 unit=direction(current-passing.previous);V3 from=passing.previous;
        struct Collision{PortalIntersection hit;ObjectNode* sector;};std::vector<Collision> collisions;
        auto check=[&](ObjectNode& candidate,V3 start,bool forward)->std::optional<PortalIntersection>{
            auto hit=geometry.firstIntersection(candidate,start,current,forward);if(hit){
                demand(hasSector(candidate),"Portal collider returned hit without original ISector component");
                demand(finite(hit->normal)&&finite(hit->position)&&std::isfinite(hit->order),"Nonfinite portal intersection");collisions.push_back({*hit,&candidate});}return hit;};
        bool query=true;
        if(passing.sector){demand(hasSector(*passing.sector),"Current portal sector was removed before crossing update");
            if(auto hit=check(*passing.sector,from,false))from=after(hit->position,unit);else query=false;}
        if(query){const V3 delta=current-from;const auto candidates=geometry.querySectors(passing.previous,delta);
            for(auto* candidate:candidates){demand(candidate&&hasSector(*candidate),"Original portal query returned non-sector");
                auto hit=check(*candidate,from,true);
                while(hit){const V3 next=after(hit->position,unit);demand(!simd::all(next==from),"Portal intersection provider made no forward progress");
                    auto nextHit=check(*candidate,next,true);
                    if(nextHit)demand(!simd::all(nextHit->position==hit->position),"Portal intersection provider repeated an intersection");
                    hit=nextHit;}
            }
        }
        // Original PortalCollisionPred sorts descending output scalar. Stable
        // ties preserve collider/candidate insertion order; no distance guess.
        std::stable_sort(collisions.begin(),collisions.end(),[](const auto& a,const auto& b){return a.hit.order>b.hit.order;});
        for(const auto& c:collisions){auto s=sectors_.find(c.sector);demand(s!=sectors_.end(),"Portal sector disappeared during update");
            PortalEvent event{dot(c.hit.normal,unit)<0?0u:1u,object,c.sector,c.hit.portal};
            if(event.type==0){s->second.objects.insert(object);passing.sector=c.sector;}
            else{s->second.objects.erase(object);passing.sector=nullptr;}
            broadcast(global_,event);broadcast(s->second.callbacks,event);broadcast(passing.callbacks,event);
        }
        passing.previous=current;
    }
}
AiMobilePortalServices PortalManager::mobileServices(){
    AiMobilePortalServices out;out.hasComponent=[this](ObjectNode& o){return hasPassing(o);};
    out.subscribe=[this](unsigned e,ObjectNode& o,const AiMobilePortalCallback& cb){subscribePassing(e,o,&cb,[cb](const PortalEvent& p){cb(p.type,p.portal);});};
    out.unsubscribe=[this](unsigned e,ObjectNode& o,const AiMobilePortalCallback& cb){unsubscribePassing(e,o,&cb);};
    out.sector=[this](ObjectNode& o){return sector(o);};return out;
}
}
