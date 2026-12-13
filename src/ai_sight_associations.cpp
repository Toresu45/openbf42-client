// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sight_associations.hpp"
#include "ai_sight_query.hpp"
#include <stdexcept>
namespace bf {
const AiSightAssociations::Binding& AiSightAssociations::identity(const void* value) const{
    auto i=identities_.find(value);
    if(!value||i==identities_.end())throw std::logic_error("AI sight identity association is unresolved");
    return objects_.at(i->second);
}
void AiSightAssociations::bindNoAi(ObjectNode& object){
    if(objects_.count(&object))throw std::logic_error("AI sight object association already exists");
    objects_.emplace(&object,Binding{});
}
void AiSightAssociations::bindAi(ObjectNode& object,const void* value,const void* primary,
        std::optional<std::shared_ptr<const AiTemplatePlugin>> cover){
    if(!value||!primary)throw std::invalid_argument("AI sight concrete identities must not be null");
    if(objects_.count(&object)||identities_.count(value))throw std::logic_error("AI sight association already exists");
    if(cover&&*cover&&((*cover)->type!="Cover"||(*cover)->slot!=0||!(*cover)->cover||(*cover)->retired))
        throw std::invalid_argument("AI sight Cover declaration is invalid");
    objects_.emplace(&object,Binding{value,primary,std::move(cover)});
    identities_.emplace(value,&object);
}
void AiSightAssociations::erase(ObjectNode& object){
    auto i=objects_.find(&object);if(i==objects_.end())return;
    if(i->second.identity)identities_.erase(i->second.identity);
    objects_.erase(i);
}
AiSightMetadata AiSightAssociations::metadata() const{
    AiSightMetadata out;
    out.objectAi=[this](ObjectNode& object)->std::optional<const void*>{
        auto i=objects_.find(&object);if(i==objects_.end())return {};
        return i->second.identity;
    };
    out.primary=[this](const void* value){return identity(value).primary;};
    out.coverTransparency=[this](const void* value)->std::optional<float>{
        const auto& binding=identity(value);
        if(!binding.cover)throw std::logic_error("AI sight Cover presence is unresolved");
        const auto& declaration=*binding.cover;
        if(!declaration)return {};
        if(declaration->retired||!declaration->cover)throw std::logic_error("AI sight Cover declaration is retired");
        return declaration->cover->transparency;
    };
    return out;
}
}
