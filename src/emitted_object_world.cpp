// SPDX-License-Identifier: GPL-3.0-or-later
#include "emitted_object_world.hpp"
#include "passive_vehicle_physics.hpp"
#include "soldier_vehicle_contacts.hpp"
#include <set>
#include <algorithm>
namespace bf {
EmittedObjectDefinition EmittedObjectDefinition::load(const VehicleModel& model,const Mesh& mesh) {
    demand(model.nodes.size()==1,"Emitted object descendants are not recovered");const auto& node=model.nodes.front();
    demand(node.type=="simpleobject"||node.type=="bundle","Unsupported ordinary emitted object class");
    const std::set<std::string> admitted={"destroyed","hasmobilephysics","hasresponsephysics","hascollisionphysics","hasarmor",
        "mass","drag","gravitymodifier","inertiamodifier","sinkintolandafterdeathspeed","timetoliveafterdeath","timetostartfadeafterdeath","fadeattimetoliveafterdeath"};
    for(const auto& [key,value]:node.properties){(void)value;demand(admitted.count(key),("Unrecovered emitted object property "+key).c_str());}
    auto scalar=[&](const char* key,float fallback){return node.properties.count(key)?node.scalar(key):fallback;};
    demand(scalar("destroyed",0)==1&&scalar("hasmobilephysics",0)==1,"Emitted object requires authored destroyed mobile root");
    demand(scalar("hasarmor",0)==0,"Emitted Armor lifecycle is not recovered");
    // SimpleObjectTemplate0x199e50: mass1, drag0, inertia1, gravity1. The
    // physics manager's 100-frame sleep budget is shared with vehicle roots.
    EmittedObjectDefinition out;out.name=model.name;out.mesh=node.mesh;out.scale=node.meshScale;
    out.physics={-14.729999542236328f,scalar("gravitymodifier",1),scalar("drag",0),scalar("mass",1),0,
        V3{0,0,0},node.properties.count("inertiamodifier")?node.vector("inertiamodifier"):V3{1,1,1},mesh.bounds.rescaled(node.meshScale,node.meshScale),100};
    out.lifetime=scalar("timetoliveafterdeath",10);out.fadeStart=scalar("timetostartfadeafterdeath",8);out.fade=scalar("fadeattimetoliveafterdeath",1)!=0;
    out.collision=scalar("hascollisionphysics",0)!=0;
    if(out.collision){out.model=model;out.meshes.emplace(node.mesh,mesh);}
    return out;
}
EmittedObjectWorld::Object::~Object()=default;
EmittedObjectWorld::EmittedObjectWorld()=default;
EmittedObjectWorld::~EmittedObjectWorld(){clear();}
void EmittedObjectWorld::configureWorld(const Terrain& t,const ContactMaterials& m,VehicleStaticContacts* s,SoldierVehicleContacts* v){
    demand(objects.empty(),"Configure emitted object world before activation");terrain=&t;materials=&m;scenery=s;vehicles=v;
}
void EmittedObjectWorld::disconnectWorld(){clear();terrain=nullptr;materials=nullptr;scenery=nullptr;vehicles=nullptr;}
void EmittedObjectWorld::remove(Object& object){if(vehicles&&object.collisionBody)vehicles->remove(object.collisionBody->graph);}
void EmittedObjectWorld::clear(){for(auto& object:objects)remove(*object);objects.clear();}
void EmittedObjectWorld::spawn(const EmittedObjectDefinition& definition,M4 pose,V3 velocity,V3 angular) {
    auto item=std::make_unique<Object>();auto& object=*item;
    object.definition=&definition;object.world=pose;object.remaining=definition.lifetime;object.body.linear.position=pose.columns[3].xyz;
    object.body.linear.velocity=velocity;object.body.angular.velocity=angular;
    if(definition.collision){
        demand(terrain&&materials,"Collidable emitted object requires the shared world contact provider");
        object.model=definition.model;object.model.world=pose;object.model.spawnPlacement.reset();
        // SimpleObjectTemplate inherits mass1. The shared contact registry
        // reads the resolved template mass rather than inventing its own.
        object.model.nodes.front().properties.try_emplace("mass","1");
        object.collisionBody=std::make_unique<PassiveVehiclePhysics>(object.model,definition.meshes,*terrain,*materials);
        auto& body=*object.collisionBody;body.body.linear.velocity=velocity;body.body.angular.velocity=angular;body.sharedScenery=scenery;
        body.soldierContacts=[this,p=&body](size_t node,float seconds){if(vehicles)vehicles->gatherVehicle(*p,node,seconds);};
    }
    objects.push_back(std::move(item));
    if(vehicles&&object.collisionBody){
        try{vehicles->add(object.collisionBody->graph,object.collisionBody.get());}
        catch(...){objects.pop_back();throw;}
    }
}
void EmittedObjectWorld::updateNormal(float dt) {
    // SimpleObject::handleUpdate0x194c38, independent of an Armor component.
    // Creation copies destroyed and TTL; first normal visit only arms death.
    for(auto& item:objects){auto& object=*item;
        if(!object.deathObserved){object.deathObserved=true;continue;}
        if(object.remaining<0){object.removed=true;continue;}
        object.remaining-=dt;if(object.remaining<0){object.removed=true;continue;}
        const auto& definition=*object.definition;float span=definition.lifetime-definition.fadeStart;
        if(definition.fade&&object.remaining<span){float fraction=object.remaining/span;
            if(fraction>0)object.alpha=uint8_t(int(255.f*std::min(fraction,1.f))&255);}
    }
    for(auto& object:objects)if(object->removed)remove(*object);
    objects.erase(std::remove_if(objects.begin(),objects.end(),[](const auto& object){return object->removed;}),objects.end());
}
void EmittedObjectWorld::integrate(float dt,float gravity,V3 wind) {
    for(auto i=objects.rbegin();i!=objects.rend();++i){auto& object=**i;
        if(object.collisionBody){demand(dt==1.f/30,"Emitted collision physics requires the original fixed world step");
            object.collisionBody->parameters.gravity=gravity;object.collisionBody->parameters.wind=wind;object.collisionBody->integrate(false);continue;}
        auto parameters=object.definition->physics;parameters.gravity=gravity;parameters.wind=wind;
        object.body.update({object.world.columns[0].xyz,object.world.columns[1].xyz,object.world.columns[2].xyz},parameters,dt,
            [&](V3 position){object.world.columns[3]={position.x,position.y,position.z,1};},
            [&](simd::float3x3 rotation){for(unsigned axis=0;axis<3;++axis)object.world.columns[axis].xyz=rotation.columns[axis];});
    }
}
std::vector<VehicleDynamics*> EmittedObjectWorld::responseBodies()const{
    std::vector<VehicleDynamics*> out;for(const auto& object:objects)if(object->collisionBody)out.push_back(object->collisionBody.get());return out;
}
void EmittedObjectWorld::gatherWorld(){for(auto* body:responseBodies()){
    if(scenery)scenery->beginVehicle();if(vehicles)vehicles->beginVehicle(*body);body->gatherWorld();
}}
void EmittedObjectWorld::solveWorld(){for(auto* body:responseBodies())body->solveWorld();finishFrame();}
void EmittedObjectWorld::finishFrame(){for(auto* body:responseBodies())body->finishFrame();}
std::vector<EmittedObjectVisual> EmittedObjectWorld::visuals()const {
    std::vector<EmittedObjectVisual> result;result.reserve(objects.size());
    for(const auto& item:objects){const auto& object=*item;
        result.push_back({object.definition->mesh,object.collisionBody?object.collisionBody->graph.nodes.front()->object.worldTransform():object.world,object.definition->scale,object.alpha});}
    return result;
}
}
