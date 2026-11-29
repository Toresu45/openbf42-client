// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_vehicle_effects180.hpp"
#include "object_effect_template141.hpp"
#include "object_physics_owner140.hpp"
#include "object_simple_owner136.hpp"
#include "object_spring151.hpp"
#include "object_template_registry.hpp"
#include "object_world_registry.hpp"
#include "particle_effects.hpp"

namespace bf {
namespace {
uint64_t effectOwner(uint32_t object){return uint64_t(6)<<60|object;}
bool activeBranch(const ObjectNode& object){
    for(auto* ancestor=&object;ancestor;ancestor=ancestor->parent)
        if(ancestor->destroyed||(ancestor->flags&1))return false;
    return true;
}
}
void RemoteVehicleEffects180::update(const ObjectWorldRegistry& world,const std::function<ObjectSimpleOwner136*(ObjectNode&)>& find,ParticleScene& scene){
    ++tick_;
    for(const auto& [id,node]:world.updateObjects()){
        const bool spring=node->templateClass==0x9481;
        if(!spring&&node->templateClass!=0x9474)continue;
        auto* owner=find(*node);
        if(!owner||!node->parent)continue;
        if(!activeBranch(*node)){
            if(auto* s=owner->spring())s->contacts={};
            continue;
        }
        auto& root=node->root();auto* rootOwner=find(root);
        auto* body=rootOwner&&rootOwner->pco()?rootOwner->dynamicPhysics():nullptr;
        if(!body)continue;
        const auto follow=[&](uint32_t object,ObjectNode& effect,const ObjectTemplateDeclaration& definition,bool start){
            auto it=active_.find(object);
            if(it==active_.end()){
                if(!start)return;
                scene.start(effectOwner(object),definition.name,effect.worldTransform(),body->linear.velocity);
                it=active_.emplace(object,tick_).first;
            }
            it->second=tick_;
            scene.followRigidBody(effectOwner(object),effect.worldTransform(),root.worldPosition(),body->linear.velocity,body->rotationalSpeed);
        };
        if(!spring){
            const auto definition=owner->definition();
            if(definition->effect&&definition->effect->minimumDepth>=0)follow(id,*node,*definition,true);
            continue;
        }
        std::optional<int> previous;
        int material=-1;bool absent=false;
        owner->spring()->contacts.update([&](int oldSurface,int surface,bool lost){previous=oldSurface;material=surface;absent=lost;});
        for(auto* child=node->firstChild;child;child=child->sibling){
            if(child->templateClass!=0x9474||child->destroyed)continue;
            auto* childOwner=find(*child);if(!childOwner)continue;
            const auto definition=childOwner->definition();
            if(!definition->effect||definition->effect->minimumDepth>=0)continue;
            const auto object=childOwner->identity()->id;
            const auto message=previous?originalSpringEffectMessage(*previous,material,absent,definition->effect->workOnMaterials):std::optional<bool>{};
            // Omit stopped children from this generation. Their existing detached particles finish normally.
            if(!message||*message)follow(object,*child,*definition,message.value_or(false));
        }
    }
    for(auto i=active_.begin();i!=active_.end();){
        if(i->second==tick_){++i;continue;}
        scene.stop(effectOwner(i->first));i=active_.erase(i);
    }
}
}
