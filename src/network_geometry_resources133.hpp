// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_texture_loading132.hpp"
#include "scenery_geometry.hpp"
#include "vehicle_tracks.hpp"

namespace bf::net {
struct NetworkGeometrySettings133 {
    // Original initialized getPath values (2fe574/3089a4). Caller overrides
    // remain explicit engine state; neither path is inferred from a map.
    std::string standardMeshPath="StandardMesh/",animatedMeshPath="StandardMesh/";
    bool simplifyMeshes=false;
    std::string treeBillboardPath="TreeMesh/Billboards";
    std::function<uint32_t()> treeScaleRandom;
    std::function<float()> treeSwayRandom;
    std::string levelPath;
};
struct NetworkGeometryRequest133 {
    std::string templateName,meshFile;
    SceneryGeometryClass geometryClass=SceneryGeometryClass::StandardMesh;
    bool alreadyBuilt=false,built=false,skinLoaded=false,objectLightmapRequested=false;
    size_t skinLoadAttempts=0,storedLods=0,retainedLods=0;
};
// Resource half of the original geometry create/build path. Calls must occur
// where a real owner reaches createGeometry; enumerating every declaration is
// not an original precache traversal. Successful prepare does not construct a
// renderer instance, initialize an actor or certify the full level checksum.
class NetworkGeometryResources133 {
    struct AnimatedSource {Bytes bytes;std::optional<Mesh> mesh;};
    struct State {std::string builtMeshFile;bool built=false,building=false,needsInstanceLightmap=false;std::shared_ptr<const TrackSkin> skin;std::shared_ptr<AnimatedSource> animatedMesh;GeometryBounds bounds,billboardBounds;std::shared_ptr<StandardMeshInstance::CollisionSource> collision;};
    NetworkTextureFiles files_;
    NetworkTextureLoading& textures_;
    NetworkGeometrySettings133 settings_;
    using Definition=std::shared_ptr<const SceneryGeometryTemplate>;
    std::map<Definition,State,std::owner_less<Definition>> states_;
    std::vector<NetworkGeometryRequest133> requests_;
    std::vector<std::weak_ptr<StandardMeshInstance>> lightmapInstances_;
    std::optional<ObjectLightmapPalette> palette_;
    bool lightmapsLoaded_=false;
    // Sky owns its geometry independently of ObjectManager and the active world object.
    std::shared_ptr<StandardMeshInstance> skyBox_;
    std::array<std::string,6> skyFaceNames_{};
    std::vector<std::shared_ptr<StandardMeshInstance>> cloudLayers_;
public:
    NetworkGeometryResources133(NetworkTextureFiles,NetworkTextureLoading&,NetworkGeometrySettings133);
    // False preserves original missing-mesh return. Native malformed/unknown
    // resource branches throw; they never publish a successful built state.
    bool prepare(const Definition&);
    void loadTreeBillboard(const Definition&);
    AiStartupCommandResult rendererCommand(const AiStartupCommand&,const SceneryGeometryRegistry&);
    // Original StandardMesh instance's geometry/bounds component, after its
    // real build. Renderer registration/graphics objects remain separate.
    std::shared_ptr<StandardMeshInstance> createStandardMeshInstance(const Definition&);
    std::shared_ptr<StandardMeshInstance> createMeshInstance(const Definition&);
    bool isBuilt(const Definition&)const;
    const std::string& builtMeshFile(const Definition&)const;
    void loadLightmapPalette(const std::string& levelPath);
    void loadLightmaps(const std::string& levelPath);
    const std::optional<ObjectLightmapPalette>& lightmapPalette()const{return palette_;}
    const std::vector<NetworkGeometryRequest133>& requests()const{return requests_;}
};
}
