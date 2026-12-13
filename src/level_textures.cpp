// SPDX-License-Identifier: GPL-3.0-or-later
#include "level_textures.hpp"
#include "ai_startup.hpp"
namespace bf {
LevelTexturePaths::LevelTexturePaths(Vfs& assets,const std::string& levelPrefix):levelPrefix_(canonical(levelPrefix)) {
    if(levelPrefix_.empty())return;
    if(auto cached=assets.levelTextureDirectories_.find(levelPrefix_);cached!=assets.levelTextureDirectories_.end()){
        directories_=cached->second;return;
    }
    AiStartupConsole console([&](const std::string& path)->std::optional<std::string>{
        const auto file=canonical(std::filesystem::path(path).lexically_normal().generic_string());
        if(assets.contains(file))return assets.text(file);
        return {};
    },[&](const AiStartupCommand& command){
        const auto key=canonical(command.name);
        if((key=="texturemanager.alternativepath"||key=="texturemanager.setalternativepath"||key=="texturemanager.addalternativepath")&&command.args.size()==1)
            directories_.push_back(canonical(command.args.front()));
        return AiStartupCommandResult{AiStartupCommandStatus::Applied,{}};
    });
    console.readProperty=[&](const std::string& name){return assets.levelScriptMode.readProperty(name);};
    console.relativePaths=true;
    console.run({levelPrefix_+"/init.con"});
    assets.levelTextureDirectories_[levelPrefix_]=directories_;
}
std::string LevelTexturePaths::resolve(const Vfs& assets,const std::string& authored) const {
    if(authored.empty())return {};
    auto base=canonical(authored);
    auto ext=std::filesystem::path(base).extension().string();
    if(ext==".dds"||ext==".tga")base.resize(base.size()-ext.size());
    // loadFile (0x22d544..0x22d58c) tests the direct candidate *before*
    // load (0x22d638) substitutes an alternative of that same extension.
    // The registered extensions are sorted; DDS precedes TGA.
    for(const char* suffix:{".dds",".tga"}){
        const auto request=base+suffix;
        const auto direct=resolveLevelFile(assets,levelPrefix_,request);
        if(!assets.contains(direct))continue;
        const auto separator=request.find_last_of('/');
        const auto tail=separator==std::string::npos?request:request.substr(separator);
        // setAlternativePath appends before the sentinel (0x83d104,
        // 0x825034); load walks sentinel.next forwards (0x22d638).
        for(const auto& directory:directories_){
            const auto candidate=resolveLevelFile(assets,levelPrefix_,directory+tail);
            if(assets.contains(candidate))return candidate;
        }
        return direct;
    }
    return base+(ext==".tga"?".tga":".dds");
}
std::string LevelTexturePaths::resolveWithFallback(const Vfs& assets,const std::string& authored,bool required) const {
    if(authored.empty())return {};
    const auto requested=resolve(assets,authored);
    if(assets.contains(requested))return requested;
    // 0x22d1e0..0x22d2b4 replaces the failed name and forces extension dds,
    // then calls the same loadFile/alternative-directory path.
    const auto fallback=resolveLevelFile(assets,levelPrefix_,"texture/defaulttexture.dds");
    if(assets.contains(fallback)){
        for(const auto& directory:directories_){
            const auto candidate=resolveLevelFile(assets,levelPrefix_,directory+"/defaulttexture.dds");
            if(assets.contains(candidate))return candidate;
        }
        return fallback;
    }
    if(required)throw std::runtime_error("Authored texture and original defaultTexture DDS are missing: "+requested);
    return {};
}
}
