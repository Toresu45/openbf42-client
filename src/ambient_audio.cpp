// SPDX-License-Identifier: GPL-3.0-or-later
#include "ambient_audio.hpp"
#include "jeep_live.hpp"
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
constexpr uint64_t environmentOwner=0xa100000000000000ULL;
std::vector<float> values(std::string text){std::replace(text.begin(),text.end(),'/',' ');std::istringstream in(text);std::vector<float> out;float v;while(in>>v)out.push_back(v);return out;}
void include(AreaSoundDefinition& a,V3 p){a.low=simd::min(a.low,p);a.high=simd::max(a.high,p);}
GameplaySoundEvent event(const AmbientSoundBinding& b,const Scene& scene){GameplaySoundEvent e;e.owner=b.owner;e.performance=b.performance;e.pose=scene.objectWorld(b.objectId);e.position=e.pose->columns[3].xyz;return e;}
bool soundReleased(const VehicleDynamics& body,size_t index){
    if(body.graph.nodes[index]->object.destroyed)return true;
    // Bundle forwards message 21 to its children. SimpleObject releases its
    // SoundObject on that message, before the wreck's lifetime expires.
    for(int n=int(index);n>=0;n=body.graph.model.nodes[n].parent){
        auto armor=body.armor.find(size_t(n));
        if(armor!=body.armor.end()&&armor->second.destroyed)return true;
    }
    return body.removed();
}
}
void AreaSoundDefinition::setTriggerRadius(float value){
    demand(std::isfinite(value),"Invalid AreaObject triggerRadius");
    radius=std::fabs(value);radiusSet=true;
    const float twice=radius*2.f;
    include(*this,V3{twice,twice,twice});include(*this,V3{-twice,-twice,-twice});
}
void AreaSoundDefinition::addLinePoint(V2 point){
    demand(radiusSet,"AreaObject point before radius: original constructor default unresolved");
    demand(std::isfinite(point.x)&&std::isfinite(point.y),"Invalid AreaObject line point");
    points.push_back(point);
    const float x=(point.x<0?-radius:radius)*2.f,z=(point.y<0?-radius:radius)*2.f;
    include(*this,V3{point.x+x,0,point.y+z});
}
AreaSoundDefinition AreaSoundDefinition::load(const SceneObject& object){
    AreaSoundDefinition out;
    for(const auto& [command,arg]:object.areaCommands){auto v=values(arg);
        if(command=="objecttemplate.triggerradius"||command=="triggerradius"){
            demand(v.size()==1,"Invalid AreaObject triggerRadius");out.setTriggerRadius(v[0]);
        }else if(command=="objecttemplate.addlinepoint"||command=="addlinepoint"){
            demand(v.size()==2,"Invalid AreaObject line point");out.addLinePoint({v[0],v[1]});
        }
    }
    demand(out.radiusSet,"AreaObject missing authored triggerRadius");return out;
}
AreaSoundSample originalAreaSoundSample(const AreaSoundDefinition& a,V3 object,V3 camera){
    AreaSoundSample out;if(a.points.size()<3)return out;
    auto local=camera-object;local.y=0;
    out.action=AreaSoundSample::Action::Stop;
    if(simd::any(local<a.low)||simd::any(local>a.high))return out;
    float closest=6666666496.f;V2 selected={0,0};
    for(size_t i=1;i<=a.points.size();++i){auto start=a.points[i-1]+V2{object.x,object.z},end=a.points[i%a.points.size()]+V2{object.x,object.z};
        auto d=end-start;float length=float(std::sqrt(double(std::fma(d.x,d.x,d.y*d.y))));float inverse=1.f/length;auto normal=d*inverse;
        V2 delta={camera.x-start.x,camera.z-start.y};float projection=std::fma(normal.x,delta.x,normal.y*delta.y);V2 point;
        if(projection<0)point=start;else if(projection>length)point=end;else point=start+normal*projection;
        delta=V2{camera.x-point.x,camera.z-point.y};float square=std::fma(delta.x,delta.x,delta.y*delta.y);
        if(square<closest){closest=square;selected=point;}
    }
    if(closest>=a.radius*a.radius)return out;
    out.action=AreaSoundSample::Action::Play;out.pose.columns[3]={selected.x,object.y,selected.y,1};return out;
}
AmbientSoundCatalog AmbientSoundCatalog::load(Vfs& v,const Scene& scene,GameplaySoundBank& bank,const VehicleModels* vehicles){
    AmbientSoundCatalog out;uint64_t owner=environmentOwner;
    for(const auto& object:scene.objects)for(const auto& script:object.soundScripts){
        try{bank.load(v,script,"");AmbientSoundBinding binding;binding.owner=++owner;binding.objectId=object.objectId;binding.performance=script;binding.rotation=object.type=="rotationalbundle";
            if(object.type=="areaobject")binding.area=AreaSoundDefinition::load(object);out.objects.push_back(std::move(binding));
        }catch(const std::exception& error){out.issues.push_back(object.source+": "+object.name+": "+error.what());}
    }
    for(const auto& script:scene.environmentSoundScripts){
        // load releases the previous SoundObject before admitting the new one.
        out.environment.clear();try{bank.load(v,script,"");out.environment=script;}catch(const std::exception& error){out.issues.push_back(script+": "+error.what());}
    }
    if(vehicles){
        std::set<std::string> attempted;
        for(const auto& model:vehicles->vehicles)for(const auto& node:model.nodes){
            if(node.type!="simpleobject")continue;
            for(const auto& script:node.soundScripts)if(attempted.insert(script).second)try{
                bank.load(v,script,"");out.vehiclePerformances.insert(script);
            }catch(const std::exception& error){out.issues.push_back(node.source+": "+node.name+": "+error.what());}
        }
    }
    return out;
}
void AmbientSoundState::frameVehicles(const JeepLiveWorld& world,GameplaySoundScene& audio){
    if(catalog.vehiclePerformances.empty())return;
    for(;vehiclesSeen<world.modelCount();++vehiclesSeen){
        const auto& body=world.dynamics(vehiclesSeen);
        const auto& graph=body.graph;
        for(size_t n=0;n<graph.nodes.size();++n){
            const auto& node=graph.model.nodes[n];
            if(node.type!="simpleobject"||node.soundScripts.empty()||soundReleased(body,n))continue;
            const auto pose=graph.nodes[n]->object.worldTransform();
            for(const auto& script:node.soundScripts)if(catalog.vehiclePerformances.count(script)){
                GameplaySoundEvent e;e.owner=++nextVehicleOwner;e.performance=script;e.pose=pose;e.position=pose.columns[3].xyz;
                audio.event(e);
                vehicleSources.push_back({vehiclesSeen,n,e.owner});
            }
        }
    }
    vehicleSources.erase(std::remove_if(vehicleSources.begin(),vehicleSources.end(),[&](const VehicleSource& source){
        const auto& body=world.dynamics(source.model);
        if(soundReleased(body,source.node)){audio.remove(source.owner);return true;}
        audio.move(source.owner,body.graph.nodes[source.node]->object.worldTransform());
        return false;
    }),vehicleSources.end());
}
AmbientSoundState::AmbientSoundState(AmbientSoundCatalog c,const Scene& s):catalog(std::move(c)),scene(s){}
void AmbientSoundState::initialize(GameplaySoundScene& audio){
    if(initialized)return;initialized=true;
    for(const auto& b:catalog.objects){auto e=event(b,scene);audio.event(e);if(b.area){e.stop=true;audio.event(e);}}
}
void AmbientSoundState::frame(V3 camera,GameplaySoundScene& audio){
    initialize(audio);
    for(const auto& b:catalog.objects){auto e=event(b,scene);
        if(b.area){auto sample=originalAreaSoundSample(*b.area,e.position,camera);if(sample.action==AreaSoundSample::Action::Unchanged)continue;e.stop=sample.action==AreaSoundSample::Action::Stop;e.pose=sample.pose;e.position=sample.pose.columns[3].xyz;audio.event(e);}
        else audio.move(b.owner,*e.pose);
    }
}
void AmbientSoundState::sampleRotations(const SceneAnimation& animation,GameplaySoundScene& audio){
    initialize(audio);for(const auto& b:catalog.objects)if(b.rotation){auto modifier=animation.rotationSoundModifier(b.objectId);if(modifier)audio.modifier0(b.owner,*modifier);}
}
void AmbientSoundState::audio(float seconds,std::optional<bool> enabled,GameplaySoundScene& audio){
    initialize(audio);updateEnvironment(seconds,enabled,audio);
}
void AmbientSoundState::updateEnvironment(float seconds,std::optional<bool> enabled,GameplaySoundScene& audio){
    soundClock+=seconds;if(soundClock<1.f/15)return;soundClock=0;
    if(!catalog.environment.empty()&&enabled){GameplaySoundEvent e;e.owner=environmentOwner;e.performance=catalog.environment;e.attachToListener=true;e.stop=!*enabled;audio.event(e);}
}
}
