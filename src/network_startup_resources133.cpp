// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_startup_resources133.hpp"
#include "game_mods.hpp"
#include "player_nametags.hpp"
#include "menu_font.hpp"
#include <algorithm>
#include <charconv>
#include <cstdlib>

namespace bf::net {
void initializeOriginalEngineConsole133(AiStartupConsole& console){console.relativePaths=true;}
std::array<OriginalMenuResourceStage133,3> originalMenuResourceStages133(uint32_t flags){
    return {{{"Battlefield",1,(flags&1u)==0},{"InGame",2,false},{"LoadMenu",4,false}}};
}
namespace {
bool loadMenuTexture(NetworkTextureLoading& textures,const std::string& file){
    const bool mipmaps=textures.mipmapsEnabled();
    const uint32_t npot=textures.nonPowerOfTwoMode();
    textures.setMipmapsEnabled(false);textures.setNonPowerOfTwoMode(4);
    bool loaded;
    try{loaded=textures.loadTexture(file);}
    catch(...){textures.setNonPowerOfTwoMode(npot);textures.setMipmapsEnabled(mipmaps);throw;}
    textures.setNonPowerOfTwoMode(npot);textures.setMipmapsEnabled(mipmaps);
    return loaded;
}
// Ref2FontRenderer uses a token stream for menu .font files, including the
// same filename that NewRendFont reads independently for world text.
OriginalMenuFontResult loadRef2Font(const Bytes& input,NetworkTextureLoading& textures){
    using Result=OriginalMenuFontResult;
    size_t pos=0;
    auto token=[&](){
        const auto space=[](uint8_t c){return static_cast<int8_t>(c)<=32;};
        while(pos<input.size()&&space(input[pos]))++pos;
        size_t begin=pos;
        while(pos<input.size()&&!space(input[pos]))++pos;
        if(pos-begin>255)throw std::runtime_error("Menu font token exceeds original storage");
        return std::string(input.begin()+begin,input.begin()+pos);
    };
    auto skipLine=[&](){while(pos<input.size()&&input[pos++]!='\n'){}};
    bool hasAtlas=false;
    for(std::string key;!(key=token()).empty();){
        if(key.front()=='#'){skipLine();continue;}
        if(key.compare(0,2,"0x")==0){
            if(!hasAtlas)return Result::Missing;
            unsigned glyph=0;
            const auto hex=std::from_chars(key.data()+2,key.data()+key.size(),glyph,16);
            if(hex.ec!=std::errc{}||glyph>255)return Result::Unsupported;
            for(unsigned i=0;i<3;++i)if(token().empty())return Result::Unsupported;
            skipLine();continue;
        }
        if(key!="Texture"&&key!="Version"&&key!="CharacterHeight")continue;
        if(token().empty())return Result::Unsupported;
        const auto value=token();if(value.empty())return Result::Unsupported;
        if(key=="Version"&&std::strtol(value.c_str(),nullptr,10)!=1)return Result::Missing;
        if(key=="Texture"){
            if(!loadMenuTexture(textures,value))return Result::Missing;
            hasAtlas=true;
        }
    }
    // Reaching EOF constructs the renderer even without a Texture statement.
    return Result::Loaded;
}

}
unsigned loadOriginalWorldFonts(NetworkTextureLoading& textures,const NetworkTextureFiles& files){
    // RenderSetup::loadFonts 0x5c299c..0x5c2ca8 writes an explicit 0 then
    // 1 to TextureManager::setMipmapsEnable, even on missing files.
    textures.setMipmapsEnabled(false);
    struct EnableMipmaps {
        NetworkTextureLoading& textures;
        ~EnableMipmaps(){textures.setMipmapsEnabled(true);}
    } restore{textures};
    unsigned loaded=0;
    for(unsigned i=0;i<2;++i){
        auto bytes=files.open("font/BF1942.font");
        if(!bytes)continue;
        const auto font=RenderFont::parse(std::string(bytes->begin(),bytes->end()));
        if(textures.loadTexture(font.texture))++loaded;
    }
    return loaded;
}

OriginalMenuFontResult OriginalMenuFontCache::fontHandle(const std::string& name,const std::string& language,const NetworkTextureFiles& files){
    using Result=OriginalMenuFontResult;
    if(local_.count(name))return Result::Loaded;
    if(global_.count(name)){local_.insert(name);return Result::Loaded;}
    const std::string localized="font/"+language+"/",fallback="font/";
    std::string prefix=localized;
    if(!files.exists(prefix+name)){
        prefix=fallback;
        if(!files.exists(prefix+name))return Result::Missing;
    }
    const auto dot=name.find_last_of('.');
    if(dot==std::string::npos)return Result::Missing;
    const auto extension=canonical(name.substr(dot));
    if(extension==".font"){
        auto data=files.open(prefix+name);if(!data)return Result::Unsupported;
        auto result=loadRef2Font(*data,textures_);
        if(result==Result::Loaded){local_.insert(name);global_.insert(name);}
        return result;
    }
    if(extension!=".dif")return Result::Missing;
    const auto slash=name.find_last_of("/\\");
    const auto first=slash==std::string::npos?0:slash+1;
    if(first>=dot)return Result::Unsupported;
    const std::string base=name.substr(first,dot-first);
    // DifFont's constructor extracts the basename and resolves its metrics.
    // DifFontRenderer separately chooses the prefix from the authored name.
    auto metrics=files.open(localized+base+".dif");
    if(!metrics)metrics=files.open(fallback+base+".dif");
    if(!metrics)return Result::Unsupported;
    (void)MenuFont::parseDIF(std::string(metrics->begin(),metrics->end()));
    if(!loadMenuTexture(textures_,prefix+base+".tga"))return Result::Unsupported;
    local_.insert(name);global_.insert(name);return Result::Loaded;
}
unsigned reloadOriginalArchiveTextures(NetworkTextureLoading& textures){
    const bool mipmaps=textures.mipmapsEnabled();
    struct Restore {NetworkTextureLoading& textures;bool mipmaps;~Restore(){textures.setMipmapsEnabled(mipmaps);}} restore{textures,mipmaps};
    textures.setMipmapsEnabled(false);
    unsigned loaded=0;
    for(const auto* name:{"menu/texture/kits/Icon_assault_axis_selected","menu/texture/kits/Icon_medic_axis_selected"})
        if(textures.reloadTexture(name))++loaded;
    return loaded;
}
bool OriginalMenuTextureCache133::load(Picture& picture){
    picture.loaded=loadMenuTexture(textures_,picture.file);return picture.loaded;
}
OriginalMenuTextureCache133::Picture* OriginalMenuTextureCache133::findPicture(const std::string& name){
    // strcmp, rather than the texture manager's no-case extensionless lookup.
    for(auto i=pictures_.rbegin();i!=pictures_.rend();++i)if(i->name==name)return &*i;
    return nullptr;
}
bool OriginalMenuTextureCache133::pictureHandle(const std::string& name,bool delayed,uint32_t group){
    if(findPicture(name))return true;
    if(name.empty())return false;
    Picture picture{name,"Menu/Texture/"+name,group,false};
    if(!delayed&&!load(picture))return false;
    pictures_.push_back(std::move(picture));return true;
}
bool OriginalMenuTextureCache133::reload(const std::string& name){
    if(auto* picture=findPicture(name))return picture->loaded||load(*picture);
    throw UnsupportedTextureLoading("Original menu reload needs an existing picture handle: "+name);
}
bool OriginalMenuTextureCache133::reloadForPaint(const std::string& name){
    auto* picture=findPicture(name);
    return picture&&!picture->loaded&&load(*picture);
}
size_t OriginalMenuTextureCache133::unloadGroup(uint32_t group){
    size_t removed=0;
    for(auto i=pictures_.rbegin();i!=pictures_.rend();++i)if(i->group==group&&i->loaded){
        i->loaded=false;textures_.unloadTexture(i->file);++removed;
    }
    return removed;
}
void MainMenuListPictures::remember(const std::string& name){
    if(name.empty()||std::find(requests.begin(),requests.end(),name)!=requests.end())return;
    requests.push_back(name);
    if(returningToSkirmish)skirmishVisit.push_back({name,false});
}
void MainMenuListPictures::paintedPicture(const std::string& name){
    if(!name.empty()&&painted.insert(name).second&&returningToSkirmish)
        skirmishVisit.push_back({name,true});
}
void MainMenuListPictures::rememberInstalledGames(const GameModCatalog& catalog){
    // Filter::initFilter and CustomGameMenu::initCustomGame both copy
    // Setup's list and request its icon field for every installed game.
    for(const auto& mod:catalog.mods())remember(mod.icon);
}
size_t MainMenuListPictures::acquire(OriginalMenuTextureCache133& pictures,uint32_t group,size_t* paintReloads)const{
    size_t obtained=0;
    if(returningToSkirmish){
        size_t reloaded=0;
        for(const auto& row:skirmishVisit){
            if(row.paint)reloaded+=pictures.reloadForPaint(row.name);
            else obtained+=pictures.pictureHandle(row.name,false,group);
        }
        if(paintReloads)*paintReloads=reloaded;
        return obtained;
    }
    for(const auto& name:requests)obtained+=pictures.pictureHandle(name,false,group);
    return obtained;
}
std::string MainMenuListPictures::firstUnobservedJoinResource(OriginalMenuTextureCache133& pictures,const std::optional<std::string>& skirmishThumbnail)const{
    if(returningToSkirmish){
        if(!paintedSkirmish||!paintedInternet||skirmishVisit.empty())
            return "Returning from Instant Battle requires the first interactive Skirmish and Internet menu paints";
        if(!skirmishThumbnail||initialSkirmishThumbnail!=skirmishThumbnail)
            return "The first map shown after Instant Battle differs from the original localized selection";
        if(!skirmishThumbnail->empty()&&(!painted.count(*skirmishThumbnail)||!pictures.hasPicture(*skirmishThumbnail)))
            return "The selected Instant Battle thumbnail has no observed menu paint";
    }
    if(!unsupportedVisit.empty())return "Main-menu resource history includes "+unsupportedVisit;
    if(!sawMain||!sawInternet||painted.empty())
        return "A fresh Main to Internet menu visit has not been observed for the selected mod";
    for(const auto& name:painted)if(!pictures.hasPicture(name))
        return "Main or Internet menu paint requires the original picture handle "+name;
    return {};
}
size_t OriginalMenuPaintResources::changeScreen(OriginalMenuScreen next,uint32_t loadedMask,OriginalMenuTextureCache133& pictures){
    if(next==current||next==OriginalMenuScreen::Unset)return 0;
    const uint32_t nextGroup=next==OriginalMenuScreen::Main?1:next==OriginalMenuScreen::InGame?2:4;
    size_t removed=0;
    if(next==OriginalMenuScreen::InGame||next==OriginalMenuScreen::Loading)removed=pictures.unloadGroup(1);
    if(next==OriginalMenuScreen::InGame)removed+=pictures.unloadGroup(4);
    // When the bit is absent the original invokes another System::load before
    // changing the path. An unknown graph cannot be replaced by a cache hit.
    if((nextGroup&loadedMask)==0)throw UnsupportedTextureLoading("Menu transition requires loading an additional graph");
    if(next==OriginalMenuScreen::Main)(void)pictures.pictureHandle("mouse_s2.tga",false,group);
    current=next;group=nextGroup;
    return removed;
}
void loadOriginalIngameMapResources135(OriginalMenuTextureCache133* pictures,
    const std::string& gameLevelPath,bool delayed,uint32_t group){
    if(pictures)(void)pictures->pictureHandle("../../"+gameLevelPath+"Textures/InGameMap.tga",delayed,group);
}
}
