// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_terrain.hpp"
#include <stdexcept>

namespace bf {
AiLocalTerrain originalAiPatchTerrain(const Terrain& terrain,AiTerrainNormalMode mode) {
    if(mode!=AiTerrainNormalMode::Faceted)
        throw std::invalid_argument("Unrecovered AI terrain Phong normal provider");
    // +0x44 -> 0x2e6e40 and +0x54 -> 0x2e7d3c both evaluate the same raw
    // height triangles. Reuse the assembly-checked collision implementation,
    // including integer spacing, truncation, wrapped samples and sea floor.
    // In particular, Terrain::heightAt is the clamped viewer query, not this
    // original provider. The caller's signed MapPos coordinates pass unchanged.
    return {
        [&terrain](float x,float z) {return terrain.facetedCollisionSurfaceAt(x,z).height;},
        [&terrain](float x,float z) {
            const auto sample=terrain.facetedCollisionSurfaceAt(x,z);
            return AiLocalTerrainSample{sample.height,sample.normal.y};
        }
    };
}
}
