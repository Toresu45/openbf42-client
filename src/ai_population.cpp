// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_population.hpp"
#include "binary.hpp"
#include <cmath>

namespace bf {
std::optional<std::string> originalAiNameScript(const std::string& prefix,bool ai,int mode) {
    if(prefix.empty()||!ai)return std::nullopt;
    // Retail concatenates with the already-normalized level prefix.
    return prefix+(mode==2?"SinglePlayer/Bots.con":"SinglePlayer/Skirmish.con");
}
bool originalAiNeedsPlayer(const AiPopulationState& s) {
    return s.isAiLevel&&s.autoSpawnBots&&s.playerCount<s.maxPlayers&&s.maxBots!=s.botCount;
}
int originalAiTeamToAdd(uint32_t one,uint32_t two,float a,float b,const std::function<uint32_t()>& random) {
    demand(one<=0x7ffffffeu&&two<=0x7ffffffeu&&uint64_t(one)+two<0x7fffffffu,
        "AI player counts outside original signed range");
    const float sum=a+b;
    const float target1=a/sum,target2=b/sum;
    const uint32_t count=one+two;
    const float delta1=float(one)/float(count)-target1;
    const float delta2=float(two)/float(count)-target2;
    // 336f8/33704 use BO4 BI1 (!GT) / BO4 BI0 (!LT), without cror.
    // Unordered first deltas continue to the hypothetical-addition phase.
    if(delta1>delta2)return 2;
    if(delta1<delta2)return 1;
    const float next=float(count+1);
    const float after1=std::abs((float(one+1)/next-target1)-(float(two)/next-target2));
    const float after2=std::abs((float(one)/next-target1)-(float(two+1)/next-target2));
    if(after1>after2)return 2;
    if(after1<after2)return 1;
    demand(bool(random),"Original AI team tie requires the shared random provider");
    return int(random()&1u)+1;
}
}
