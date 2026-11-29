// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_kit_world.hpp"
#include "soldier_kit_geometry.hpp"
#include "level_object_scripts.hpp"
#include "console_arguments.hpp"
#include "geometry_scale.hpp"
#include "object_template_registry.hpp"
#include "vehicle_model.hpp"
#include <cmath>
#include <sstream>
#include <set>
#include <unordered_set>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V=simd::float3;
float dot(V a,V b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float magnitude(V v){return float(std::sqrt(double(dot(v,v))));}
void finite(V v){demand(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z),"Nonfinite Kit query");}
V cross(V a,V b) {
    return {std::fma(a.y,b.z,-(a.z*b.y)),std::fma(a.z,b.x,-(a.x*b.z)),std::fma(a.x,b.y,-(a.y*b.x))};
}
}
AiStartupCommandResult SoldierKitGeometryCatalog::command(const AiStartupCommand& command) {
    const auto key=canonical(command.name);const auto& args=command.args;
    if(key.rfind("geometrytemplate.",0)!=0)return {AiStartupCommandStatus::Unsupported,{}};
    auto rejected=[](const std::string& message){return AiStartupCommandResult{AiStartupCommandStatus::Rejected,message};};
    if(key=="geometrytemplate.create") {
        if(args.size()!=2)return rejected("GeometryTemplate.create requires class and name");
        const auto name=canonical(args[1]);
        // GeometryTemplateManager::createTemplate0x303610..3640: a duplicate
        // preserves the old declaration and explicitly clears the active one.
        if(definitions.count(name)){active_.clear();return rejected("GeometryTemplate already exists: "+name);}
        active_=name;definitions.emplace(name,SoldierKitGeometryDefinition{
            canonical(args[0]),{},command.source.file,command.source.line,{1,1,1},{}});
    }else if(key=="geometrytemplate.active") {
        if(args.size()!=1)return rejected("GeometryTemplate.active requires a name");
        active_=canonical(args[0]);if(!definitions.count(active_)){active_.clear();return rejected("GeometryTemplate does not exist: "+args[0]);}
    }else if(key=="geometrytemplate.file"||key=="geometrytemplate.scale"||key=="geometrytemplate.setskin") {
        if(active_.empty())return rejected("GeometryTemplate setter has no active template");
        if(key=="geometrytemplate.file"&&args.empty())return {AiStartupCommandStatus::Applied,{}};
        if(args.size()!=1)return rejected("GeometryTemplate property requires one value");
        auto& definition=definitions.at(active_);
        if(key=="geometrytemplate.file")definition.file=canonical(args[0]);
        else if(key=="geometrytemplate.setskin"){
            if(definition.type!="animatedmesh")return rejected("GeometryTemplate.setSkin requires AnimatedMesh");
            definition.skin=canonical(args[0]);
        }
        else {
            try{definition.scale=originalGeometryTemplateScale(args[0]);}
            catch(const std::exception& error){return rejected(error.what());}
        }
    }
    return {AiStartupCommandStatus::Applied,{}};
}
std::shared_ptr<const SoldierKitGeometryCatalog> SoldierKitGeometryCatalog::load(Vfs& assets) {
    auto result=std::make_shared<SoldierKitGeometryCatalog>();
    auto selectors=std::make_shared<ObjectTemplateRegistry>();result->lodSelectors=selectors;
    // A pure non-geometry component file can be omitted from this projection.
    // Prove its include closure has no geometry, console controls or variables;
    // an unknown include/branch must never silently determine a geometry name.
    std::map<std::string,bool> independent;std::set<std::string> checking;
    std::function<bool(const std::string&)> geometryIndependent=[&](const std::string& path){
        if(auto found=independent.find(path);found!=independent.end())return found->second;
        if(!assets.contains(path)||!checking.insert(path).second)return false;
        bool safe=true;unsigned remDepth=0;std::string line;std::istringstream input(assets.text(path));
        while(safe&&std::getline(input,line)) {
            std::istringstream words(line);std::string key;words>>key;key=canonical(key);
            if(key=="beginrem"){++remDepth;continue;}if(key=="endrem"){if(remDepth)--remDepth;else safe=false;continue;}
            if(remDepth||key.empty()||key=="rem")continue;
            if(key=="include") {
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                try {const auto args=originalConsoleArguments(line);
                    if(args.size()!=2){safe=false;continue;}
                    const auto working=path.substr(0,path.find_last_of('/')+1);
                    const auto nested=canonical(std::filesystem::path(AiStartupConsole::resolveRunPath(args[1],true,working)).lexically_normal().generic_string());
                    safe=geometryIndependent(nested);
                }catch(const std::exception&){safe=false;}
            }else safe=key.find('.')!=std::string::npos&&key.rfind("geometrytemplate.",0)!=0&&key.rfind("lodselectortemplate.",0)!=0&&key.rfind("console.",0)!=0&&
                line.find("->")==std::string::npos;
        }
        checking.erase(path);return independent[path]=safe&&remDepth==0;
    };
    AiStartupConsole console([&](const std::string& file)->std::optional<std::string>{
        if(!assets.contains(file))return {};
        if(geometryIndependent(canonical(file)))return std::string();
        // Ignore unrelated engine properties before console substitution. Their
        // registrations belong to other projections; preserve line numbers and
        // original control/run commands for the geometry declaration stream.
        std::istringstream input(assets.text(file));std::ostringstream projected;std::string line;
        while(std::getline(input,line)) {
            std::istringstream words(line);std::string key;words>>key;key=canonical(key);
            const bool property=key.find('.')!=std::string::npos;
            const bool needed=key.rfind("lodselectortemplate.",0)==0||key=="geometrytemplate.create"||key=="geometrytemplate.active"||
                key=="geometrytemplate.file"||key=="geometrytemplate.scale"||key=="geometrytemplate.setskin"||key=="console.userelativepaths";
            const bool redirected=line.find("->")!=std::string::npos;
            projected<<(property&&!needed&&!redirected?std::string():line)<<'\n';
        }
        return projected.str();
    },[&](const AiStartupCommand& command){
        const auto key=canonical(command.name);
        if(key.rfind("geometrytemplate.",0)==0)return result->command(command);
        if(key.rfind("lodselectortemplate.",0)==0){
            // An unsupported selector remains on its original declaration and
            // gates only a model which uses it. Preserve its source diagnostic.
            const auto status=selectors->dispatch(command);
            if(status.status!=AiStartupCommandStatus::Applied)
                result->selectorDiagnostics.push_back({command.source,status.diagnostic});
        }
        return AiStartupCommandResult{AiStartupCommandStatus::Applied,{}};
    });
    console.readProperty=[&assets](const std::string& name){return assets.levelScriptMode.readProperty(name);};
    console.relativePaths=true;console.constant=originalAiStartupConstant;
    // Game::load0x54fc80 runs level Init objects before loadAllConFiles.
    runLevelObjectScripts(assets,assets.levelPrefix(),console);
    std::vector<AiObjectConEntry> files;
    for(const auto& path:assets.names())if(path.rfind("objects/",0)==0)files.push_back({path,true});
    for(const auto& file:originalAiObjectConOrder("",files,false))
        demand(console.run({file}),("Cannot read Kit geometry declarations in "+file).c_str());
    result->diagnostics=std::move(console.diagnostics);
    for(const auto& diagnostic:result->diagnostics) {
        const auto& message=diagnostic.message;
        const bool originalContinuation=diagnostic.originalError||message.rfind("GeometryTemplate already exists: ",0)==0||
            message=="GeometryTemplate setter has no active template";
        demand(originalContinuation,(diagnostic.source.file+":"+std::to_string(diagnostic.source.line)+
            ": Unresolved Kit geometry declaration flow: "+message).c_str());
    }
    return result;
}
std::shared_ptr<const SoldierKitWorldGeometry> SoldierKitWorldGeometry::load(Vfs& assets,
    const std::string& source,const std::map<std::string,std::string>& properties,
    std::shared_ptr<const SoldierKitGeometryCatalog> declarations) {
    auto declared=properties.find("geometry");demand(declared!=properties.end(),(source+": Kit lacks root geometry").c_str());
    if(!declarations)declarations=SoldierKitGeometryCatalog::load(assets);
    auto found=declarations->definitions.find(canonical(declared->second));
    demand(found!=declarations->definitions.end(),(source+": Missing Kit root geometry provider "+declared->second).c_str());
    const auto& definition=found->second;demand(definition.type=="standardmesh"&&!definition.file.empty(),(source+": Unsupported Kit root geometry class "+definition.type).c_str());
    auto out=std::make_shared<SoldierKitWorldGeometry>();out->mesh=definition.file;out->source=definition.source;out->scale=definition.scale;
    out->declarations=std::move(declarations);
    if(out->mesh.rfind("standardmesh/",0)!=0)out->mesh="standardmesh/"+out->mesh;
    if(std::filesystem::path(out->mesh).extension()!=".sm")out->mesh+=".sm";
    if(auto i=properties.find("sethascollisionphysics");i!=properties.end())out->collisionPhysics=std::stoi(i->second)!=0;
    out->geometry=loadVehicleMesh(assets,out->mesh);return out;
}
simd::float4x4 originalKitDropPlacement(const simd::float4x4& soldier,const KitDropQueries& queries) {
    demand(bool(queries.terrain)&&bool(queries.objects),"Kit drop requires both original surface queries");
    auto world=soldier;const V position=soldier.columns[3].xyz;finite(position);
    auto [height,normal]=queries.terrain(position.x,position.z);
    demand(std::isfinite(height),"Nonfinite Kit terrain height");finite(normal);
    float difference=height-position.y;
    if(auto hit=queries.objects(position,V{0,-1000,0})) {
        finite(hit->point);finite(hit->normal);
        const float objectDifference=hit->point.y-position.y;
        if(std::fabs(objectDifference)<std::fabs(difference)){difference=objectDifference;normal=hit->normal;}
    }
    // Keep PPC single-precision add and the unnormalized two cross products.
    // A sloped surface can shrink the basis; normalizing changes retail pose.
    world.columns[3].y=world.columns[3].y+difference;
    const V forward=cross(soldier.columns[0].xyz,normal);
    world.columns[0].xyz=cross(normal,forward);
    world.columns[1].xyz=normal;world.columns[2].xyz=forward;
    return world;
}
std::optional<KitDropSurface> originalKitDropObjectIntersection(V start,V delta,
    const GridSegmentResults& roots,CollisionTraversalContext& context,
    const std::function<bool(ObjectNode&)>& isPlayerControlObject) {
    demand(bool(isPlayerControlObject),"Missing Kit-drop PCO interface query");
    return originalRootObjectIntersection(start,delta,roots,context,[&](ObjectNode& node){return !isPlayerControlObject(node);});
}
std::optional<KitDropSurface> originalRootObjectIntersection(V start,V delta,
    const GridSegmentResults& roots,CollisionTraversalContext& context,const std::function<bool(ObjectNode&)>& accept) {
    finite(start);finite(delta);
    const float length=magnitude(delta);if(length==0)return {};
    const V direction=delta*(1.f/length);
    std::optional<KitDropSurface> selected;float bestSquared=0;
    for(const auto& entry:roots) {
        demand(entry.object&&entry.object->owner,"Null Kit-drop segment candidate");auto& object=*entry.object->owner;
        const V relative=start-object.worldPosition();const float squared=dot(relative,relative);
        if(selected) {
            const float first=object.boundingRadius(context),second=object.boundingRadius(context);
            if(bestSquared<std::fma(-second,first,squared))continue;
        }
        if((object.flags&0x02000200)!=0x02000200||!accept(object))continue;
        auto* geometry=objectQueryGeometry(object,context);if(!geometry||!geometry->faces)continue;
        const float radius=object.boundingRadius(context);
        const float c=std::fma(-radius,radius,squared),b=2.f*dot(relative,direction);
        const float discriminant=std::fma(b,b,-(4.f*c));if(discriminant<=0)continue;
        const float radical=float(std::sqrt(double(discriminant)));
        float far=float(.5*double(float(-b+radical)));if(far<=0)continue;
        float near=float(.5*double(float(-b-radical)));if(near>=length)continue;
        near=std::max(near,0.f);far=std::min(far,length);if(near==far)continue;
        V position=near>0?start+direction*near:start;
        const V span=(start+direction*far)-position;const float distance=magnitude(span);
        demand(std::isfinite(distance)&&distance<2147483648.f,"Kit line subdivision overflow");
        const uint32_t pieces=(uint32_t(std::floor(double(distance)))>>1)+1;
        const V step=span*(1.f/float(pieces));
        for(uint32_t i=0;i<pieces;++i) {
            // ObjectManager's point+normal overload supplies collider argument0.
            // StandardMesh therefore retains its original material90 exclusion.
            if(auto hit=geometry->faces->query(object.worldTransform(),position,step,0)) {
                const V fromStart=hit->point-start;const float next=dot(fromStart,fromStart);
                if(!selected||next<bestSquared){selected=KitDropSurface{hit->point,hit->normal,&object};bestSquared=next;}
                break;
            }
            position+=step;
        }
    }
    return selected;
}
ObjectNode* originalFindKitObject(V position,const BinSphereNode* binary,QuadSphereGrid& quad,
    CollisionTraversalContext& context,float radius) {
    finite(position);demand(std::isfinite(radius)&&radius>=0,"Invalid Kit pickup radius");
    const auto candidates=originalFlag400SphereObjects(position,radius,binary,quad,context);
    float best=100000.f;ObjectNode* selected=nullptr;
    for(auto* object:candidates)if(object->templateClass==kitTemplateClass) {
        const V delta=object->worldPosition()-position;const float squared=dot(delta,delta);
        if(squared<best){best=squared;selected=object;}
    }
    return selected;
}
bool SoldierKitPickupClock::ready(double worldTime) const {
    demand(std::isfinite(worldTime)&&std::isfinite(lastPickup),"Invalid Kit pickup clock");
    return worldTime-double(float(lastPickup))>2.0;
}
void SoldierKitPickupClock::pickedUp(double worldTime) {
    demand(std::isfinite(worldTime),"Invalid Kit pickup clock");lastPickup=double(float(worldTime));
}
}
