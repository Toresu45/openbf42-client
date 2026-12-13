// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_aimer.hpp"
#include "ai_environment_grids.hpp"
namespace bf {
class AiEnvironmentRuntime;
// Explicit world-owned counterpart of IAIEnvironment::instance (0xa964c8).
// The slot must outlive every environment that publishes into it.
struct AiEnvironmentGlobals {AiEnvironmentRuntime* active=nullptr;};
// Concrete BFEnvironment construction/lifetime. This does not implement every
// environment virtual, complete AIMain construction, or enable live bots.
class AiEnvironmentRuntime {
    struct Publication {
        AiEnvironmentGlobals& globals;
        Publication(AiEnvironmentGlobals&,AiEnvironmentRuntime*);
        ~Publication();
    } publication_; // constructed first; base destructor clears global last
    std::unique_ptr<M4> matrix_;
    std::unique_ptr<AiEnvironmentGrids> grids_;
    std::map<std::pair<uint32_t,uint32_t>,uintptr_t> tree_;
    uint32_t field2c_=0,field30_=0;
    std::unique_ptr<AiAimer> aimer_;
    // Retail unsigned-long vectors carry native words (the first later holds
    // actual IObject pointers). Keep ARM64 pointer width; no retail addresses.
    std::vector<uintptr_t> scratch38_,scratch44_;
    bool ready_=false;
public:
    AiEnvironmentRuntime(AiEnvironmentGlobals&,const AiEnvironmentGridSources&,
        const AiInformationGridProviders&);
    ~AiEnvironmentRuntime();
    AiEnvironmentRuntime(const AiEnvironmentRuntime&)=delete;
    AiEnvironmentRuntime& operator=(const AiEnvironmentRuntime&)=delete;
    bool ready()const{return ready_;}
    const M4& matrix()const;
    AiEnvironmentGrids& grids();
    const AiEnvironmentGrids& grids()const;
    AiAimer& aimer();
    const AiAimer& aimer()const;
    std::array<size_t,2> scratchSizes()const{return {scratch38_.size(),scratch44_.size()};}
    std::array<size_t,2> scratchCapacities()const{return {scratch38_.capacity(),scratch44_.capacity()};}
    size_t treeSize()const{return tree_.size();}
    std::array<uint32_t,2> constructorWords()const{return {field2c_,field30_};}
    // 0x671510 is literally blr. No invented periodic reset or sensing work.
    void update()const{}
};
}
