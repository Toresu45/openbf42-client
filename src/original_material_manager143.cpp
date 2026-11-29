// SPDX-License-Identifier: GPL-3.0-or-later
#include "original_material_manager143.hpp"
#include "original_console_float.hpp"
#include "binary.hpp"
#include "rfa.hpp"
#include <cmath>
#include <sstream>
namespace bf {
const OriginalMaterialManager143::Material* OriginalMaterialManager143::getMaterialPtr(uint32_t id)const{
    const auto found=materials_.find(id);return found==materials_.end()?nullptr:&found->second;
}
const OriginalMaterialManager143::Cell* OriginalMaterialManager143::getCell(uint32_t attack,uint32_t defense)const{
    const auto found=cells_.find({attack,defense});return found==cells_.end()?nullptr:&found->second;
}
OriginalMaterialManager143::Cell* OriginalMaterialManager143::getCreateCell(uint32_t attack,uint32_t defense){
    if(attack==UINT32_MAX||defense==UINT32_MAX)return nullptr;
    return &cells_.try_emplace({attack,defense}).first->second;
}
void OriginalMaterialManager143::setEffect(Cell& cell,const std::string& name,float angle,const TemplateLookup& lookup){
    demand(bool(lookup),"Material effect requires actual ObjectTemplateManager lookup");
    // MMCell535580 resolves now, not when a later projectile is created.
    if(auto object=lookup(name))cell.effects.emplace(angle,std::move(object));
}
AiStartupCommandResult OriginalMaterialManager143::dispatch(const AiStartupCommand& command,const TemplateLookup& lookup){
    auto name=canonical(command.name);if(name.rfind("materialmanager.",0)!=0)return {};
    name=name.substr(16);
    for(const auto* property:{"material","materialdefgroup","materialattgroup","materialdamage","materialfriction","materialelasticity","materialresistance","attgroup","defgroup","damagemod"})
        if(name==std::string("set")+property){name=property;break;}
    const auto& args=command.args;
    auto number=[&](size_t index){float out=0;std::istringstream in(args.at(index));
        demand(readOriginalConsoleFloat(in,out)&&std::isfinite(out),"Material command needs a defined finite float");return out;};
    auto unsignedNumber=[&](size_t index){uint32_t out=0;std::istringstream in(args.at(index));
        demand(bool(in>>out),"Material command needs a defined unsigned integer");return out;};
    auto signedNumber=[&](size_t index){int32_t out=0;std::istringstream in(args.at(index));
        demand(bool(in>>out),"Material group needs a defined signed integer");return uint32_t(out);};
    auto count=[&](size_t n){demand(args.size()==n,"Unsupported MaterialManager argument count/getter");};
    try{
        if(name=="material"){
            count(1);const auto id=unsignedNumber(0);materials_.try_emplace(id);material_=id;
        }else if(name=="materialdefgroup"||name=="materialattgroup"||name=="materialdamage"||name=="materialfriction"||name=="materialelasticity"||name=="materialresistance"){
            count(1);auto at=materials_.find(material_);
            demand(at!=materials_.end(),"Material property needs an actual selected Material; original null dereference is not emulated");
            auto& m=at->second;
            if(name=="materialdefgroup")m.defense=signedNumber(0);
            else if(name=="materialattgroup")m.attack=signedNumber(0);
            else if(name=="materialdamage")m.damage=number(0);
            else if(name=="materialfriction")m.friction=number(0);
            else if(name=="materialelasticity")m.elasticity=number(0);
            else m.resistance=number(0);
        }else if(name=="attgroup"||name=="defgroup"){
            count(1);(name=="attgroup"?attack_:defense_)=unsignedNumber(0);
        }else if(name=="damagemod"){
            count(1);const float amount=number(0);auto* cell=getCreateCell(attack_,defense_);
            demand(cell,"Material damage modifier requires selected attack/defense groups");cell->damageMod=amount;
        }else if(name=="setcell"){
            demand(args.size()==2||args.size()==3,"Material setCell needs group, damage and optional effect");
            const auto defense=unsignedNumber(0);const float amount=number(1);
            if(auto* cell=getCreateCell(attack_,defense)){
                cell->damageMod=amount;if(args.size()==3)setEffect(*cell,args[2],1,lookup);
            }
        }else if(name=="seteffecttemplate"){
            demand(args.size()==1||args.size()==2,"Material effect needs template and optional angle");
            const float angle=args.size()==2?number(1):1;
            auto* cell=getCreateCell(attack_,defense_);demand(cell,"Material effect requires selected groups");
            setEffect(*cell,args[0],angle,lookup);
        }else return {};
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& error){return {AiStartupCommandStatus::Rejected,error.what()};}
}
}
