// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <cstdint>
namespace bf {
struct ObjectSpawnPointTemplate153 {
    simd::float3 rotation={},offset={};
    float preventionDelay=0,minimumHeight=-1;
    int32_t id=0,group=-1;
    bool active=true,enterOnSpawn=false,aiEnterOnSpawn=false,paratrooper=false;
};
struct ObjectSpawnPoint153 {
    simd::float3 rotation,position,offset;
    float preventionDelay,lastSpawnTime;
    int32_t id;
    bool active;
};
}
