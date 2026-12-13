// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_cover_scene.hpp"
#include "ai_cover_information.hpp"
#include "ai_object_physical.hpp"
#include "scenery_geometry.hpp"
#include "collision_transform.hpp"
#include "vehicle_damage.hpp"
#include <set>
namespace bf {
struct AiInfantryCoverScene::Impl {
    struct Node{
        const SceneObject* source=nullptr;
        ObjectNode object;ObjectLod lod;
        std::unique_ptr<MeshCollisionBinding> mesh;
        std::unique_ptr<StandardMeshInstance> geometryInstance;
        std::unique_ptr<ArmorState> armor;
        std::unique_ptr<AiCoverObject> cover;
        std::unique_ptr<AiCoverInformation> coverInfo;
        std::unique_ptr<AiObjectPhysical> physical;
        AiCoverSelectionInformation view;
        V3 position{};
    };
    AiLiveInformationWorld* live=nullptr;
    std::vector<Node> nodes;
    std::vector<ObjectNode*> attached;
    std::map<ObjectNode*,Node*> ai;
    std::map<std::string,uint32_t> selections;
    AiObjectPhysicsNode staticNode=originalAiStaticPhysicsNode();
    AiGeometryBindings geometry;PortalMeshBindings portals;CollisionTraversalContext traversal;
    AiObjectSightSampleBindings sample;AiObjectSightSampleWorkspace workspace;
    ~Impl(){if(live)for(auto it=attached.rbegin();it!=attached.rend();++it)live->removeObject(**it);}
    const AiCoverSelectionInformation* view(const AiLiveInformation& r){
        auto i=ai.find(r.object);if(i==ai.end())return nullptr;
        auto& n=*i->second;auto& v=n.view;
        if(v.real==&r&&(!n.physical||v.physical))return &v;
        v.real=&r;v.cover=n.cover.get();v.objectTemplateName=[&n]()->const std::string&{return n.source->name;};
        if(n.physical){const auto h=r.handle;
            v.physical=AiCoverSelectionPhysical{[&n,h]{return n.physical->localBounds(h);},[&n,h]{return n.physical->radius(h);}};
            v.health=[&n,h]{return n.physical->health(h);};v.strengthType=[&n,h]{return n.physical->strengthType(h);};
        }
        return &v;
    }
};
AiInfantryCoverScene::AiInfantryCoverScene():impl_(std::make_unique<Impl>()){}
AiInfantryCoverScene::~AiInfantryCoverScene()=default;
const AiCoverSelectionInformation* AiInfantryCoverScene::information(const AiLiveInformation& r){return impl_->view(r);}
void AiInfantryCoverScene::load(Vfs& assets,const Scene& scene,const SceneAiHierarchies& hierarchy,const AiTemplateRegistry& templates,AiLiveInformationWorld& live,
    AiEnvironmentGrids& grids,const std::function<double()>& time){
    auto& p=*impl_;demand(!p.live,"Duplicate Cover scene initialization");p.live=&live;p.nodes.resize(scene.objects.size());
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiCoverTemplateState>> covers;
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiPhysicalTemplateState>> bodies;
    std::vector<const AiTemplateDefinition*> declarations(scene.objects.size());std::vector<bool> needed(scene.objects.size());
    std::vector<ObjectNode*> last(scene.objects.size());
    // A DistanceSelector can choose an interior or exterior mesh. For the
    // portal fallback that searches specifically for another LodObject, all
    // choices are equivalent if none of the authored branches contains one.
    std::map<std::string,bool> withoutLod;
    std::function<bool(const std::string&)> noLodInBranch=[&](const std::string& name){
        auto [known,inserted]=withoutLod.emplace(name,false);
        if(!inserted)return known->second;
        auto it=hierarchy.find(name);
        if(it==hierarchy.end()||it->second.type.empty()||it->second.type=="lodobject")return false;
        const auto& children=it->second.children;
        return known->second=std::all_of(children.begin(),children.end(),noLodInBranch);
    };
    auto enabled=[](const SceneObject& o,const char* property){
        const auto i=o.properties.find(property);return i!=o.properties.end()&&std::stoi(i->second)!=0;};
    for(size_t index=0;index<scene.objects.size();++index){
        const auto& source=scene.objects[index];auto& node=p.nodes[index];node.source=&source;auto& obj=node.object;
        const auto next=source.properties.find("aitemplate");
        if(next!=source.properties.end()){
            const auto* d=templates.definition(next->second);
            // Neutral non-common objects do not eagerly publish an Information.
            if(d&&d->commonKnowledge&&d->plugins[0]&&(d->informationTypes&0x2000u)){
                demand(!d->secondary&&(d->pluginMask&~3u)==0,"Unsupported common Cover composition");
                declarations[index]=d;needed[index]=true;
            }
        }
        obj.relative=source.parent<0?matrix_identity_float4x4:source.relative;
        obj.world=source.parent<0?matrix_identity_float4x4:originalMatrixMultiply(source.relative,p.nodes[size_t(source.parent)].object.world);
        obj.flags=ObjectNode::boundsDirty;
        if(source.parent<0)obj.flags|=ObjectNode::rootFlag;
        else {
            const auto parent=size_t(source.parent);needed[index]=needed[index]||needed[parent];
            auto& up=p.nodes[parent].object;obj.parent=&up;
            if(last[parent])last[parent]->sibling=&obj;else up.firstChild=&obj;
            last[parent]=&obj;if(up.lod)up.lod->children.push_back(&obj);
        }
        if(source.type=="lodobject"){
            obj.templateClass=lodObjectTemplateClass;obj.lod=&node.lod;
            auto binding=source.properties.find("lodselector");
            if(binding!=source.properties.end()){
                auto selector=scene.lodSelectorClasses.find(canonical(binding->second));
                if(selector!=scene.lodSelectorClasses.end())node.lod.selectorClass=selector->second;
            }
            if(auto it=hierarchy.find(source.name);it!=hierarchy.end()&&node.lod.selectorClass){
                const auto& children=it->second.children;
                node.lod.childrenHaveNoLodObjects=std::all_of(children.begin(),children.end(),noLodInBranch);
            }
            node.lod.relativeLevel=[&source](const ObjectNode&)->uint32_t{
                auto selector=source.properties.find("lodselector");
                throw std::runtime_error(source.source+": "+source.name+": missing scenery cover LOD selector "+(selector==source.properties.end()?"(absent)":selector->second));
            };
        }
        else if(source.type=="playercontrolobject")obj.templateClass=playerControlTemplateClass;
        if(enabled(source,"hascollisionphysics"))obj.flags|=0x200;
    }
    std::map<std::string,std::shared_ptr<const PortalMeshData>> portalData;
    for(const auto& instance:scene.instances){
        if(!needed.at(instance.sceneObject))continue;
        auto& n=p.nodes.at(instance.sceneObject);const auto& mesh=scene.meshes.at(instance.mesh);
        auto& selection=p.selections[instance.mesh];
        const bool standard=instance.mesh.rfind("standardmesh/",0)==0;
        const auto kind=standard?MeshCollisionBinding::Kind::Standard:MeshCollisionBinding::Kind::Tree;
        n.mesh=std::make_unique<MeshCollisionBinding>(mesh.collisionLods,selection,kind);
        if(standard)n.mesh->standardScale=instance.meshScale;
        else n.mesh->treeWorld=treeCollisionTransform(n.source->world,instance.meshScale);
        n.mesh->geometry.queryScale=[scale=instance.meshScale]()->std::optional<V3>{return scale;};
        auto declaration=std::make_shared<SceneryGeometryTemplate>();
        declaration->geometryClass=standard?SceneryGeometryClass::StandardMesh:SceneryGeometryClass::TreeMesh;
        declaration->file=scene.authoredMeshFiles.at(instance.mesh);
        declaration->scale=instance.meshTemplateScale;
        n.geometryInstance=std::make_unique<StandardMeshInstance>(declaration,mesh.bounds);
        n.geometryInstance->setScale(instance.meshScale);
        n.mesh->geometry.radius=[&n]{return n.geometryInstance->radius();};
        p.geometry.bind(n.mesh->geometry,n.geometryInstance->aiOperations());
        if(standard){
            auto [it,fresh]=portalData.try_emplace(instance.mesh);
            if(fresh)try{
                if(auto read=readStandardMeshPortals(assets.read(instance.mesh)))it->second=std::make_shared<PortalMeshData>(std::move(*read));
            }catch(const std::exception& e){throw std::runtime_error(instance.mesh+": "+e.what());}
            if(it->second)p.portals.bind(n.object,it->second);
        }
        n.object.geometry=&n.mesh->geometry;p.sample.bind(*n.mesh,mesh.collisionLods,selection);
    }
    // The viewer projects only highest LOD geometry. Check the complete
    // authored hierarchy when deciding whether any AI secondary is owed.
    std::map<std::string,bool> noSecondary;
    std::set<std::string> visiting;
    std::function<bool(const std::string&)> check=[&](const std::string& name){
        if(auto i=noSecondary.find(name);i!=noSecondary.end())return i->second;
        demand(visiting.insert(name).second,"Recursive Cover template");
        auto it=hierarchy.find(name);demand(it!=hierarchy.end(),("Missing Cover child "+name).c_str());
        bool valid=true;if(!it->second.aiTemplate.empty()){
            auto* d=templates.definition(it->second.aiTemplate);valid=!d||!d->secondary;}
        for(const auto& child:it->second.children)valid=check(child)&&valid;
        visiting.erase(name);return noSecondary[name]=valid;
    };
    for(size_t i=0;i<p.nodes.size();++i){
        auto* d=declarations[i];if(!d)continue;
        auto& n=p.nodes[i];const auto& source=*n.source;
        demand(!enabled(source,"hasmobilephysics")&&!enabled(source,"hasrotationalphysics"),"Mobile scenery Cover needs its live vehicle owner");
        if(enabled(source,"hasarmor")){
            VehicleNode declaration;declaration.properties=source.properties;
            n.armor=std::make_unique<ArmorState>(ArmorParameters::fromNode(declaration));
        }
        auto armor=[&n](ObjectNode& o)->const ArmorState*{demand(&o==&n.object,"Wrong Cover Armor owner");return n.armor.get();};
        auto& c=covers[d->plugins[0].get()];if(!c)c=std::make_shared<AiCoverTemplateState>(d->plugins[0]);
        n.cover=std::make_unique<AiCoverObject>(n.object,c,AiCoverServices{&p.geometry,&p.portals,&p.traversal,&assets,armor});
        n.coverInfo=std::make_unique<AiCoverInformation>(*n.cover);
        AiLiveInformationProviders s;s.time=time;s.plugins[0]=n.coverInfo->livePlugin(live,time);
        if(const auto& def=d->plugins[1]){
            auto& b=bodies[def.get()];if(!b)b=std::make_shared<AiPhysicalTemplateState>(def);
            auto physics=[&p](ObjectNode&){return &p.staticNode;};
            n.physical=std::make_unique<AiObjectPhysical>(n.object,b,AiObjectPhysicalServices{&p.geometry,&p.traversal,armor,physics,physics});
            s.plugins[1]=n.physical->livePlugin(live,time);
        }
        s.addToGrid=[&grids](int side,bool unit,uint32_t h){grids.grid(side,unit).addInfo(h);};
        s.moveInGrid=[&grids](int side,bool unit,uint32_t h){grids.grid(side,unit).updatePosition(h);};
        s.removeFromGrid=[&grids](int side,bool unit,uint32_t h){grids.grid(side,unit).removeInfo(h);};
        const bool noChildren=check(source.name);
        s.sharedHierarchyHasNoSecondaryAi=[noChildren]{return noChildren;};
        p.ai[&n.object]=&n;live.attachPrimaryShared(n.object,0,*d);p.attached.push_back(&n.object);
        live.initialize(n.object,std::move(s));
    }
    for(auto& n:p.nodes){n.object.relative=n.source->relative;n.object.world=n.source->world;n.position=n.object.worldPosition();}
    for(auto* o:p.attached)live.positionChanged(*o);

}
const void* AiInfantryCoverScene::identity(ObjectNode& o)const{
    const auto i=impl_->ai.find(&o);return i==impl_->ai.end()?nullptr:i->second->source;
}
void AiInfantryCoverScene::bindSampling(AiInfantryTakeCoverPlanServices& s){
    auto& p=*impl_;s.sampleTraversal=&p.traversal;s.sampleBindings=&p.sample;s.sampleWorkspace=&p.workspace;
    s.coverSampleTarget=[&p](uint32_t h){
        auto* r=p.live->lookup(h);
        demand(r,"Sampling an observed zero-portal Cover requires the original object's collision mesh");
        const auto found=p.ai.find(r->object);
        demand(found!=p.ai.end(),"Sampling a placed vehicle's zero-portal Cover requires its collision mesh");
        auto& n=*found->second;
        return AiObjectSightSampleTarget{[&n]{return &n.object;},[&n,&p]{return n.object.boundingRadius(p.traversal);},
            [&n]()->const V3&{return n.position;}};};
}
}
