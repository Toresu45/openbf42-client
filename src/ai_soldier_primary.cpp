// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_soldier_primary.hpp"
#include "soldier_preview.hpp"
namespace bf {
namespace {
void admitHierarchy(ObjectNode& root,const SoldierVisualDefinition& visual){
    // The authored visual projection does not construct the complete original
    // child ObjectNode graph. Admit only its proven no-child-AI case, and reject
    // any additional runtime hierarchy rather than assuming it has no AI.
    demand(!root.parent&&!root.firstChild&&!root.sibling&&!root.selectChild,
        "Soldier primary owner requires an established unparented runtime root without added child/sibling objects");
    demand(!visual.aiHierarchy.empty()&&visual.aiHierarchy.front().resolved&&
        visual.aiHierarchy.front().aiTemplate==visual.aiTemplate,
        "Soldier AI hierarchy projection is missing or inconsistent");
    for(size_t i=0;i<visual.aiHierarchy.size();++i){
        const auto& node=visual.aiHierarchy[i];
        if(!node.resolved)throw std::runtime_error("Soldier AI hierarchy contains an unresolved authored child: "+node.templateName+" from "+node.source);
        demand(!i||node.aiTemplate.empty(),"Child AI component construction/secondary traversal is not admitted by this Soldier owner");
    }
}
template<class State>std::shared_ptr<State> sharedState(
    std::map<const AiTemplatePlugin*,std::shared_ptr<State>>& states,std::shared_ptr<const AiTemplatePlugin> declaration){
    auto& value=states[declaration.get()];if(!value)value=std::make_shared<State>(std::move(declaration));return value;
}
}
struct AiSoldierPrimaryWorld::Impl {
    AiLiveInformationWorld& live;const AiTemplateRegistry& declarations;
    const AiPathfindingSetup& navigation;AiKitRegistry& kits;AiHandWeaponWorld& weapons;
    AiSoldierPrimaryServices services;
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiPhysicalTemplateState>> physicalStates;
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiUnitTemplateState>> unitStates;
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiArmamentTemplateState>> armamentStates;
    std::map<const AiTemplatePlugin*,std::shared_ptr<AiControlTemplateState>> controlStates;
    struct Record {
        SoldierPreview* actor=nullptr;
        SoldierVisualDefinition visual;
        std::unique_ptr<AiSoldierPhysical> physical;
        std::unique_ptr<AiSoldierMobile> mobile;
        std::unique_ptr<AiSoldierUnit> unit;
        std::unique_ptr<AiSoldierArmament> armament;
        std::unique_ptr<AiSoldierControl> control;
        bool initialized=false,emptySecondaryProven=false;
    };
    std::map<ObjectNode*,std::unique_ptr<Record>> objects;
    Impl(AiLiveInformationWorld& l,const AiTemplateRegistry& d,const AiPathfindingSetup& n,
        AiKitRegistry& k,AiHandWeaponWorld& w,AiSoldierPrimaryServices s):
        live(l),declarations(d),navigation(n),kits(k),weapons(w),services(std::move(s)){}
    Record& get(ObjectNode& root)const{auto i=objects.find(&root);demand(i!=objects.end(),"Soldier AI component is absent");return *i->second;}
};
AiSoldierPrimaryWorld::AiSoldierPrimaryWorld(AiLiveInformationWorld& live,const AiTemplateRegistry& declarations,
    const AiPathfindingSetup& navigation,AiKitRegistry& kits,AiHandWeaponWorld& weapons,AiSoldierPrimaryServices services):
    impl(std::make_unique<Impl>(live,declarations,navigation,kits,weapons,std::move(services))){}
AiSoldierPrimaryWorld::~AiSoldierPrimaryWorld(){clear();}
const void* AiSoldierPrimaryWorld::construct(AiSoldierBinding binding,const SoldierVisualDefinition& visual){
    demand(binding.actor,"Soldier AI construction lacks its actual actor");auto& root=binding.actor->state().object;
    demand(!impl->objects.count(&root)&&!impl->live.attached(root),"Soldier AI generation is already published");
    if(visual.aiTemplate.empty())return nullptr;
    const auto* definition=impl->declarations.definition(visual.aiTemplate);
    demand(definition,"Authored Soldier AI template is unresolved");
    demand(originalAiObjectClass(*definition)==AiObjectClass::PrimaryReal,"Authored Soldier AI class requires an unimplemented shared/secondary owner");
    demand(definition->pluginMask==0x3eu,"Unsupported Soldier AI object-plugin composition");
    const std::array<const char*,5> types{{"Physical","Mobile","Unit","Armament","ControlInfo"}};
    for(unsigned i=1;i<6;++i)demand(definition->plugins[i]&&definition->plugins[i]->slot==i&&definition->plugins[i]->type==types[i-1],
        "Unsupported Soldier AI object-plugin type or slot");
    admitHierarchy(root,visual);
    demand(binding.player&&binding.inventory&&binding.kit,"Soldier AI construction lacks actual association getters");
    auto record=std::make_unique<Impl::Record>();auto* retained=record.get();record->actor=binding.actor;record->visual=visual;
    record->physical=std::make_unique<AiSoldierPhysical>(*binding.actor,sharedState(impl->physicalStates,definition->plugins[1]));
    record->mobile=std::make_unique<AiSoldierMobile>(*binding.actor,definition->plugins[2],impl->navigation);
    AiSoldierUnitServices unit;
    unit.weaponBattleStrength=[this](const HandWeaponState& item){return impl->weapons.strengths(item);};
    unit.armamentWeapons=[retained](uint32_t handle)->const std::vector<AiUnitWeapon*>&{
        demand(bool(retained->armament),"Soldier Unit queried Armament before object-plugin construction");return retained->armament->weapons(handle);
    };
    record->unit=std::make_unique<AiSoldierUnit>(binding,sharedState(impl->unitStates,definition->plugins[3]),impl->kits,std::move(unit));
    record->armament=std::make_unique<AiSoldierArmament>(binding,sharedState(impl->armamentStates,definition->plugins[4]),impl->weapons,
        record->unit.get(),bool(definition->informationTypes&8u));
    record->control=std::make_unique<AiSoldierControl>(*binding.actor,record->visual,sharedState(impl->controlStates,definition->plugins[5]));
    impl->live.attachPrimary(root,0,*definition);impl->objects.emplace(&root,std::move(record));return retained;
}
bool AiSoldierPrimaryWorld::initialize(ObjectNode& root){
    auto& record=impl->get(root);if(record.initialized)return false;
    admitHierarchy(root,record.visual);const auto& services=impl->services;
    AiLiveInformationProviders p;p.time=services.time;p.addToGrid=services.addToGrid;p.removeFromGrid=services.removeFromGrid;p.moveInGrid=services.moveInGrid;
    p.plugins[1]=record.physical->livePlugin(impl->live,p.time);
    p.plugins[2]=record.mobile->livePlugin(impl->live,p.time,services.portals);
    p.plugins[3]=record.unit->livePlugin(impl->live,*record.physical,p.time);
    p.plugins[4]=record.armament->livePlugin(impl->live);
    p.plugins[5]=record.control->livePlugin(impl->live);
    p.physicalUnitUpdate=[unit=record.unit.get()](uint32_t handle){unit->preliminary(handle);};
    impl->live.initialize(root,std::move(p));
    // Original PrimaryReal init traverses after base Real/plugin init. This
    // admitted projection proves no constructed child AI at that boundary.
    record.emptySecondaryProven=true;
    // ObjectManager's original grid phase dispatches through the AI component
    // identity. Pose setters only dirty their state; do not notify here, at
    // player entry, or from the final spawn-position setter.
    record.actor->bindAIGridUpdate(reinterpret_cast<uintptr_t>(&record),[this,object=&root,retained=&record](uintptr_t identity){
        demand(identity==reinterpret_cast<uintptr_t>(retained)&&retained->initialized,
            "Soldier grid notification lost its initialized AI generation");
        impl->live.positionChanged(*object);
    });
    record.initialized=true;return true;
}
bool AiSoldierPrimaryWorld::enter(ObjectNode& root,int team){
    auto& record=impl->get(root);demand(record.initialized,"Soldier AI entry preceded component initialization");
    admitHierarchy(root,record.visual);
    return impl->live.setInitialSide(root,team,{[&record]{return !record.emptySecondaryProven;},[&record]{return &record.unit->armamentUnit();}});
}
void AiSoldierPrimaryWorld::updateObject(ObjectNode& root){
    auto& record=impl->get(root);demand(record.initialized,"Soldier AI update preceded initialization");
    record.unit->updateObject();record.armament->updateObject();
}
bool AiSoldierPrimaryWorld::setTransformation(const AiLiveInformation& info,const simd::float4x4& transform,int side){
    demand(impl->live.lookup(info.handle)==&info&&info.object,"Soldier transform lost its own Information generation");
    auto& record=impl->get(*info.object);
    const auto* owner=impl->live.attached(*info.object);
    demand(record.initialized&&owner,"Soldier transform requires its initialized AI object");
    if(owner->side!=side)return false; // 0x65f088..0x65f090, before the IObject call.
    auto& root=record.actor->state().object;
    demand(&root==info.object&&root.templateClass==0x9493,"Soldier transform lost its actual BFSoldier root");
    root.setRootAbsoluteTransformation(transform);
    return true;
}
bool AiSoldierPrimaryWorld::initializeKit(ObjectNode& root,int type){
    auto& record=impl->get(root);demand(record.initialized,"Soldier Kit cache query preceded AI initialization");
    return impl->kits.initializeFromUnit(type,record.unit->runtime().battleStrength);
}
const void* AiSoldierPrimaryWorld::identity(ObjectNode& root)const{const auto i=impl->objects.find(&root);return i==impl->objects.end()?nullptr:i->second.get();}
ObjectNode* AiSoldierPrimaryWorld::objectForIdentity(const void* id)const{
    for(const auto& [root,record]:impl->objects)if(record.get()==id)return root;
    return nullptr;
}
AiSoldierPhysical& AiSoldierPrimaryWorld::physical(ObjectNode& root)const{return *impl->get(root).physical;}
AiSoldierMobile& AiSoldierPrimaryWorld::mobile(ObjectNode& root)const{return *impl->get(root).mobile;}
AiSoldierUnit& AiSoldierPrimaryWorld::unit(ObjectNode& root)const{return *impl->get(root).unit;}
AiSoldierArmament& AiSoldierPrimaryWorld::armament(ObjectNode& root)const{return *impl->get(root).armament;}
AiSoldierControl& AiSoldierPrimaryWorld::control(ObjectNode& root)const{return *impl->get(root).control;}
bool AiSoldierPrimaryWorld::remove(ObjectNode& root){
    auto i=impl->objects.find(&root);if(i==impl->objects.end())return false;
    // Disconnect the phase producer before releasing its target, but keep
    // component lookup alive throughout Information/grid release.
    if(i->second->initialized)i->second->actor->unbindAIGridUpdate(reinterpret_cast<uintptr_t>(i->second.get()));
    impl->live.removeObject(root);i->second->mobile->releaseObject();impl->objects.erase(i);return true;
}
void AiSoldierPrimaryWorld::clear(){while(!impl->objects.empty())remove(*impl->objects.begin()->first);}
const AiTemplateRegistry& AiSoldierPrimaryWorld::declarations()const{return impl->declarations;}
SoldierPreview& AiSoldierPrimaryWorld::actor(ObjectNode& o)const{return *impl->get(o).actor;}
const AiTemplateDefinition& AiSoldierPrimaryWorld::definition(ObjectNode& o)const{
    return *impl->declarations.definition(impl->get(o).visual.aiTemplate);
}
size_t AiSoldierPrimaryWorld::size()const{return impl->objects.size();}
}
