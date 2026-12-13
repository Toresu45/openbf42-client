// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animation_state.hpp"
#include "soldier_ladder.hpp"
#include <memory>
namespace bf {
struct RemoteLadderPose178 {
    uint32_t targetId;
    simd::float4x4 transform;
};
// The target is a world object ID. It may identify a placed building child or
// a server-created ship child and can be destroyed between successive inputs.
struct RemoteLadderSelection178 {
    uint32_t soldierId=0,targetId=0;
    unsigned material=0;
    float lateral=-4711;
    bool excludes=false;
    std::optional<RemoteLadderPose178> sampled;
};
struct RemoteLadderHistory178 {
    RemoteLadderSelection178 selection;
    std::array<std::optional<AnimationInstance>,2> animations;
};
}
