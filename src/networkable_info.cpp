// SPDX-License-Identifier: GPL-3.0-or-later
#include "networkable_info.hpp"
#include "vfs.hpp"
#include "binary.hpp"
#include <cmath>
#include <sstream>
namespace bf {
int32_t NetworkableInfo::id()const{demand(id_.has_value(),"NetworkableInfo ID has not been assigned by its actual manager");return *id_;}
void NetworkableInfo::setPriority(float value){
    // Original ble is !CR.GT, so unordered stores NaN; do not fmin/clamp it.
    priority_=value>255.f?255.f:value;
}
const NetworkableInfo* NetworkableInfoManager::getInfo(const std::string& name)const{
    if(name.empty())return nullptr;
    const auto i=names_.find(name);if(i==names_.end())return nullptr;
    i->second->used_=true;return i->second.get();
}
const NetworkableInfo* NetworkableInfoManager::getInfo(int32_t id)const{
    const auto i=ids_.find(id);if(i==ids_.end())return nullptr;
    i->second->used_=true;return i->second;
}
NetworkableInfo* NetworkableInfoManager::createNewInfo(const std::string& name,AiStartupSource source){
    if(names_.count(name)){active_=nullptr;return nullptr;}
    auto created=std::make_unique<NetworkableInfo>();created->name_=name;created->source=std::move(source);
    auto* result=created.get();names_.emplace(name,std::move(created));
    result->id_=int32_t(nextId_++);result->used_=false;ids_.emplace(result->id(),result);active_=result;
    demand(bool(workingFile),"NetworkableInfo creation requires actual mainConsole working file after publication");
    auto file=workingFile();if(!file.empty())files_.emplace(result->id(),std::move(file));
    return result;
}
void NetworkableInfoManager::setActive(const NetworkableInfo* info){active_=const_cast<NetworkableInfo*>(info);}
std::vector<const NetworkableInfo*> NetworkableInfoManager::usedTemplates()const{
    std::vector<const NetworkableInfo*> result;
    for(const auto& entry:ids_)if(entry.second->used_.value_or(false))result.push_back(entry.second);
    return result;
}
std::string NetworkableInfoManager::workingFolderAndFile(const std::string& name)const{
    const auto* info=getInfo(name);if(!info)return {};
    const auto i=files_.find(info->id());return i==files_.end()?std::string{}:i->second;
}
std::unique_ptr<NetworkableInfoManager> originalCreateNetworkableInfoManager(uint32_t iid,const void* outer){
    if(outer)return {};
    auto result=std::make_unique<NetworkableInfoManager>();
    if(iid!=0x1&&iid!=0x8e29a2fd)return {};
    return result;
}
namespace {
std::string commandKey(std::string value){for(char& c:value)if(c>='A'&&c<='Z')c+=32;return value;}
std::string word(const std::string& input){std::istringstream in(input);std::string result;in>>result;return result;}
float finiteNumber(const std::string& input){std::istringstream in(input);float result=0;
    demand(bool(in>>result)&&std::isfinite(result),"NetworkableInfo console float requires a defined finite extraction");return result;}
uint8_t consoleBool(const std::string& input){std::istringstream in(input);int result=0;
    demand(bool(in>>result)&&(result==0||result==1),"NetworkableInfo console bool admits original numeric 0/1 extraction only");return uint8_t(result);}
}
int32_t originalNetworkableInfoPredictionMode(const std::string& text){
    const auto token=word(text);
    // Original initializes zero before its exact, case-sensitive comparisons.
    if(token=="PMLinear")return 1;
    if(token=="PMCubic")return 2;
    if(token=="PMUsePhysics")return 3;
    return 0; // PMNone and unrecognized/empty words.
}
AiStartupCommandResult NetworkableInfoManager::dispatch(const AiStartupCommand& c){
    const auto name=commandKey(c.name);if(name.rfind("networkableinfo.",0)!=0)return {};
    const auto method=name.substr(16);
    if(method!="createnewinfo"&&method!="setpredictionmode"&&method!="setbasepriority"&&
       method!="setisunique"&&method!="setforcenetworkableid")
        return {AiStartupCommandStatus::Unsupported,"NetworkableInfo command has no admitted original registration/consumer: "+c.name};
    // The registered property's validity callback checks the active descriptor
    // before invoking its setter (Windows 0x4f3940). A duplicate create clears it.
    if(method!="createnewinfo"&&!active_)
        throw OriginalConsoleError("NetworkableInfo property has no active declaration");
    try{
        demand(c.args.size()==1,"NetworkableInfo typed command requires exactly one argument");
        if(method=="createnewinfo"){
            const auto name=word(c.args[0]);
            demand(!name.empty(),"NetworkableInfo console name requires a defined string extraction");
            createNewInfo(name,c.source);
        }else{
            if(method=="setpredictionmode")active_->setPredictionMode(originalNetworkableInfoPredictionMode(c.args[0]));
            else if(method=="setbasepriority")active_->setPriority(finiteNumber(c.args[0]));
            else if(method=="setisunique")active_->setIsUnique(consoleBool(c.args[0]));
            else active_->setForceNetworkableId(consoleBool(c.args[0]));
            active_->propertySources[method]=c.source;
        }
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& error){return {AiStartupCommandStatus::Rejected,error.what()};}
}

std::vector<AiStartupDiagnostic> loadLevelNetworkableInfo(Vfs& assets,NetworkableInfoManager& manager,bool aiLevel){
    std::string working;
    struct WorkingFileScope {
        NetworkableInfoManager& manager;
        std::function<std::string()> previous;
        ~WorkingFileScope(){manager.workingFile=std::move(previous);}
    } scope{manager,std::move(manager.workingFile)};
    manager.workingFile=[&]{return working;};
    bool archiveOnly=false;
    AiStartupConsole console([&](const std::string& file)->std::optional<std::string>{
        auto bytes=assets.readOriginal(file,archiveOnly);
        if(!bytes)bytes=assets.readOriginal(assets.levelPrefix()+"/"+file,archiveOnly);
        if(!bytes)return {};
        return std::string(bytes->begin(),bytes->end());
    },[&](const AiStartupCommand& command){
        working=command.source.file;
        return manager.dispatch(command);
    });
    console.readProperty=[&](const std::string& name){return assets.levelScriptMode.readProperty(name);};
    console.relativePaths=true;
    console.constant=originalAiStartupConstant;
    console.projectCommand=[](const std::string& name){return name.rfind("networkableinfo.",0)==0;};
    auto execute=[&](const std::string& file){
        demand(console.run({file}),("Cannot read network object declarations from "+file).c_str());
    };
    // Level Init precedes Game::loadAllConFiles. A declaration is visible to
    // later spawns even when no object using it is present at level start.
    const auto init=assets.levelPrefix()+"/init.con";
    if(assets.contains(init))execute(init);
    archiveOnly=true;
    std::vector<AiObjectConEntry> files;
    for(const auto& path:assets.findOriginalFiles("objects/",true))files.push_back({path,true});
    for(const auto& file:originalAiObjectConOrder("objects/",files,aiLevel))execute(file);
    return std::move(console.diagnostics);
}

}
