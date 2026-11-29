// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>
#include <memory>
#include <map>
namespace bf {
struct ObjectTemplateDeclaration;
// MaterialManager535774/81747f0 owns these records for its whole lifetime.
// It is constructed empty, populated by the SAME ordered console, and is not
// reloaded or cleared on a level transition (removeAll535978 is a no-op).
class OriginalMaterialManager143 {
public:
    struct Material {
        uint32_t defense=UINT32_MAX,attack=UINT32_MAX;
        float damage=0,friction=1,elasticity=0,resistance=.01f;
    };
    struct Cell {
        float damageMod=1;
        std::map<float,std::shared_ptr<const ObjectTemplateDeclaration>> effects;
    };
    using TemplateLookup=std::function<std::shared_ptr<const ObjectTemplateDeclaration>(const std::string&)>;
    OriginalMaterialManager143()=default;
    OriginalMaterialManager143(const OriginalMaterialManager143&)=delete;
    OriginalMaterialManager143& operator=(const OriginalMaterialManager143&)=delete;
    const Material* getMaterialPtr(uint32_t id)const;
    const Cell* getCell(uint32_t attack,uint32_t defense)const;
    uint32_t selectedMaterial()const{return material_;}
    uint32_t selectedAttack()const{return attack_;}
    uint32_t selectedDefense()const{return defense_;}
    float speedDamageMod()const{return speedDamageMod_;}
    float defaultDamageMod()const{return defaultDamageMod_;}
    size_t materialCount()const{return materials_.size();}
    size_t cellCount()const{return cells_.size();}
    AiStartupCommandResult dispatch(const AiStartupCommand&,const TemplateLookup&);
private:
    std::map<uint32_t,Material> materials_;
    std::map<std::pair<uint32_t,uint32_t>,Cell> cells_;
    uint32_t material_=UINT32_MAX,attack_=UINT32_MAX,defense_=UINT32_MAX;
    float speedDamageMod_=.1f,defaultDamageMod_=0;
    Cell* getCreateCell(uint32_t attack,uint32_t defense);
    void setEffect(Cell&,const std::string&,float,const TemplateLookup&);
};
}
