// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_projectile_owner143.hpp"
namespace bf {
ObjectProjectileConstruction143 originalConstructProjectileTail143(ObjectNode& object,const ObjectProjectileTemplate143& d,
    uint32_t material,const ObjectProjectileConstructionServices143& services,const std::function<void(float)>& setGravity){
    ObjectProjectileConstruction143 result;
    object.updateFlags(1,0x800);
    if(!d.materialCache){demand(bool(services.getMaterial),"Projectile requires its actual persistent MaterialManager");d.materialCache=services.getMaterial(material);}
    if(!d.startEffectCache){
        demand(bool(services.findTemplate),"Projectile requires its actual effect template registry");
        d.startEffectCache=services.findTemplate(d.startEffectTemplate).get();
        d.endEffectCache=services.findTemplate(d.endEffectTemplate).get();
    }
    if(setGravity)setGravity(d.gravityModifier);
    return result;
}
}
