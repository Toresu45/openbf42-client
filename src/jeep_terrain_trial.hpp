// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "willy_ground_physics.hpp"
namespace bf {
// Offline fixture retained for reproducible component/asset regression tests.
// Runtime ownership and input are supplied separately by JeepLiveWorld.
class JeepTerrainTrial : public WillyGroundPhysics {
public:
    using WillyGroundPhysics::WillyGroundPhysics;
};
}
