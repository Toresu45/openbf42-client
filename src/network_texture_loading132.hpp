// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry_bounds.hpp"
#include "original_dds_crc.hpp"
#include "rfa.hpp"
#include "ai_startup.hpp"
#include <functional>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>

namespace bf::net {
// Shared original file-manager operations. The owner supplies its current
// directory, archive-only mode and mounted-mod precedence; no host paths enter
// this interface. A missing open returns nullopt; malformed files throw.
struct NetworkTextureFiles {
    std::function<bool(const std::string&)> exists;
    std::function<std::optional<Bytes>(const std::string&)> open;
};
struct NetworkTextureRequest {
    std::string authored,cacheName,file;
    bool cacheHit=false,defaultTexture=false,loaded=false,dds=false;
    // An in-place read into an unnamed surface has no texture-cache entry.
    bool inPlace=false,cube=false;
    Dds2DAllocation allocation{};
    DdsChecksumSpan span;
};
struct NetworkShaderRequest {
    std::string authored;
    bool found=false,cacheHit=false,defaultShader=false,defaultShaderCreated=false;
};
// A Bink texture is a filename-based proxy. Its native decoder supplies the
// video dimensions once the loose file has opened and its first frame is ready.
using NetworkMovieOpener=std::function<std::optional<std::pair<uint32_t,uint32_t>>(const std::string&)>;
using NetworkDdsObserver=std::function<void(const NetworkTextureRequest&,const Bytes&)>;
using ObjectLightmapPalette=std::array<std::array<uint8_t,4>,256>;
class UnsupportedTextureLoading:public std::runtime_error {public:using std::runtime_error::runtime_error;};
struct OriginalMeshShaderLod {std::vector<std::string> materials;uint32_t lastVertexCount=0;};
struct OriginalMeshShaderMetadata {
    uint32_t version=0;
    GeometryBounds bounds;
    bool objectLightmap=false;
    std::vector<OriginalMeshShaderLod> storedLods;
    size_t retainedLodCount=0;
    size_t afterLodsOffset=0; // Geometry owner validates remaining versioned sections.
};
// Stored StandardMesh material names without decoding vertex data. The retained
// count observes the original post-LOD lightmap/<100-vertices cutoff. Animated
// meshes and simplifyMeshes need distinct original paths and remain explicit.
OriginalMeshShaderMetadata readOriginalMeshShaderMetadata(const Bytes&);
// Animated uses the same serialized block fields, but its dynamic vertex
// buffers retain low-vertex LODs. storedLods.size() is the number of original
// loadLod calls, including calls after an object-lightmap retention cutoff.
OriginalMeshShaderMetadata readOriginalAnimatedMeshShaderMetadata(const Bytes&);

// A logical instance begins at TextureManager/ShaderManager construction with
// their original empty caches and settings. It must survive later level loads;
// only an observed original unload/reset permits clearing it. Constructing this
// alongside an already-populated renderer does not establish level CRC parity.
class NetworkTextureLoading {
    NetworkTextureFiles files_;
    NetworkDdsObserver observer_;
    NetworkMovieOpener movieOpener_;
    uint32_t skip_=0,temporarySkip_=UINT32_MAX,nonPowerOfTwoMode_=0;
    bool skipEnabled_=true,mipmaps_=true,disabled_=false,alternativePathsLocked_=true;
    std::vector<std::string> alternatives_;
    struct CachedTexture {
        NetworkTextureRequest request;
        std::string originalName;
        uint32_t temporarySkip,nonPowerOfTwoMode;
        bool mipmaps;
    };
    std::map<std::string,CachedTexture> textures_;
    std::set<std::string> shaders_,shaderFiles_;
    std::vector<NetworkTextureRequest> journal_;
    std::vector<NetworkShaderRequest> shaderJournal_;
    bool defaultShaderCreated_=false,observeDds_=true;
    std::map<std::string,std::optional<NetworkTextureRequest>> shaderParameters_;
    std::string shaderParameterName_;
    bool loadCube(const Bytes&,NetworkTextureRequest&,uint32_t skip);
    const ObjectLightmapPalette* lightmapPalette_=nullptr;
    std::optional<NetworkTextureRequest> loadFile(const std::string&,const std::string&,bool,const std::string&);
public:
    NetworkTextureLoading(NetworkTextureFiles,NetworkDdsObserver);
    void setMovieOpener(NetworkMovieOpener open){movieOpener_=std::move(open);}
    void setTemporaryMipSkip(uint32_t v){temporarySkip_=v;}
    void withObjectLightmapPalette(const ObjectLightmapPalette&,const std::function<void()>&);
    void setMipSkip(uint32_t v){skip_=v;}
    uint32_t mipSkip()const{return skip_;}
    void setMipmapsEnabled(bool v){mipmaps_=v;}
    void setSkipEnabled(bool v){skipEnabled_=v;}
    void setLoadingDisabled(bool v){disabled_=v;}
    void setNonPowerOfTwoMode(uint32_t v){nonPowerOfTwoMode_=v;}
    // Default io::Module binds CacheManager.Null. Replacing it with the disk
    // cache manager requires its resource/async-stream lifecycle as well.
    void requireDefaultNullCacheManager(bool isDefault)const;
    uint32_t temporaryMipSkip()const{return temporarySkip_;}
    bool mipmapsEnabled()const{return mipmaps_;}
    uint32_t nonPowerOfTwoMode()const{return nonPowerOfTwoMode_;}
    void setAlternativePathLocked(bool v){alternativePathsLocked_=v;}
    // Both original set/add append; neither replaces existing entries. Locked
    // declarations are ignored. The loader visits first declaration first.
    void addAlternativePath(const std::string&);
    const std::vector<std::string>& alternativePaths()const{return alternatives_;}
    void unloadTextures();
    void unloadTexture(const std::string&);
    void unloadShaders();
    bool loadTexture(const std::string&);
    // TextureManager::load(name,destination) uses a direct stream and the
    // allocation already made by its caller. It never inserts a named texture.
    void loadInto2D(const std::string&,const NetworkTextureRequest& source,Dds2DAllocation destination);
    // TextureManager::reload(name) reuses a registered object and re-reads its
    // file. A missing name returns without loading a replacement.
    bool reloadTexture(const std::string&);
    size_t reloadAllTextures();
    // True identifies an authored shader; false identifies the original
    // generated default shader. Both complete the resource request. The
    // fallback creates no file-backed texture and is not a missing-name alias.
    bool loadShader(const std::string&);
    void loadStandardMesh(const Bytes&,const std::string& geometryFileName,bool simplifyMeshes);
    // Resource emission only: the geometry owner must first validate/load the
    // stream (including skin and optional object-lightmap requests in order).
    void loadStandardMeshShaders(const OriginalMeshShaderMetadata&,const std::string& geometryFileName,bool simplifyMeshes);
    void loadAnimatedMeshShaders(const OriginalMeshShaderMetadata&,const std::string& geometryFileName,bool simplifyMeshes);
    // Recovered level CON settings only. Other texture/shader commands retain
    // Unsupported status; this is not a catch-all successful console consumer.
    AiStartupCommandResult dispatchSettings(const AiStartupCommand&);
    const std::vector<NetworkTextureRequest>& requests()const{return journal_;}
    const std::vector<NetworkShaderRequest>& shaderRequests()const{return shaderJournal_;}
    const auto& shaderTextureParameters()const{return shaderParameters_;}
    size_t cachedTextures()const{return textures_.size();}
    size_t cachedShaderFiles()const{return shaderFiles_.size();}
};
// PatchShaderBuilder owns its three unnamed surfaces independently of the
// shared named-texture cache. Its reset only changes lighting values.
class OriginalWaterTextureResources {
    struct Layer {std::string name;bool hasDestination=false;};
    std::array<Layer,3> layers_{{{"texture/layer1"},{"texture/layer2"},{"texture/normalmap"}}};
    std::map<std::string,std::string> arguments_;
public:
    AiStartupCommandResult command(NetworkTextureLoading&,const AiStartupCommand&);
};
}
