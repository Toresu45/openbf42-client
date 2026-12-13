// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>

namespace bf {
class ObjectGameContext;
class ObjectTemplateRegistry;
// A projection of the actual SoundOptions language state, not a substitute
// BfMenu/MenuManager factory. Its constructor does not initialize +0x1d.
class ObjectSoundLanguageOptions {
public:
    bool hasLocalizedDialog()const{return localizedDialog_.has_value();}
    uint8_t localizedDialog()const;
    void setLocalizedDialog(uint8_t);
    const std::optional<AiStartupSource>& localizedDialogSource()const{return source_;}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    // Original 0x49fd88 ignores voiceLanguage (+0x38). The live Setup provider
    // is called once for Japanese, twice otherwise; no case normalization.
    std::string defaultLanguage(const std::function<std::string()>& setupLanguage)const;
private:
    std::optional<uint8_t> localizedDialog_;
    std::optional<AiStartupSource> source_;
};

struct ObjectSoundLanguageServices {
    // Resolve the current global MenuManager's actual SoundOptions each time.
    // This intentionally permits an owner change during a Setup language call.
    std::function<const ObjectSoundLanguageOptions&()> soundOptions;
    std::function<std::string()> setupLanguage;
    // Actual ObjectTemplateManager lookup and template getRadioLanguage.
    // nullopt means no template; a present empty string must overwrite default.
    std::function<std::optional<std::string>(const std::string&)> findTemplateRadioLanguage;
};
// BfMenu::getSoundDirFromTeamSkin. Caller has established the actual menu/
// Soldier branch; this function neither creates nor fabricates that presence.
std::string originalObjectSoundDirectory(const std::string& templateName,
    const ObjectSoundLanguageServices&);

// SoundScriptParser::addRunTimeDirectory stores literal '@'+key in a
// std::less<string> map. No canonicalization, delimiter repair or path join.
class ObjectSoundRuntimeDirectories {
public:
    void add(const std::string& key,const std::string& directory);
    std::string expand(std::string recording)const;
    const std::map<std::string,std::string>& entries()const{return directories_;}
private:
    std::map<std::string,std::string> directories_;
};
// BfMenu::checkLanguageSoundDir, called after the local player's team is stored.
void originalUpdateTeamSoundLanguage(int team,const ObjectGameContext&,const ObjectTemplateRegistry&,
    const ObjectSoundLanguageOptions&,const std::string& menuLanguage,ObjectSoundRuntimeDirectories&,
    std::string& voiceLanguage,const std::function<void()>& reloadPresentSounds);
// SimpleObject::initSound's language phase. Its outer disabled/menu/class
// gates and template-name query remain in the existing constructor owner.
void originalConfigureSoldierSoundLanguage(const std::string& templateName,
    const ObjectSoundLanguageServices&,ObjectSoundRuntimeDirectories&);
AiStartupCommandResult originalSetupSoundLanguageCommand(const AiStartupCommand&,
    const ObjectSoundLanguageOptions&,const std::string& setupLanguage,ObjectSoundRuntimeDirectories&);
// Separate Setup::addLanguageRunTimeDirectory path. It preserves the supplied
// language unless the actual menu exists and localized dialog is enabled.
void originalConfigureSetupSoundLanguage(const std::string& language,
    const std::function<bool()>& setupHasMenu,const ObjectSoundLanguageServices&,
    ObjectSoundRuntimeDirectories&);
}
