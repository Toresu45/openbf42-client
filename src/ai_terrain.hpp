// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_local_search.hpp"
#include "terrain.hpp"

namespace bf {
enum class AiTerrainNormalMode { Faceted, Phong };

// PatchTerrain's terrainBase virtual +0x44/+0x54 providers. The returned
// callbacks borrow terrain; it must outlive every search that keeps them.
// Faceted is the original constructor mode (PatchTerrain+0xfc = 0), including
// the unchanged Wake setup. An explicit nondefault mode is rejected until its
// normal interpolation and runtime producer are recovered.
AiLocalTerrain originalAiPatchTerrain(const Terrain& terrain,
                                     AiTerrainNormalMode mode=AiTerrainNormalMode::Faceted);
AiLocalTerrain originalAiPatchTerrain(Terrain&&,AiTerrainNormalMode=AiTerrainNormalMode::Faceted)=delete;
}
