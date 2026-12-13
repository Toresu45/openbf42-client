// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game_mods.hpp"
#include "network_auth.hpp"
#include "network_startup.hpp"

namespace bf::net {
// A validated selection of installed content, not a local hosted match. The
// server's mapId is a content/product identifier and is never used as a path.
struct NetworkJoinContent {
    GameModActivation activation;
    std::filesystem::path levelArchive;
    std::string levelName,levelPrefix,startupScript;
    SetLevelEvent level;
    std::optional<ServerGameRulesEvent> rules;
    std::optional<uint8_t> gameStatusAtLevel;
    AiStartupInvocation startupInvocation() const;
};

// Uses the same mod dependency ordering and archive selection as the rest of
// the client. Remote strings select existing content only; they cannot supply
// filesystem paths, console commands or a different host-local game mode.
NetworkJoinContent resolveNetworkJoinContent(const GameModCatalog&,
    const ServerContentEvent&,const SetLevelEvent&,
    std::optional<ServerGameRulesEvent> rules={},std::optional<uint8_t> gameStatusAtLevel={});

// Mount and preflight the files required by the current native scene loader.
// This neither runs the startup script nor creates spawners/players/bots. It
// does not establish original content CRCs or authorize a completion ACK.
void mountNetworkJoinContent(Vfs&,const NetworkJoinContent&);

// Incremental original load checksums. Console initial state is an explicit
// lifecycle input: Game::load enables it but does not clear the previous value.
// DDS bytes must be the final actually loaded mip in original request order,
// before host-endian conversion. Neither image-decoding output nor VFS read
// callbacks establish that order. No zero/default DDS completion is supplied.
class NetworkJoinChecksums {
    OriginalFileChecksum console_,dds_;
public:
    bool consoleActive=false,ddsActive=false;
    explicit NetworkJoinChecksums(uint32_t initialConsole):console_(initialConsole){}
    void consoleFileOpened(const std::string& rawBytes);
    void resetDds(){dds_=OriginalFileChecksum{};}
    void ddsFinalLoadedMip(const uint8_t*,size_t);
    uint32_t consoleValue()const{return console_.value();}
    uint32_t ddsValue()const{return dds_.value();}
};
uint32_t mergeNetworkJoinChecksums(uint32_t dds,uint32_t console);
uint32_t networkLevelAckValue(const std::array<uint8_t,10>& challenge,
                             uint32_t dds,uint32_t console);

// Recovered ordering only. Engine phases are required callbacks, not no-op
// substitutes: template finalization/precache can open textures and participate
// in the original checksum. Caller owns a real console and raw-source observer.
enum class NetworkJoinLoadPhase {
    ResetDdsChecksum,ClearObjectTemplates,BeginLevelInit,EndLevelInit,PrecacheObjectTemplates,PrecacheFlagTexture,
    PrecacheLevelObjects,DestroyPrecachedObjects,InitializeNetworkManager,
    InitializeIngameMap,InitializeLoadedObjects,FinishLoadingGraphics
};
struct NetworkJoinLoadProviders {
    std::function<bool(const AiStartupInvocation&)> run;
    std::function<std::vector<AiObjectConEntry>()> objectFiles;
    std::function<bool()> isAiLevel;
    std::function<uint32_t()> gamePlayMode;
    std::function<bool()> consoleCrcActive;
    std::function<void(bool)> setConsoleCrcActive,setDdsCrcActive;
    std::function<void(NetworkJoinLoadPhase)> enginePhase;
};
void runNetworkJoinLoadOrder(const NetworkJoinContent&,const NetworkJoinLoadProviders&);
}
