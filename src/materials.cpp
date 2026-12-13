// SPDX-License-Identifier: GPL-3.0-or-later
#include "materials.hpp"
#include <cmath>
#include <charconv>
#include <functional>
#include <set>
#include <sstream>
#include <stdexcept>

namespace bf {
void ContactMaterials::select(uint32_t id,const std::string& source) {
    // MaterialManager::setMaterial, 0x5358dc..0x535958: create only if absent.
    if(!definitions_.count(id))definitions_.emplace(id,Definition{{1,0,0.01f},source,{}});
    selected_=id;
}
void ContactMaterials::assign(Property property,float value,const std::string& source) {
    if(!selected_||!std::isfinite(value))throw std::invalid_argument("Invalid material assignment at "+source);
    auto& definition=definitions_.at(*selected_);
    // Console stores 0x538bd0 / 0x538fc4 / 0x5393b8; no coefficient clamp.
    switch(property) {
        case Property::Friction:definition.values.friction=value;break;
        case Property::Elasticity:definition.values.elasticity=value;break;
        case Property::Resistance:definition.values.resistance=value;break;
    }
    definition.writtenAt.at(size_t(property))=source;
}
ContactMaterials::Lookup ContactMaterials::lookup(uint32_t id) const {
    // All three manager getters try id, then 0, then return 1.0.
    auto found=definitions_.find(id);
    if(found==definitions_.end())found=definitions_.find(0);
    if(found==definitions_.end())return {{1,1,1},std::nullopt};
    return {found->second.values,found->first};
}
namespace {
std::string scriptPath(const std::string& input) {
    auto name=canonical(input);
    std::filesystem::path path(name);
    if(name.empty()||path.is_absolute())throw std::runtime_error("Invalid material script path");
    for(const auto& part:path)if(part=="..")throw std::runtime_error("Material script path traverses parent");
    if(!path.has_extension())path+=".con";
    if(path.extension()!=".con"&&path.extension()!=".inc")throw std::runtime_error("Unsupported material script extension");
    return path.lexically_normal().generic_string();
}
uint32_t unsignedLiteral(const std::string& s) {
    uint32_t n=0;auto result=std::from_chars(s.data(),s.data()+s.size(),n);
    if(result.ec!=std::errc{}||result.ptr!=s.data()+s.size())throw std::runtime_error("Expected unsigned material ID");
    return n;
}
float floatLiteral(const std::string& s) {
    // Strict literal subset; no variable evaluation or arbitrary console execution.
    std::istringstream input(s);input.imbue(std::locale::classic());float n;
    if(!(input>>n)||!std::isfinite(n)||input.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Expected finite material coefficient");
    return n;
}
std::string literalArgument(std::istream& input,const std::string& source) {
    std::string arg;std::getline(input,arg);
    auto first=arg.find_first_not_of(" \t\r"),last=arg.find_last_not_of(" \t\r");
    if(first==std::string::npos)throw std::runtime_error("Missing material command argument at "+source);
    arg=arg.substr(first,last-first+1);
    if(arg.front()=='"') {
        if(arg.size()<2||arg.back()!='"'||arg.find('"',1)!=arg.size()-1)
            throw std::runtime_error("Unsupported material command arguments at "+source);
        arg=arg.substr(1,arg.size()-2); // Preserve CON's Windows path separators.
    } else if(arg.find_first_of(" \t\r\"")!=std::string::npos)
        throw std::runtime_error("Unsupported material command arguments at "+source);
    if(arg.empty())throw std::runtime_error("Empty material command argument at "+source);
    return arg;
}
}
ContactMaterialLoad loadContactMaterials(Vfs& v,const std::string& entry) {
    ContactMaterialLoad result;std::set<std::string> active;size_t bytes=0,runs=0;
    const std::set<std::string> nonContact={"materialmanager.materialattgroup","materialmanager.materialdefgroup",
        "materialmanager.materialdamage","materialmanager.attgroup","materialmanager.defgroup",
        "materialmanager.damagemod","materialmanager.setcell","materialmanager.seteffecttemplate"};
    std::function<void(const std::string&,const std::string&)> run;
    run=[&](const std::string& name,const std::string& caller) {
        if(++runs>1024||active.size()>=32)throw std::runtime_error("Material script recursion/resource limit");
        if(!active.insert(name).second)throw std::runtime_error("Material script cycle: "+name);
        if(!v.contains(name)) {
            result.issues.push_back(caller+": missing script "+name);active.erase(name);return;
        }
        auto text=v.text(name);bytes+=text.size();
        if(bytes>16*1024*1024)throw std::runtime_error("Material script byte limit");
        result.scripts.push_back(v.source(name)+":"+name);
        std::istringstream lines(text);std::string line;size_t number=0;bool comment=false;
        while(std::getline(lines,line)) {
            ++number;if(line.size()>16384)throw std::runtime_error("Material script line limit");
            std::istringstream tokens(line);std::string command;tokens>>command;command=canonical(command);
            if(command=="endrem"){comment=false;continue;}
            if(comment||command.empty()||command=="rem")continue;
            if(command=="beginrem"){comment=true;continue;}
            const auto source=v.source(name)+":"+name+":"+std::to_string(number);
            if(nonContact.count(command)){++result.nonContactCommands;continue;}
            if(command=="run"||command=="materialmanager.material"||command=="materialmanager.materialfriction"||
                command=="materialmanager.materialelasticity"||command=="materialmanager.materialresistance") {
                auto arg=literalArgument(tokens,source);
                if(command=="run")run(scriptPath((std::filesystem::path(name).parent_path()/arg).generic_string()),source);
                else if(command=="materialmanager.material")result.materials.select(unsignedLiteral(arg),source);
                else {
                    auto property=command=="materialmanager.materialfriction"?ContactMaterials::Property::Friction:
                        command=="materialmanager.materialelasticity"?ContactMaterials::Property::Elasticity:ContactMaterials::Property::Resistance;
                    result.materials.assign(property,floatLiteral(arg),source);++result.propertyWrites;
                }
            } else result.issues.push_back(source+": unsupported command "+command);
        }
        if(comment)result.issues.push_back(name+": unterminated comment block");
        active.erase(name);
    };
    const auto name=scriptPath(entry);
    if(!v.contains(name))throw std::runtime_error("Material entry script not found: "+name);
    run(name,"entry");return result;
}
}
