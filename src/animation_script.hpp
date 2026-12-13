// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animation_profile.hpp"
#include <map>
namespace bf {
struct AnimationScriptProfile:AnimationProjection {
    std::vector<std::string> missingClips,omittedCopies,unresolvedReferences,diagnostics;
    std::map<unsigned,int> speechConnections;
};
std::optional<int> originalAnimationConsoleConstant(const std::string& name);

class AnimationScriptBuilder {
    struct Pending {std::string returns,done;std::vector<std::string> transitions,idles,random;};
    std::vector<Pending> pending;
    std::map<std::string,float> namedSpeedArgument;
    int active=-1;
    bool initialized=false;
public:
    AnimationScriptProfile profile;
    AnimationScriptBuilder(){profile.definitions.caseInsensitiveNames=true;}
    void execute(const std::vector<std::string>& words,const std::string& where,
        const std::function<bool(const std::string&)>& clipExists);
    bool hasInitialization()const{return initialized;}
    AnimationScriptProfile finish();
};

// Ordered literal ASM dialect, including original item copies. Missing scripts
// are supplied as nullopt; missing BAFs are rejected at their addAnimation call.
// General console expressions/variables remain outside this bounded interpreter.
AnimationScriptProfile loadAnimationScript(
    const std::function<std::optional<std::string>(const std::string&)>& read,
    const std::function<bool(const std::string&)>& clipExists,const std::string& root);
// Complete original upper/item/weapon/face/lower states, including authored
// vehicle and hit poses. Historical restricted movement loaders stay separate.
AnimationScriptProfile loadArmedAnimations(Vfs&);
}
