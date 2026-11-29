// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_commands.hpp"
#include "console_vector.hpp"
#include "console_reused_float.hpp"
#include "collision_geometry.hpp"
#include "geometry_scale.hpp"
#include "scene.hpp"
#include <cmath>
#include <sstream>
namespace bf {namespace {
std::string key(std::string value){for(auto& c:value)if(c>='A'&&c<='Z')c+=32;return value;}
void root(ObjectNode& object){
    demand(!object.parent,"Native Object command currently requires an unattached root");
    // FlagBase's position override delegates to its base for an unlinked flag on a joining client.
    // The other admitted classes share Bundle's four BCompositeObject root pose accessors.
    demand(object.templateClass==0x9479||object.templateClass==0x94af||object.templateClass==0x94b3||
        object.templateClass==0x947e||object.templateClass==0x9471||object.templateClass==0x94a7||object.templateClass==0x94a1||object.templateClass==0x949d||
        object.templateClass==0x94a2||object.templateClass==0x94a4||object.templateClass==0x94a5,
        "Native Object command requires the recovered root transform virtuals");
}
simd::float3 createVector(const std::string& value){
    const auto components=originalConsoleReusedFloatComponents<3>(value,"Object.create");
    return {components[0],components[1],components[2]};
}
}
void originalSetRootObjectPosition(ObjectNode& object,simd::float3 position){
    root(object);object.world.columns[3].xyz=position;object.updatePoseFlags(0x00500020);
    if(object.dirtySpawnGroup)object.dirtySpawnGroup();
}
void originalSetRootObjectTransformation(ObjectNode& object,const simd::float4x4& transformation){
    root(object);object.setRootAbsoluteTransformation(transformation);
}
void originalSetRootObjectRotation(ObjectNode& object,simd::float3 rotation){
    root(object);
    // world::setRotation0x834218 takes the root absolute matrix, resets only
    // its 3x3 rotation, then yaw/pitch/roll and setAbsoluteTransformation.
    auto transformed=object.worldTransform();const auto changed=placementTransform(simd::float3{0,0,0},rotation);
    for(unsigned i=0;i<3;++i)transformed.columns[i].xyz=changed.columns[i].xyz;
    originalSetRootObjectTransformation(object,transformed);
}
ObjectCommandRuntime::ObjectCommandRuntime(ObjectCommandServices services):services_(std::move(services)){}
const std::map<std::string,AiStartupSource>& ObjectCommandRuntime::propertySources(ObjectNode& node)const{
    static const std::map<std::string,AiStartupSource> empty;const auto i=sources_.find(&node);return i==sources_.end()?empty:i->second;
}
void ObjectCommandRuntime::activate(ObjectNode* selected){
    demand(bool(services_.setActiveObject),"Missing actual active-object setter");
    std::shared_ptr<const ObjectTemplateDeclaration> declaration;
    if(selected){demand(bool(services_.objectTemplate),"Missing actual object-template identity");declaration=services_.objectTemplate(*selected);}
    // activateObject0x21698c(false) rejects a template-less object unchanged.
    if(selected&&!declaration)return;
    services_.setActiveObject(selected);
    if(selected){demand(bool(services_.setActiveTemplate),"Missing actual active-template setter");services_.setActiveTemplate(std::move(declaration));}
}
AiStartupCommandResult ObjectCommandRuntime::dispatch(const AiStartupCommand& command){
    const auto name=key(command.name);if(name.rfind("object.",0)!=0)return {AiStartupCommandStatus::Unsupported,{}};
    const auto property=name.substr(7);
    const bool named=property=="name"||property=="setname"||property=="getname";
    const bool saveable=property=="issaveable"||property=="setissaveable"||property=="getissaveable";
    const bool spawnerGroup=property=="setosid";
    const bool spawnerTeam=property=="setteam";
    const bool scale=property=="geometry.scale";
    const bool color=property=="geometry.color";
    if(!named&&!saveable&&!spawnerGroup&&!spawnerTeam&&!scale&&!color&&property!="absoluteposition"&&property!="setabsoluteposition"&&property!="rotation"&&property!="setrotation"&&property!="active"&&property!="create")
        return {AiStartupCommandStatus::Unsupported,"Original Object command/factory phase is not admitted: "+command.name};
    const bool selection=property=="create"||property=="active";
    try{
        if(property=="create"){
            unadmittedSelection_=true;
            demand(command.args.size()<=3,"Object.create accepts template, optional position and optional rotation");
            demand(services_.creation.has_value(),"Missing admitted Object.create factory/initialization owners");
            auto& creation=*services_.creation;
            demand(bool(creation.activeTemplate),"Missing original active-template owner");
            std::shared_ptr<const ObjectTemplateDeclaration> declaration;
            if(command.args.empty())declaration=creation.activeTemplate();
            else{demand(bool(creation.resolveTemplate),"Missing original template-argument lookup");declaration=creation.resolveTemplate(command.args[0]);}
            std::optional<simd::float3> position=simd::float3{0,0,0};
            if(command.args.size()>1){
                try{position=createVector(command.args[1]);}
                catch(const std::runtime_error&){
                    if(!declaration||!creation.overwritesUnusedInitialPosition||
                       !creation.overwritesUnusedInitialPosition(*declaration))throw;
                    position.reset();
                }
            }
            const auto rotation=command.args.size()>2?createVector(command.args[2]):simd::float3{0,0,0};
            ObjectNode* created=nullptr;
            if(declaration){
                demand(bool(services_.setActiveTemplate),"Missing original template activation");services_.setActiveTemplate(declaration);
                if(creation.activeTemplate()){
                    const auto current=creation.activeTemplate();demand(bool(creation.createObject),"Missing actual template createObject virtual");
                    created=creation.createObject(current);
                    if(created){
                        if(position)originalSetRootObjectPosition(*created,*position);
                        else{
                            // A leaf mesh's grid refresh queues its identity. Its radius is local.
                            // The camera overwrites translation before init, so only the dirty flags survive.
                            demand(created->templateClass==0x947e&&!created->parent&&!created->firstChild&&created->geometry,
                                "Object.create requires a directly attached mesh on an independent SimpleObject");
                            created->updatePoseFlags(0x00500020);
                        }
                        originalSetRootObjectRotation(*created,rotation);
                        demand(bool(creation.moveObjectToCameraMatrix),"Missing original camera-placement phase");
                        const auto placed=creation.moveObjectToCameraMatrix(*created);
                        originalSetRootObjectTransformation(*created,placed);
                        created->updateFlags(0x40000,0);
                        demand(bool(creation.initializeObject),"Missing original immediate root initialization");creation.initializeObject(*created);
                        demand(bool(creation.queryObjectAfterInit),"Missing actual post-init IObject query");creation.queryObjectAfterInit(*created);
                        sources_[created]["create"]=command.source;
                    }
                }
            }
            activate(created);unadmittedSelection_=false;return {AiStartupCommandStatus::Applied,{}};
        }
        if(scale||color){
            demand(!unadmittedSelection_&&bool(services_.activeObject),"Geometry property requires a resolved active object");
            auto* object=services_.activeObject();
            auto* geometry=object?object->geometry:nullptr;
            if(object&&!geometry&&object->registeredGeometry){
                geometry=object->registeredGeometry->geometry;
                demand(geometry,"Geometry property requires the registered component interface");
            }
            if(!geometry&&object&&services_.objectTemplate){
                const auto definition=services_.objectTemplate(*object);
                if(definition&&!definition->geometryName.empty())
                    return {AiStartupCommandStatus::Unsupported,"Geometry property needs the selected object's mesh: "+definition->geometryName};
            }
            if(!geometry||(scale?!geometry->queryScale:!geometry->getObjectColor))throw OriginalConsoleError("Method is not active!");
            if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
            if(command.args.empty()){
                if(scale)geometry->queryScale();else geometry->getObjectColor();
            }else{
                if(scale){
                    demand(bool(geometry->setScale),"Active geometry lacks the original scale setter");
                    geometry->setScale(originalGeometryScale(command.args.front(),"Object.geometry.scale"));
                }else{
                    demand(bool(geometry->setObjectColor),"Active geometry lacks the original color setter");
                    const auto rgb=originalConsoleReusedFloatComponents<3>(command.args.front(),"Object.geometry.color");
                    geometry->setObjectColor(simd::float3{rgb[0],rgb[1],rgb[2]});
                }
                sources_[object][property]=command.source;
            }
            return {AiStartupCommandStatus::Applied,{}};
        }
        if(spawnerGroup||spawnerTeam){
            demand(!unadmittedSelection_&&bool(services_.activeObject),"Spawner property requires its selected instance");
            auto* object=services_.activeObject();
            if(!object||object->templateClass!=0x94a1)throw OriginalConsoleError("Method is not active!");
            if(command.args.empty())throw OriginalConsoleError("Too few arguments, the min no of arguments is 1!");
            if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
            int32_t value;std::istringstream argument(command.args.front());
            demand(bool(argument>>value),"Spawner property requires a defined signed integer");
            auto& setter=spawnerTeam?services_.setSpawnerTeam:services_.setSpawnerGroup;
            demand(bool(setter),"Missing spawner property owner");
            setter(*object,value);sources_[object][property]=command.source;
            return {AiStartupCommandStatus::Applied,{}};
        }
        if(named||saveable){
            if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
            demand(!unadmittedSelection_&&bool(services_.activeObject),"Object property requires its selected instance");
            auto* object=services_.activeObject();demand(object,"Object property has no active object");
            if(command.args.empty()){
                if(named){demand(bool(services_.objectName),"Missing active object name getter");services_.objectName(*object);}
                return {AiStartupCommandStatus::Applied,{}};
            }
            if(named){
                demand(bool(services_.setObjectName),"Missing active object name setter");
                services_.setObjectName(*object,originalRetainedConsoleWord(stringArguments_,"name",command.args.front()));
            }else if(saveableArgument_.extract(command.args.front()))object->updateFlags(0x40000);
            else object->updateFlags(0,0x40000);
            sources_[object][named?"name":"issaveable"]=command.source;
            return {AiStartupCommandStatus::Applied,{}};
        }
        demand(command.args.size()==1,"Native Object command requires its recovered one-argument setter form");
        if(property=="active"){
            unadmittedSelection_=true;demand(bool(services_.resolveObject),"Missing actual Object argument lookup");
            activate(services_.resolveObject(command.args[0]));unadmittedSelection_=false;return {AiStartupCommandStatus::Applied,{}};
        }
        demand(!unadmittedSelection_,"Native guard: Object selection crossed an unsupported factory or lookup");
        const auto value=originalConsoleVector3(command.args[0]);
        demand(bool(services_.activeObject),"Missing actual ObjectManager active-object owner");
        auto* object=services_.activeObject();demand(object,"Object setter has no active object");
        if(property=="rotation"||property=="setrotation")originalSetRootObjectRotation(*object,value);
        else originalSetRootObjectPosition(*object,value);
        sources_[object][property]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const OriginalConsoleError&){throw;}
    catch(const std::exception& error){if(selection)unadmittedSelection_=true;return {AiStartupCommandStatus::Rejected,error.what()};}
}
}
