// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_startup_resources133.hpp"
#include "front_profiles.hpp"
#include <set>
namespace bf {class Vfs;}
namespace bf::net {
namespace menu {class StartupGraph;}
// Original BfMenu's fixed dynamic-picture precaches, in literal call order.
// Invoke after the corresponding Meme stream completes, in its live context.
void precacheOriginalMainMenuPictures143(OriginalMenuTextureCache133&,bool delayed,uint32_t group);
void precacheOriginalIngamePictures143(OriginalMenuTextureCache133&,bool delayed,uint32_t group);
const std::vector<std::string>& originalMainMenuPictureNames143();
const std::vector<std::string>& originalIngamePictureNames143();

struct OriginalMenuStreamResource143 {
    enum class Kind {Picture,Font};
    Kind kind;
    std::string name,stream;
};
struct OriginalMenuStreamResult143 {
    std::vector<std::string> opened;
    size_t resources=0,releasedMainPictures=0,interactiveListPictures=0;
    unsigned rootEvents=0,rootUpdates=0,profileInitializations=0,worldFontsLoaded=0,archiveTextureReloads=0,levelPictureRequests=0,paintedTextureReloads=0;
    std::string boundary;
    std::vector<std::string> startupSettingsFiles;
    size_t consoleAliases=0;
    size_t virtualProfileFiles=0;
    unsigned startupProfileQuality=0;
    size_t videoTextureReloads=0;
    uint32_t videoMipSkip=0;
    std::optional<bool> activeObjectLightmaps;
    std::vector<std::string> levelMenuSources;
    size_t levelMenuTextureRequests=0,skirmishRows=0,skirmishRowIconRequests=0;
    std::optional<std::string> skirmishThumbnail;
    bool startupScriptsReplayed=false;
    std::string unverifiedStartup;
};
struct OriginalMenuStartupSettings {
    // Setup's constructor initializes this independently of the active mod.
    std::string path="mods/BF1942/";
    std::filesystem::path userGameDirectory;
    std::string activeVideoProfile;
    std::string activeModDirectory; // Setup +0x4ec, independent of the profile/settings path.
    bool returningToSkirmish=false;
    Vfs* catalogue=nullptr;
    AiStartupConsole* levelConsole=nullptr;
};
using OriginalMenuStreamReader=std::function<std::optional<Bytes>(const std::string&)>;
using OriginalMenuHandleConsumer=std::function<bool(const OriginalMenuStreamResource143&)>;

// Supply names already registered by the caller. Returning false from the
// handle callback retains the exact first unconsumed resource.
OriginalMenuStreamResult143 replayOriginalMenuStream143(const std::string&,const OriginalMenuStreamReader&,
    const OriginalMenuHandleConsumer&,const std::set<std::string>& registered={});

// Between graph reads, System::load runs the root initialization events/update.
// The owner of those callbacks may register more names before the next stage.
OriginalMenuStreamResult143 replayOriginalMenuStartup(uint32_t flags,const OriginalMenuStreamReader&,
    const std::function<bool(const OriginalMenuResourceStage133&,const OriginalMenuStreamResource143&)>& consume,
    const std::function<bool(const OriginalMenuResourceStage133&,std::set<std::string>&)>& finishLoad={},
    std::set<std::string> registered={},const FrontProfiles* startupProfiles=nullptr,
    const std::function<void()>& beforeFirstGraph={},menu::StartupGraph* retainedGraph=nullptr);

// Normal interactive startup has both a Ref2System font and two separate
// world fonts before the graph files. They all use the same texture cache.
OriginalMenuStreamResult143 loadOriginalClientMenuResources(uint32_t flags,const NetworkTextureFiles&,
    OriginalMenuFontCache&,OriginalMenuTextureCache133&,const std::string& language,const FrontProfiles*,
    const OriginalMenuStartupSettings& settings={});
}
