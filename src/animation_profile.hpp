// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animation_state.hpp"
#include "vfs.hpp"
namespace bf {
struct AnimationProjection {
    AnimationStates definitions;
    std::vector<std::string> scripts;
    std::vector<std::string> absentModHooks;
    size_t visualCommands=0;
};
// Literal projection of selected states. Traverses run/include in order, applies
// final named speed overrides, and rejects unsupported changes to these states.
// Unselected weapon copies and visual-only camera settings are not instantiated.
AnimationProjection loadAnimationProjection(const std::function<std::string(const std::string&)>& read,
    const std::string& root,const std::vector<std::string>& selected);
AnimationProjection loadUprightAnimations(Vfs&);
AnimationProjection loadSwimmingAnimations(Vfs&); // Land plus swim entry/float/forward/back/exit.
AnimationProjection loadMovementAnimations(Vfs&); // Also static ladder climbing.
AnimationProjection loadGameplayAnimations(Vfs&); // Movement plus damage/death/explosion states.
AnimationProjection loadLandAnimations(Vfs&); // Also prone entry/crawl/exit states.
}
