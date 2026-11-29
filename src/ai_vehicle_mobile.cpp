// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_mobile.hpp"
#include "ai_server_spawn_selection.hpp"
#include "vehicle_physics.hpp"
#include "vehicle_dynamics.hpp"
#include <deque>
namespace bf {
ObjectNode* originalAiVehicleEngine(VehicleCollisionGraph& graph,ObjectNode& object){
    std::deque<ObjectNode*> pending{&object};
    while(!pending.empty()){
        auto* current=pending.front();pending.pop_front();
        if(current->templateClass==0x9493)continue;
        const auto& type=graph.model.nodes.at(graph.index(*current)).type;
        if(type=="engine")return current;
        if(type=="effectbundle"||type=="bfsoldier")continue;
        for(auto* child=current->child(graph.context);child;child=child->sibling)pending.push_back(child);
    }
    return nullptr;
}
AiObjectPhysicsNode originalAiVehicleRootPhysics(AiServerPlacedSpawnWorld& world,VehicleCollisionGraph& graph,
        std::function<uint8_t()> frames){
    auto& body=world.rootBody(graph);
    // SimpleObjectTemplate::setPhysicsNodeComponent 0x19b964 always binds
    // StaticPhysicsNode when hasMobilePhysics is false. An AI Mobile plugin
    // does not require a dynamic PhysicsNode (AITemplateMobile0x666c00).
    if(!graph.nodes.front()->mobile)return originalAiStaticPhysicsNode();
    return {[&graph]{const auto& node=graph.model.nodes.front();
            return node.properties.count("mass")?node.scalar("mass"):1.f;},
        [&body]{return body.sleeping();},[&body,&world,&graph,frames=std::move(frames)]{
            if(frames){body.sleepiness=frames();return;}
            const auto* dynamics=world.dynamics(graph);
            demand(dynamics,"Vehicle wake requires its live simulation parameters");
            body.sleepiness=dynamics->parameters.framesBeforeSleep;},[&body](int v){body.sleepiness=v;}};
}
struct AiVehicleMotionPlugins::Impl {
    // StaticPhysicsNode0x403f4/0x4044c return persistent literal zero vectors,
    // independent of the native placement adapter's unused dynamic storage.
    const V3 staticVelocity={0,0,0};
    AiGeometryBindings geometry;
    AiObjectPhysicsNode physics;
    AiObjectPhysical physical;
    AiObjectMobile mobile;
    Impl(AiServerPlacedSpawnWorld& world,VehicleCollisionGraph& graph,const AiTemplateDefinition& root,
         std::shared_ptr<AiPhysicalTemplateState> physicalTemplate,const AiPathfindingSetup& nav,
         std::function<uint8_t()> sleepFrames,VehicleRootPhysics& body)
        :physics(originalAiVehicleRootPhysics(world,graph,std::move(sleepFrames))),
         physical(graph.nodes.front()->object,physicalTemplate,{&geometry,&graph.context,
             [&world](ObjectNode& object){return world.directArmor(object);},
             [this](ObjectNode&){return &physics;},[this](ObjectNode&){return &physics;}}),
         mobile(graph.nodes.front()->object,graph.nodes.front()->mobile?body.linear.velocity:staticVelocity,
             graph.nodes.front()->mobile?body.angular.velocity:staticVelocity,
             [&graph]{return originalAiVehicleEngine(graph,graph.nodes.front()->object);},root.plugins[2],nav){
        const auto& properties=graph.model.nodes.front().properties;
        auto selected=properties.find("aitemplate");
        demand(selected!=properties.end()&&canonical(selected->second)==canonical(root.name)&&
            root.plugins[1]==physicalTemplate->declaration,
            "Vehicle motion requires its actual root and own shared Physical declaration");
        for(const auto& node:graph.nodes)if(node->object.geometry){
            const auto* n=node.get();auto* geometryIdentity=n->object.geometry;
            geometry.bind(*geometryIdentity,{[n,geometryIdentity]{
                demand(n->object.geometry==geometryIdentity&&n->mesh,"Placed vehicle geometry generation changed");
                return geometryIdentity->localBounds();
            },{}});
        }
    }
};
AiVehicleMotionPlugins::AiVehicleMotionPlugins(AiServerPlacedSpawnWorld& world,VehicleCollisionGraph& graph,
    const AiTemplateDefinition& definition,std::shared_ptr<AiPhysicalTemplateState> cache,const AiPathfindingSetup& nav,
    std::function<uint8_t()> frames)
    :impl_(std::make_unique<Impl>(world,graph,definition,std::move(cache),nav,std::move(frames),world.rootBody(graph))){}
AiVehicleMotionPlugins::~AiVehicleMotionPlugins()=default;
AiObjectPhysical& AiVehicleMotionPlugins::physical(){return impl_->physical;}
AiObjectMobile& AiVehicleMotionPlugins::mobile(){return impl_->mobile;}
}
