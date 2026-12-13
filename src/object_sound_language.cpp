// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_sound_language.hpp"
#include "object_game_context.hpp"
#include "object_template_registry.hpp"
#include "binary.hpp"

namespace bf {
uint8_t ObjectSoundLanguageOptions::localizedDialog()const{
    demand(localizedDialog_.has_value(),"SoundOptions localizedDialog was never initialized by an actual settings write");
    return *localizedDialog_;
}
void ObjectSoundLanguageOptions::setLocalizedDialog(uint8_t value){
    localizedDialog_=value;source_.reset();
}
AiStartupCommandResult ObjectSoundLanguageOptions::dispatch(const AiStartupCommand& command){
    auto name=command.name;for(auto& c:name)if(c>='A'&&c<='Z')c+=32;
    if(name!="game.setlocalizeddialog")return {};
    // Numeric 0/1 is the bounded console bool admission. Other extraction/
    // getter forms are rejected instead of inventing permissive conversion.
    if(command.args.size()!=1||(command.args[0]!="0"&&command.args[0]!="1"))
        return {AiStartupCommandStatus::Rejected,"Game.localizedDialog requires one numeric bool argument (0 or 1); other extraction/getter forms remain unsupported"};
    setLocalizedDialog(command.args[0]=="1");source_=command.source;
    return {AiStartupCommandStatus::Applied,{}};
}
std::string ObjectSoundLanguageOptions::defaultLanguage(
    const std::function<std::string()>& setupLanguage)const{
    demand(bool(setupLanguage),"Sound language requires the actual Setup language provider");
    if(setupLanguage()=="Japanese")return "Japanese";
    if(setupLanguage()=="German")return "German";
    return "UsEnglish";
}
std::string originalObjectSoundDirectory(const std::string& templateName,
    const ObjectSoundLanguageServices& services){
    demand(bool(services.soundOptions),"Sound language requires the actual MenuManager SoundOptions owner");
    auto directory=services.soundOptions().defaultLanguage(services.setupLanguage);
    if(!services.soundOptions().localizedDialog()){
        demand(bool(services.findTemplateRadioLanguage),"Sound language requires actual template lookup and radio-language getter");
        if(auto radio=services.findTemplateRadioLanguage(templateName))directory=*radio;
    }
    return directory;
}
void ObjectSoundRuntimeDirectories::add(const std::string& key,const std::string& directory){
    directories_["@"+key]=directory;
}
std::string ObjectSoundRuntimeDirectories::expand(std::string path)const{
    // SoundScriptCommand::commandLoad traverses std::map in key order. ScriptUtil::replace
    // searches from the beginning after every replacement, before template->load.
    for(const auto& [key,value]:directories_){
        for(auto at=path.find(key);at!=std::string::npos;at=path.find(key)){
            if(value.find(key)!=std::string::npos)throw std::runtime_error("Recursive SSC runtime directory "+key);
            const size_t oldLength=path.size();
            path.replace(at,key.size(),value);
            demand(path.size()<=65536,"Expanded SSC recording path is too long");
            if(path.size()>=oldLength&&path.find(key)==at)
                throw std::runtime_error("Recursive SSC runtime directory "+key);
        }
    }
    return path;
}
void originalUpdateTeamSoundLanguage(int team,const ObjectGameContext& game,const ObjectTemplateRegistry& objects,
    const ObjectSoundLanguageOptions& options,const std::string& menuLanguage,ObjectSoundRuntimeDirectories& directories,
    std::string& voiceLanguage,const std::function<void()>& reloadPresentSounds){
    ObjectSoundLanguageServices services;
    services.soundOptions=[&]() -> const ObjectSoundLanguageOptions& {return options;};
    services.setupLanguage=[&]{return menuLanguage;};
    services.findTemplateRadioLanguage=[&](const std::string& skin)->std::optional<std::string>{
        const auto soldier=objects.find(skin);
        if(!soldier||soldier->templateClass!=0x9493)return {};
        return soldier->radioLanguage;
    };
    // initNationalities (0x420abc) copies these map-defined skins into the menu.
    const auto language=originalObjectSoundDirectory(game.teamSkin(team==2?2:1),services);
    if(language.empty())return;
    directories.add("Language",language);
    voiceLanguage=language;
    reloadPresentSounds();
}
void originalConfigureSoldierSoundLanguage(const std::string& templateName,
    const ObjectSoundLanguageServices& services,ObjectSoundRuntimeDirectories& directories){
    directories.add("Language",originalObjectSoundDirectory(templateName,services));
}
AiStartupCommandResult originalSetupSoundLanguageCommand(const AiStartupCommand& command,
        const ObjectSoundLanguageOptions& options,const std::string& setupLanguage,ObjectSoundRuntimeDirectories& directories){
    if(canonical(command.name)!="game.addlanguageruntimedirectory")return {};
    if(command.args.size()!=1)return {AiStartupCommandStatus::Rejected,"Game.addLanguageRunTimeDirectory requires one language"};
    ObjectSoundLanguageServices language;
    language.soundOptions=[&]() -> const ObjectSoundLanguageOptions& {return options;};
    language.setupLanguage=[&]{return setupLanguage;};
    originalConfigureSetupSoundLanguage(command.args[0],[]{return true;},language,directories);
    return {AiStartupCommandStatus::Applied,{}};
}
void originalConfigureSetupSoundLanguage(const std::string& language,
    const std::function<bool()>& setupHasMenu,const ObjectSoundLanguageServices& services,
    ObjectSoundRuntimeDirectories& directories){
    auto directory=language;
    demand(bool(setupHasMenu),"Setup sound language requires actual BfMenu presence");
    if(setupHasMenu()){
        demand(bool(services.soundOptions),"Setup sound language requires the actual MenuManager SoundOptions owner");
        const auto& options=services.soundOptions();
        if(options.localizedDialog())directory=options.defaultLanguage(services.setupLanguage);
    }
    directories.add("Language",directory);
}
}
