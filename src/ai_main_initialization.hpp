// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_environment_grids.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>
namespace bf {
class AiEnvironmentRuntime;
struct AiEnvironmentGlobals;
class AiRenderUtil;
// AIMain::init's concrete environment/render-resource subgroup. This does NOT
// construct/publish IAIMain or admit GameServer's initialized-Main gate. The
// original byte is written before child work, so it is never a readiness token.
// The complete Main constructor and AIConsole remain separate prerequisites.
class AiMainInitialization {
    uint8_t initialized_=0; //72f1ec: original Main constructor byte.
    std::optional<AiEnvironmentRuntime*> environment_; //+84 unwritten before init.
    std::vector<std::unique_ptr<AiEnvironmentRuntime>> allocations_;
    bool completed_=false,failed_=false;
public:
    AiMainInitialization();
    ~AiMainInitialization();
    AiMainInitialization(const AiMainInitialization&)=delete;
    AiMainInitialization& operator=(const AiMainInitialization&)=delete;
    uint8_t originalInitializedByte()const{return initialized_;}
    const auto& environmentAssociation()const{return environment_;}
    size_t retainedEnvironments()const{return allocations_.size();}
    bool initializationReturned()const{return completed_;}
    bool failed()const{return failed_;}
    // The integer parameter is unused by the recovered method. Inputs bind
    // actual settings, Information ownership and the shared render utility.
    // Repeated successful calls retain prior allocations as the original does.
    // Destructor performs host cleanup; retail Main D1 does not delete +84.
    std::string initialize(int,AiEnvironmentGlobals&,const AiEnvironmentGridSources&,
        const AiInformationGridProviders&,AiRenderUtil&);
    // Late association guards preserve the initialized byte and completed
    // environment when a later dependency is missing. No successful stub.
    std::string initialize(int,AiEnvironmentGlobals*,const AiEnvironmentGridSources&,
        const AiInformationGridProviders*,AiRenderUtil*);
};
}
