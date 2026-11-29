// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_environment_runtime.hpp"
namespace bf {
AiEnvironmentRuntime::Publication::Publication(AiEnvironmentGlobals& g,AiEnvironmentRuntime* owner):globals(g){
    globals.active=owner;
}
AiEnvironmentRuntime::Publication::~Publication(){
    // Original base D2 does not check whether another owner replaced this one.
    globals.active=nullptr;
}
AiEnvironmentRuntime::AiEnvironmentRuntime(AiEnvironmentGlobals& globals,
    const AiEnvironmentGridSources& sources,const AiInformationGridProviders& information):publication_(globals,this){
    matrix_=std::make_unique<M4>(matrix_identity_float4x4);
    // Require a captured real settings identity only if a grid is reached.
    // No-grid signed/wrapped side-count paths never read a dimension provider.
    auto live=sources;
    live.captureInformationGridDimension=[&sources]{
        demand(bool(sources.captureInformationGridDimension),
            "Complete BFEnvironment requires actual per-grid AISettings capture");
        auto getter=sources.captureInformationGridDimension();
        demand(bool(getter),"Missing captured original AISettings dimension getter");
        return getter;
    };
    grids_=std::make_unique<AiEnvironmentGrids>(live,information);
    aimer_=std::make_unique<AiAimer>();
    scratch38_.reserve(256);
    scratch44_.reserve(256);
    ready_=true;
}
AiEnvironmentRuntime::~AiEnvironmentRuntime(){
    ready_=false;
    matrix_.reset();
    if(grids_)grids_->releaseEntries();
    aimer_.reset();
    std::vector<uintptr_t>().swap(scratch44_);
    std::vector<uintptr_t>().swap(scratch38_);
    tree_.clear();
    grids_.reset();
    // Publication member destructor runs last, after all concrete storage.
    // Native RAII also cleans partial construction; retail null-allocation
    // paths can dereference null and are not reproduced as successful owners.
}
const M4& AiEnvironmentRuntime::matrix()const{
    demand(bool(matrix_),"BFEnvironment identity matrix not constructed");return *matrix_;
}
AiEnvironmentGrids& AiEnvironmentRuntime::grids(){
    demand(bool(grids_),"BFEnvironment grids not constructed");return *grids_;
}
const AiEnvironmentGrids& AiEnvironmentRuntime::grids()const{
    demand(bool(grids_),"BFEnvironment grids not constructed");return *grids_;
}
AiAimer& AiEnvironmentRuntime::aimer(){
    demand(bool(aimer_),"BFEnvironment Aimer not constructed");return *aimer_;
}
const AiAimer& AiEnvironmentRuntime::aimer()const{
    demand(bool(aimer_),"BFEnvironment Aimer not constructed");return *aimer_;
}
}
