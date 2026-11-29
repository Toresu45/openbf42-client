// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_level_objects143.hpp"
#include "network_client_level143.hpp"
#include "collision_geometry.hpp"
#include "lens_flare.hpp"

namespace bf {
void originalPrecacheLevelObjects143(const ObjectGameContext& game,ObjectTemplateRegistry& templates,
    const ObjectIdentityRegistry& identities,const OriginalLevelObjectServices143& services){
    for(int team=1;team<=2;++team){
        auto skin=templates.find(game.teamSkin(team));if(!skin)continue;
        for(unsigned i=0;i<3;++i){
            demand(bool(services.create),"Level skin precache needs the original object factory");
            auto object=services.create(skin);
            demand(object.object&&object.initialize&&object.destroy,"Incomplete level skin lifecycle");
            object.initialize();object.destroy();
        }
    }
    for(const auto& [id,name]:game.kitTemplates())if(auto kit=templates.find(name)){
        demand(bool(services.precache),"Level kit precache needs its template virtual");services.precache(kit);
    }
    for(auto* definition:identities.objectsToPrecache())if(definition){
        // The registry retains ownership; list entries preserve exact template
        // identity, duplicates and nulls, rather than being re-sorted by name.
        auto retained=templates.find(definition->id());
        demand(retained.get()==definition,"Precache list contains an unowned template");
        demand(bool(services.precache),"Level object precache needs its template virtual");services.precache(retained);
    }
}
void originalUpdateObjectComponents143(ObjectNode& object){
    if(!object.geometry)return;
    auto* geometry=object.geometry;const auto& transform=object.worldTransform();
    demand(bool(geometry->setTransformation),"Direct geometry lacks its original transformation receiver");
    geometry->setTransformation(transform);
}
void originalUpdateLoadedObjectComponents143(const ObjectIdentityRegistry& identities){
    for(const auto& [id,object]:identities.allRegisteredObjects()){
        demand(object,"Null original registered object");originalUpdateObjectComponents143(*object);
    }
}
}

namespace bf::net {
NetworkLevelObjects143::NetworkLevelObjects143(NetworkClientLevel143& level,NetworkLevelObjectServices143 services)
    :level_(level),services_(std::move(services)){
    ObjectCommandServices commands;
    commands.activeObject=[this]{return active_;};commands.setActiveObject=[this](auto* object){active_=object;};
    commands.resolveObject=services_.resolveObject;
    const auto namedOwner=[this](ObjectNode& object)->ObjectSimpleOwner136&{
        auto* owner=level_.contentObjects().simpleOwner(object);
        demand(owner,"Selected object requires its concrete name storage");return *owner;
    };
    commands.objectName=[namedOwner](ObjectNode& object)->const std::string&{return namedOwner(object).name();};
    commands.setObjectName=[namedOwner](ObjectNode& object,const std::string& name){namedOwner(object).setName(name);};
    commands.setSpawnerTeam=[this,namedOwner](ObjectNode& object,int32_t team){
        namedOwner(object).setSpawnerTeam(team,level_.runtime().content().gameStatusAtLevel);
    };
    commands.setSpawnerGroup=[namedOwner](ObjectNode& object,int32_t group){namedOwner(object).setSpawnerGroup(group);};
    commands.objectTemplate=[this](auto& object){auto* owner=level_.contentObjects().simpleOwner(object);
        demand(owner,"Static selection requires its concrete original owner");return owner->definition();};
    commands.setActiveTemplate=[this](auto definition){level_.runtime().objects().select(std::move(definition));};
    ObjectCommandCreationServices creation;
    creation.activeTemplate=[this]{return level_.runtime().objects().active();};
    creation.resolveTemplate=[this](const auto& name){return level_.runtime().objects().find(name);};
    creation.overwritesUnusedInitialPosition=[this](const ObjectTemplateDeclaration& d){
        if(!level_.cachedManagerCamera()||d.templateClass!=0x947e||!d.children.empty()||
           (d.simplePhysicsFlags&1)||d.geometryName.empty()||d.geometryName.find(':')!=std::string::npos)return false;
        const auto mesh=level_.runtime().geometry().find(d.geometryName);
        return mesh&&mesh->geometryClass==SceneryGeometryClass::StandardMesh;
    };
    creation.createObject=[this](auto definition){auto value=level_.contentObjects().create(std::move(definition));
        auto* object=value.object;demand(object,"Original static factory returned no object");created_.emplace(object,std::move(value));return object;};
    creation.moveObjectToCameraMatrix=[this](auto& object){
        ObjectCameraPlacementServices camera;camera.cameraTransformation=services_.cameraTransformation;
        camera.queryGeometry=[](auto& node){return node.geometry!=nullptr;};
        camera.queryObject=[](auto& node){return &node;};camera.queryLodObject=[](auto& node){return node.lod?&node:nullptr;};
        camera.getChild=[this](auto& node){return node.child(*level_.constructionServices().common.traversal);};
        camera.boundingRadius=[this](auto& node){return node.boundingRadius(*level_.constructionServices().common.traversal);};
        return originalObjectCameraPlacement(object,camera);
    };
    creation.initializeObject=[this](auto& object){auto& instance=created_.at(&object);
        demand(bool(instance.initialize),"Static object lacks original init");instance.initialize();};
    creation.queryObjectAfterInit=[this](auto& object){demand(level_.contentObjects().simpleOwner(object),"Static object lacks recovered IObject query");};
    commands.creation=std::move(creation);commands_=std::make_unique<ObjectCommandRuntime>(std::move(commands));
}
AiStartupCommandResult NetworkLevelObjects143::command(const AiStartupCommand& command){
    if(canonical(command.name)!="sky.setsun")return commands_->dispatch(command);
    if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
    if(!command.args.empty()&&!selectedSun_){
        if(auto* sun=services_.resolveObject(command.args.front())){
            auto* holder=level_.contentObjects().simpleOwner(*sun);
            demand(holder&&holder->definition()->lensFlare,"Sky sun requires its authored LensFlare template");
            sun->updateFlags(8);selectedSun_=command.args.front();
            holder->definition()->lensFlare->isSun=true;
        }
    }
    return {AiStartupCommandStatus::Applied,{}};
}
bool NetworkLevelObjects143::phase(NetworkJoinLoadPhase phase){
    if(phase==NetworkJoinLoadPhase::PrecacheLevelObjects){
        originalPrecacheLevelObjects143(level_.runtime().game(),level_.runtime().objects(),level_.identities(),{
            [this](auto definition){return level_.contentObjects().create(std::move(definition));},
            [this](auto definition){level_.contentObjects().precacheTemplate(std::move(definition));}});return true;
    }
    if(phase==NetworkJoinLoadPhase::InitializeLoadedObjects){originalUpdateLoadedObjectComponents143(level_.identities());return true;}
    return false;
}
}
