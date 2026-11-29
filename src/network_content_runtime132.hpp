// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_join_content.hpp"
#include "object_template_registry.hpp"
#include "object_game_context.hpp"
#include "scenery_geometry.hpp"
#include "networkable_info.hpp"
#include "original_material_manager143.hpp"
#include "objective161.hpp"

namespace bf {class AnimationScriptBuilder;struct SoldierSoundProfile;}
namespace bf::net {
class NetworkContentRuntime132;
struct NetworkContentServices132 {
    // The real current console state, not inferred from the selected game mode.
    bool relativePaths=false;
    std::string workingPath;
    ObjectSoundScriptServices soundScripts;
    // The application retains this real manager across levels. An explicit
    // fresh runtime constructs the original empty manager, not an eager copy
    // of MaterialManagerSettings from the presentation loader.
    std::shared_ptr<OriginalMaterialManager143> materials;
    // Shared registries receive commands first. This supplies additional real
    // engine consumers, e.g. ShaderManager/TextureManager and game properties.
    std::function<AiStartupCommandResult(NetworkContentRuntime132&,const AiStartupCommand&)> command;
    std::function<std::optional<std::string>(const std::string&)> constant;
    // Return true only when the reached phase has actually been implemented.
    // False records the missing phase; it never certifies a usable load CRC.
    std::function<bool(NetworkContentRuntime132&,NetworkJoinLoadPhase)> enginePhase;
    std::function<void(const std::string&,size_t)> sourceProgress;
};
struct NetworkContentSource132 {
    std::string requested,resolved;
    size_t byteCount=0;
    uint32_t crcBefore=0,crcAfter=0;
    bool included=false,crcActive=false,archiveOnly=false;
};
struct NetworkContentCommandGap132 {
    size_t count=0;
    AiStartupSource firstSource;
    std::string diagnostic;
};
// Setup::initCustomGames clear/run/save followed by loadArchives restore.
// Uses the successful raw-source journal from actual mod discovery execution.
uint32_t networkModConsoleSeed132(const GameModDescriptor&);

// One real level loading attempt. Raw run/include bytes, active registries,
// source order and missing consumers remain available after execution. No
// local match/bots/player are created and no completion ACK is sent here.
class NetworkContentRuntime132 {
    Vfs& files_;
    NetworkJoinContent content_;
    NetworkContentServices132 services_;
    NetworkJoinChecksums checksums_;
    ObjectTemplateRegistry objects_;
    SceneryGeometryRegistry geometry_;
    AnimationScriptBuilder* animationBuilder_=nullptr; // Scoped to the root animation script and its nested calls.
    std::shared_ptr<const AnimationStates> soldierAnimations_;
    std::shared_ptr<SoldierSoundProfile> soldierSounds_;
    ObjectGameContext game_;
    std::optional<ObjectiveManager161> objectives_;
    std::optional<int> objectiveAttackerTicketsMod_;
    std::shared_ptr<OriginalMaterialManager143> materials_;
    NetworkableInfoManager networkInfo_;
    AiStartupConsole console_;
    bool archiveOnly_=false,started_=false,finished_=false;
    bool levelSearchPathAdded_=false;
    uint32_t mode_=0;
    std::string resolvedRead_,workingFile_;
    std::vector<NetworkContentSource132> sources_;
    std::vector<AiStartupCommand> creations_;
    std::map<std::string,NetworkContentCommandGap132> gaps_;
    std::vector<NetworkJoinLoadPhase> missingPhases_;
    std::shared_ptr<simd::float3> physicsWind_=std::make_shared<simd::float3>(simd::float3{});
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    std::optional<std::string> readConsoleSource(const std::string&);
    void phase(NetworkJoinLoadPhase);
    void bindTemplateServices();
public:
    NetworkContentRuntime132(Vfs&,NetworkJoinContent,NetworkContentServices132);
    NetworkContentRuntime132(const NetworkContentRuntime132&)=delete;
    NetworkContentRuntime132& operator=(const NetworkContentRuntime132&)=delete;
    void run();
    bool runScript(const AiStartupInvocation&);
    // Engine consumers use the same current archive-only and level fallback
    // semantics; these resource reads alone do not enter console checksum.
    std::optional<Bytes> readFile(const std::string&);
    bool fileExists(const std::string&)const;
    ObjectTemplateRegistry& objects(){return objects_;}
    SceneryGeometryRegistry& geometry(){return geometry_;}
    ObjectGameContext& game(){return game_;}
    const SoldierSoundProfile& soldierSounds()const{return *soldierSounds_;}
    ObjectiveManager161* objectiveManager(){return objectives_?&*objectives_:nullptr;}
    int objectiveAttackerTicketsMod();
    simd::float3 physicsWind()const{return *physicsWind_;}
    // BasicPhysicsSystem is a singleton. The app retains it through level changes.
    void bindPhysicsWind(std::shared_ptr<simd::float3> wind){
        if(!wind||started_)throw std::logic_error("Bind physics wind before executing level scripts");
        physicsWind_=std::move(wind);
    }
    OriginalMaterialManager143& materials(){return *materials_;}
    NetworkableInfoManager& networkInfo(){return networkInfo_;}
    AiStartupConsole& console(){return console_;}
    NetworkJoinChecksums& checksums(){return checksums_;}
    const NetworkJoinContent& content()const{return content_;}
    const std::vector<NetworkContentSource132>& sources()const{return sources_;}
    const std::vector<AiStartupCommand>& creationAttempts()const{return creations_;}
    const std::map<std::string,NetworkContentCommandGap132>& commandGaps()const{return gaps_;}
    const std::vector<NetworkJoinLoadPhase>& missingPhases()const{return missingPhases_;}
    const std::vector<AiStartupDiagnostic>& diagnostics()const{return console_.diagnostics;}
    bool archiveOnly()const{return archiveOnly_;}
    bool finished()const{return finished_;}
    // Current mode is server-set initially; recovered command consumers can
    // update it before the original score-settings selection reads it.
    uint32_t gamePlayMode()const{return mode_;}
    void setGamePlayMode(uint32_t value){mode_=value;}
    bool hasUnimplementedWork()const;
};
}
