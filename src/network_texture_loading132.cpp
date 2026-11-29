// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_texture_loading132.hpp"
#include "binary.hpp"
#include "environment.hpp"
#include "console_arguments.hpp"
#include "standard_mesh_material.hpp"
#include <algorithm>
#include <limits>
#include <charconv>
#include <strings.h>

namespace bf::net {namespace {
// Texture/shader cache keys only fix delimiters and compare without case.
// Archive normalization belongs to FileManager; collapsing ../ or // here
// would merge distinct original cache entries and omit their checksum reads.
std::string path(std::string text){return canonical(std::move(text));}
std::pair<std::string,std::string> splitExtension(std::string name){
    name=path(std::move(name));const auto dot=name.find_last_of('.');
    // extractEverythingExceptExt/extractFileExt use the last literal dot,
    // including a dot in a directory component.
    if(dot==std::string::npos)return {name,{}};
    return {name.substr(0,dot),name.substr(dot+1)};
}
uint32_t u32(const Bytes& b,size_t at){demand(at<=b.size()&&b.size()-at>=4,"Truncated DDS header");
    return uint32_t(b[at])|uint32_t(b[at+1])<<8|uint32_t(b[at+2])<<16|uint32_t(b[at+3])<<24;}
constexpr std::array<std::string_view,4> handlers{"bik","dds","rcm","tga"};
bool powerOfTwo(uint32_t n){return n&&(n&(n-1))==0;}
uint32_t fullMipCount(uint32_t width,uint32_t height){
    uint32_t count=1;
    for(uint32_t edge=std::max(width,height);edge>1;edge>>=1)++count;
    return count;
}
uint32_t nextPowerOfTwo(uint32_t n,uint32_t maximum=4096){
    if(n>maximum)throw UnsupportedTextureLoading("Original texture allocation exceeds its supported dimension range");
    uint32_t out=1;
    while(out<n)out*=2;
    return out;
}
Dds2DAllocation allocation(const Bytes& bytes,uint32_t skip,bool mipmaps,uint32_t npot,bool cubeEdge=false){
    if(bytes.size()<128||u32(bytes,0)!=0x20534444)throw std::runtime_error("Invalid original DDS header");
    uint32_t width=u32(bytes,16),height=u32(bytes,12),count=std::max(1u,u32(bytes,28));
    if(!width||!height||count>32)throw UnsupportedTextureLoading("Original DDS allocation dimensions/mips are outside the bounded path");
    // DDS getInfo (0x22a750..0x22a770) chooses a volume only for declared nonzero depth.
    // CAPS2 cube-face flags do not select a cube allocation.
    if((u32(bytes,8)&0x800000u)&&u32(bytes,24))
        throw UnsupportedTextureLoading("Original DDS volume allocation is not the recovered 2D path");
    const auto fourcc=u32(bytes,84);
    if(fourcc>=0x31545844u&&fourcc<=0x35545844u&&((fourcc-0x31545844u)&0xffffffu)==0){
        uint32_t at=0;while(at<32&&(width>>at)!=4&&(height>>at)!=4)++at;
        if(at==32)throw UnsupportedTextureLoading("Original compressed DDS skip loop has no 4-pixel dimension");
        skip=std::min(skip,at);
    }
    skip=std::min(skip,count-1);if(width<=64)skip=0;
    count-=skip;width=std::max(1u,width>>skip);height=std::max(1u,height>>skip);
    // TextureManager22efd4 passes zero for source count1. The retained
    // PCDX8Texture2D constructor stores that value; getNumLods239c70 returns it.
    // Do not replace this with a newly invented generated-chain size.
    uint32_t destination=mipmaps?(count==1?0:count):1;
    if(cubeEdge){
        // createTexture's cube branch passes only the first face width; the
        // device checks that one edge against its original dimensions table.
        if(!powerOfTwo(width)||width>4096)throw std::runtime_error("Invalid original cube edge");
        return {width,width,destination};
    }
    if(!powerOfTwo(width)||!powerOfTwo(height)){
        if(npot==4){width=nextPowerOfTwo(width);height=nextPowerOfTwo(height);}
        else if(npot==5)throw UnsupportedTextureLoading("Original conditional NPOT allocation needs its renderer capability path");
        else throw std::runtime_error("Original TextureManager rejects non-power-of-two allocation");
    }
    if(width>4096||height>4096)throw std::runtime_error("Original PCDX8 dimension table rejects this texture");
    return {width,height,destination};
}
uint8_t targaTextureFormat(const Bytes& bytes){
    if(bytes.size()<18)return 0;
    if(bytes[2]==1)return 10;
    switch(bytes[16]){
    case 8:return 9;
    case 16:return 7;
    case 24:return 1;
    case 32:return 2;
    default:return 0;
    }
}
Dds2DAllocation targaAllocationAndReads(const Bytes& b,bool mipmaps,uint32_t npot,bool lightmapPalette){
    if(b.size()<18)throw std::runtime_error("Original Targa header read is short");
    const auto type=b[2],bits=b[16];
    if(type!=1&&type!=2&&type!=3&&type!=10)throw std::runtime_error("Original Targa image type is rejected");
    if(type==1&&bits!=8)throw UnsupportedTextureLoading("Unrecovered indexed Targa pixel width");
    if(type==1&&!lightmapPalette){
        // With the ordinary empty conversion table the requested format is P8.
        // The Mac device rejects D3DFMT_P8. Texture2D::lock cannot convert
        // a P8 source to the replacement device format, and returns false.
        // Let TextureManager try its next handler and existing default texture.
        throw std::runtime_error("Original Mac texture lock rejects P8 outside the lightmap conversion pass");
    }
    if(bits!=8&&bits!=16&&bits!=24&&bits!=32)throw std::runtime_error("Original Targa pixel format is rejected");
    const uint32_t width=uint32_t(b[12])|uint32_t(b[13])<<8,height=uint32_t(b[14])|uint32_t(b[15])<<8;
    if(!width||!height||width>4096||height>4096)throw std::runtime_error("Original Targa dimensions fail the supported allocation table");
    // loadHeader reads exactly18 bytes. This original handler does not skip
    // the optional ID field before pixels; do not substitute a modern decoder.
    size_t at=18,remaining=size_t(width)*height;const size_t pixelBytes=bits>>3;
    if(type==1){
        // Targa::load seeks past exactly 256 BGR triples when the renderer
        // supplies its level palette. This resource projection needs the same
        // allocation and full index read; Targa contributes no DDS bytes.
        at+=0x300;
        if(at>b.size())throw std::runtime_error("Short indexed Targa palette");
    }
    if(type==10){
        while(remaining){
            if(at>=b.size())throw UnsupportedTextureLoading("Original RLE Targa would consume an unwritten packet byte");
            const auto packet=b[at++];const auto count=std::min(remaining,size_t(packet&127)+1);
            const auto bytes=(packet&128)?pixelBytes:count*pixelBytes;
            if(bytes>b.size()-at)throw UnsupportedTextureLoading("Original RLE Targa would consume unwritten pixel bytes");
            at+=bytes;remaining-=count;
        }
    }else if(remaining*pixelBytes>b.size()-at)throw std::runtime_error("Original uncompressed Targa row read is short");
    uint32_t w=width,h=height;
    if(!powerOfTwo(w)||!powerOfTwo(h)){
        if(npot==4){w=nextPowerOfTwo(w);h=nextPowerOfTwo(h);}
        else if(npot==5)throw UnsupportedTextureLoading("Original conditional NPOT allocation needs its renderer capability path");
        else throw std::runtime_error("Original TextureManager rejects non-power-of-two allocation");
    }
    if(type==1&&(width!=w||height!=h))throw std::runtime_error("Indexed Targa conversion requires matching source and destination dimensions");
    // Targa locks mip0 even when the constructor requested zero mips. That
    // triggers nativeLock -> createNativeTexture2D -> Mac Create21cf4, whose
    // zero count becomes a chain down to1x1 before getNumLods is updated.
    return {w,h,mipmaps?fullMipCount(w,h):1};
}
OriginalMeshShaderMetadata readMeshShaderMetadata(const Bytes& bytes,bool dynamicVb){
    Reader r{bytes};OriginalMeshShaderMetadata result;result.version=r.u32();
    if(result.version<8||result.version>10)throw UnsupportedTextureLoading("Unrecovered original mesh version");
    r.u32();result.bounds.minimum={r.f32(),r.f32(),r.f32()};result.bounds.maximum={r.f32(),r.f32(),r.f32()};
    if(result.version>=10)result.objectLightmap=r.u8()!=0;
    const auto collisions=r.count(64);for(uint32_t n=0;n<collisions;++n)r.skip(r.u32());
    const auto lods=r.count(64);bool retaining=true;
    for(uint32_t n=0;n<lods;++n){
        OriginalMeshShaderLod lod;const auto materials=r.count(4096);
        struct Block{uint32_t stride,vertices,indices;};std::vector<Block> blocks;
        for(uint32_t p=0;p<materials;++p){lod.materials.push_back(r.string());r.skip(12);r.u32();r.u32();
            Block b{r.u32(),r.u32(),r.u32()};r.u32();lod.lastVertexCount=b.vertices;blocks.push_back(b);}
        for(const auto& b:blocks){const auto vertexBytes=uint64_t(b.stride)*b.vertices,indexBytes=uint64_t(b.indices)*2;
            demand(vertexBytes<=SIZE_MAX-indexBytes,"Mesh material byte count overflow");r.skip(size_t(vertexBytes+indexBytes));}
        result.storedLods.push_back(std::move(lod));
        if(retaining){++result.retainedLodCount;
            // Global previous vertex count begins at9999999 and persists for
            // a zero-material LOD; only a real block overwrites it.
            if(result.objectLightmap||(!dynamicVb&&materials&&result.storedLods.back().lastVertexCount<100))retaining=false;}
    }
    result.afterLodsOffset=r.p;return result;
}
}
OriginalMeshShaderMetadata readOriginalMeshShaderMetadata(const Bytes& bytes){return readMeshShaderMetadata(bytes,false);}
OriginalMeshShaderMetadata readOriginalAnimatedMeshShaderMetadata(const Bytes& bytes){return readMeshShaderMetadata(bytes,true);}
NetworkTextureLoading::NetworkTextureLoading(NetworkTextureFiles files,NetworkDdsObserver observer)
    :files_(std::move(files)),observer_(std::move(observer)){
    demand(bool(files_.exists)&&bool(files_.open)&&bool(observer_),"Original texture loading requires file and DDS-observer services");
}
void NetworkTextureLoading::requireDefaultNullCacheManager(bool isDefault)const{
    if(!isDefault)throw UnsupportedTextureLoading("Non-default original cache manager needs its resource/async-stream lifecycle");
}
void NetworkTextureLoading::addAlternativePath(const std::string& value){
    if(!alternativePathsLocked_)alternatives_.push_back(value);
}
void NetworkTextureLoading::unloadTextures(){textures_.clear();}
void NetworkTextureLoading::unloadTexture(const std::string& name){textures_.erase(splitExtension(name).first);}
void NetworkTextureLoading::unloadShaders(){shaders_.clear();shaderFiles_.clear();}
bool NetworkTextureLoading::loadCube(const Bytes& descriptor,NetworkTextureRequest& cube,uint32_t skip){
    std::array<std::string,6> faces;
    NetworkTextureRequest source;
    try{
        faces=AuthoredEnvironmentMap::readFaces({descriptor.begin(),descriptor.end()});
        source.file=faces.front();
        // TextureManager::getInfo opens the exact first filename. Later face
        // loads use the destination overload and its independent suffix search.
        const auto first=files_.open(source.file);
        if(!first)return false;
        const auto ext=splitExtension(source.file).second;
        if(ext=="dds"){
            source.dds=true;
            cube.allocation=allocation(*first,skip,mipmaps_,nonPowerOfTwoMode_,true);
            source.span=selectOriginalDdsChecksumSpan(first->data(),first->size(),{u32(*first,16),u32(*first,12),0});
            if(source.span.status==DdsChecksumSpan::Status::Unsupported)throw UnsupportedTextureLoading(source.span.diagnostic);
            if(source.span.status==DdsChecksumSpan::Status::OriginalLoadRejected)return false;
        }else if(ext=="tga"){
            source.span.textureFormat=targaTextureFormat(*first);
            if(!source.span.textureFormat)return false;
            const uint32_t edge=uint32_t((*first)[12])|uint32_t((*first)[13])<<8;
            if(!powerOfTwo(edge)||edge>4096)return false;
            cube.allocation={edge,edge,mipmaps_?0u:1u};
        }else if(ext=="bik"||ext=="rcm"){
            throw UnsupportedTextureLoading("Original cube first face needs a 2D info provider: "+source.file);
        }else return false;
    }catch(const UnsupportedTextureLoading&){throw;}catch(const std::runtime_error&){return false;}
    source.cube=true; // The target is an individual 2D face of this cube.
    for(const auto& face:faces){
        loadInto2D(face,source,cube.allocation);
        if(!journal_.back().loaded)return false;
    }
    cube.cube=true;
    cube.loaded=true;
    cube.span.status=DdsChecksumSpan::Status::NoContribution;
    cube.span.diagnostic="Original cube descriptor uses six in-place faces";
    return true;
}
std::optional<NetworkTextureRequest> NetworkTextureLoading::loadFile(const std::string& base,const std::string& extension,bool fallback,const std::string& authored){
    // An explicitly lowercase rcm is tried before enumerating registered
    // extensions, even when only a regional version of the descriptor exists.
    // On failure the original tries it again if listed by the ordinary search.
    for(int index=extension=="rcm"?-1:0;index<int(handlers.size());++index){
        const auto suffix=index<0?std::string_view("rcm"):handlers[size_t(index)];
        const auto direct=base+"."+std::string(suffix);
        if(index>=0&&!files_.exists(direct))continue;
        if(suffix=="bik"){
            if(!movieOpener_||direct.find("music/")!=std::string::npos)
                throw UnsupportedTextureLoading("Original Bink texture needs its native movie owner: "+direct);
            // The proxy receives the direct filename. Only stream handlers try
            // alternative texture paths. A failed create continues to the DDS.
            const auto size=movieOpener_(direct);
            if(!size)continue;
            NetworkTextureRequest movie;
            movie.authored=authored;movie.cacheName=base;movie.file=direct;
            movie.defaultTexture=fallback;movie.loaded=true;
            // calcSmallestPow2 uses a signed integer, independently of the
            // ordinary renderer's 4096-entry-boundary allocation tables.
            movie.allocation={nextPowerOfTwo(size->first,1u<<30),nextPowerOfTwo(size->second,1u<<30),1};
            movie.span.status=DdsChecksumSpan::Status::NoContribution;
            movie.span.diagnostic="Bink creates an unnamed movie surface";
            return movie;
        }
        const bool dds=suffix=="dds",targa=suffix=="tga";

        std::optional<Bytes> bytes;std::string resolved;
        const auto slash=direct.find_last_of('/');const auto tail=slash==std::string::npos?direct:direct.substr(slash);
        for(const auto& alternative:alternatives_){
            resolved=alternative+tail;bytes=files_.open(resolved);if(bytes)break;}
        if(!bytes){resolved=direct;bytes=files_.open(resolved);}if(!bytes)continue;
        NetworkTextureRequest request;request.authored=authored;request.cacheName=base;request.file=resolved;request.defaultTexture=fallback;request.dds=dds;
        const uint32_t skip=skipEnabled_?(temporarySkip_==UINT32_MAX?skip_:temporarySkip_):0;
        if(suffix=="rcm"){
            if(loadCube(*bytes,request,skip))return request;
            continue;
        }
        try{request.allocation=dds?allocation(*bytes,skip,mipmaps_,nonPowerOfTwoMode_):targaAllocationAndReads(*bytes,mipmaps_,nonPowerOfTwoMode_,lightmapPalette_!=nullptr);}
        catch(const UnsupportedTextureLoading&){throw;}
        catch(const std::runtime_error&){continue;}
        if(targa){request.loaded=true;request.span.status=DdsChecksumSpan::Status::NoContribution;
            request.span.diagnostic="Original Targa load emits no DDS checksum bytes";return request;}
        request.span=selectOriginalDdsChecksumSpan(bytes->data(),bytes->size(),request.allocation);
        if(request.span.status==DdsChecksumSpan::Status::Unsupported)
            throw UnsupportedTextureLoading(request.span.diagnostic+": "+resolved);
        if(request.span.status==DdsChecksumSpan::Status::OriginalLoadRejected)continue;
        request.loaded=true;
        if(observeDds_&&request.span.status==DdsChecksumSpan::Status::Selected)observer_(request,*bytes);
        // After the file reads, DDS invokes the default average filter for a
        // single source mip (22a364). Of the accepted DDS formats, the filter
        // locks RGB24 and RGBA32 at mip zero (225ec8..225f30). This creates
        // the device chain for later users of the cached texture.
        if(request.allocation.mipCount==0&&u32(*bytes,28)<=1&&
           (request.span.textureFormat==1||request.span.textureFormat==2))
            request.allocation.mipCount=fullMipCount(request.allocation.width,request.allocation.height);
        return request;
    }
    return {};
}
void NetworkTextureLoading::loadInto2D(const std::string& authored,const NetworkTextureRequest& source,Dds2DAllocation destination){
    auto [base,ext]=splitExtension(authored);
    for(const auto suffix:handlers){
        if(files_.exists(base+"."+std::string(suffix))){ext=suffix;break;}
    }
    NetworkTextureRequest request;
    request.authored=authored;request.file=base+"."+ext;request.inPlace=true;request.allocation=destination;
    request.dds=ext=="dds";
    if(request.dds||ext=="tga"){
        const auto bytes=files_.open(request.file);
        if(bytes&&request.dds){
            request.span=selectOriginalDdsChecksumSpan(bytes->data(),bytes->size(),destination);
            if(request.span.status==DdsChecksumSpan::Status::Unsupported)
                throw UnsupportedTextureLoading(request.span.diagnostic+": "+request.file);
            if(request.span.status!=DdsChecksumSpan::Status::OriginalLoadRejected){
                if(request.span.status==DdsChecksumSpan::Status::Selected){
                    if((!source.dds&&!source.cube)||source.span.textureFormat!=request.span.textureFormat)
                        throw UnsupportedTextureLoading("Original in-place DDS lock requires a different pixel format: "+request.file);
                    request.loaded=true;
                    if(observeDds_)observer_(request,*bytes);
                }else request.loaded=true;
            }
        }else if(bytes){
            if(source.cube){
                const auto format=targaTextureFormat(*bytes);
                if(!format){journal_.push_back(request);return;}
                if(format!=source.span.textureFormat)
                    throw UnsupportedTextureLoading("Unrecovered Targa cube-face format conversion: "+request.file);
                const uint32_t width=uint32_t((*bytes)[12])|uint32_t((*bytes)[13])<<8;
                const uint32_t height=uint32_t((*bytes)[14])|uint32_t((*bytes)[15])<<8;
                if(width!=destination.width||height!=destination.height)
                    throw UnsupportedTextureLoading("Unrecovered Targa cube-face size conversion: "+request.file);
            }else if(canonical(request.file)!=canonical(source.file))
                throw UnsupportedTextureLoading("Original in-place Targa conversion with a different source requires its destination lock: "+request.file);
            try{
                targaAllocationAndReads(*bytes,mipmaps_,nonPowerOfTwoMode_,lightmapPalette_!=nullptr);
                request.loaded=true;request.span.status=DdsChecksumSpan::Status::NoContribution;
            }catch(const UnsupportedTextureLoading&){throw;}catch(const std::runtime_error&){}
        }
    }else if(ext=="rcm"){
        // Cube::load requires IID_ITextureCube. The unnamed destination
        // supplied by this overload is always an ITexture2D.
        (void)files_.open(request.file);
    }
    journal_.push_back(std::move(request));
}
bool NetworkTextureLoading::loadTexture(const std::string& authored){
    auto [base,extension]=splitExtension(authored);NetworkTextureRequest request;request.authored=authored;request.cacheName=base;
    if(disabled_||base.empty()){journal_.push_back(request);return false;}
    auto hit=textures_.find(base);
    if(hit!=textures_.end()){request=hit->second.request;request.authored=authored;request.cacheHit=true;journal_.push_back(request);return true;}
    std::optional<NetworkTextureRequest> loaded;
    if(extension=="rcm"){
        struct Restore {bool& value;bool saved;~Restore(){value=saved;}};
        Restore mipmaps{mipmaps_,mipmaps_},observation{observeDds_,observeDds_};
        mipmaps_=false;observeDds_=false;
        loaded=loadFile(base,authored.substr(authored.find_last_of('.')+1),false,authored);
    }else loaded=loadFile(base,extension,false,authored);
    if(!loaded){base="texture/defaulttexture";hit=textures_.find(base);
        if(hit!=textures_.end()){request=hit->second.request;request.authored=authored;request.cacheHit=true;request.defaultTexture=true;journal_.push_back(request);return true;}
        const bool saved=mipmaps_;mipmaps_=true;
        try{loaded=loadFile(base,"dds",true,authored);}catch(...){mipmaps_=saved;throw;}
        // Original leaves mipmaps enabled if the fallback itself fails.
        if(loaded)mipmaps_=saved;
    }
    if(loaded){
        request=*loaded;request.authored=authored;
        const auto originalName=request.defaultTexture?std::string("texture/defaultTexture"):authored.substr(0,authored.find_last_of('.'));
        textures_.emplace(request.cacheName,CachedTexture{request,originalName,temporarySkip_,nonPowerOfTwoMode_,mipmaps_});
    }
    journal_.push_back(request);return request.loaded;
}
bool NetworkTextureLoading::reloadTexture(const std::string& authored){
    const auto base=splitExtension(authored).first;
    auto hit=textures_.find(base);
    if(hit==textures_.end())return false;
    auto replacement=loadFile(base,{},false,authored);
    if(!replacement)return false;
    hit->second.request=*replacement;
    journal_.push_back(std::move(*replacement));
    return true;
}
size_t NetworkTextureLoading::reloadAllTextures(){
    // TextureManager::reloadAll walks the NoCaseStringCompare cache in order.
    // Menu-prefix exclusion is case-insensitive. Its lightmap search is not.
    struct Restore {
        NetworkTextureLoading& loader;uint32_t skip,npot;bool mips;
        ~Restore(){loader.setMipSkip(skip);loader.setNonPowerOfTwoMode(npot);loader.setMipmapsEnabled(mips);}
    } restore{*this,skip_,nonPowerOfTwoMode_,mipmaps_};
    size_t reloaded=0;
    for(auto& [name,entry]:textures_){
        if(!entry.mipmaps||name.compare(0,4,"menu")==0||entry.originalName.find("ObjectLightmaps")!=std::string::npos)continue;
        skip_=entry.temporarySkip==UINT32_MAX?restore.skip:entry.temporarySkip;
        mipmaps_=entry.mipmaps;nonPowerOfTwoMode_=entry.nonPowerOfTwoMode;
        // The overload receives the extensionless cache key verbatim, which may
        // itself contain a dot. Do not remove a second extension.
        auto replacement=loadFile(name,{},false,entry.originalName);
        if(replacement){entry.request=*replacement;journal_.push_back(std::move(*replacement));++reloaded;}
    }
    return reloaded;
}
void NetworkTextureLoading::withObjectLightmapPalette(const ObjectLightmapPalette& palette,const std::function<void()>& load){
    // Mac texture-handler path for a renderer without native paletted textures.
    // Slot +0xa4 toggles precache-file collection, independently of mip skipping.
    // This client uses the original null disk-cache manager and collects no precache file.
    demand(!lightmapPalette_,"Nested renderer lightmap pass");
    lightmapPalette_=&palette;temporarySkip_=1;
    struct Restore{NetworkTextureLoading& owner;~Restore(){owner.lightmapPalette_=nullptr;owner.temporarySkip_=UINT32_MAX;}} restore{*this};
    load();
}
bool NetworkTextureLoading::loadShader(const std::string& authored){
    auto finish=[&](bool found,bool hit=false){
        const bool created=!found&&!defaultShaderCreated_;
        if(!found)defaultShaderCreated_=true;
        shaderJournal_.push_back({authored,found,hit,!found,created});return found;
    };
    auto name=path(authored);if(name.find(':')!=std::string::npos)
        throw UnsupportedTextureLoading("Original named shader handler prefix is not recovered: "+name);
    if(shaders_.count(name))return finish(true,true);
    const auto slash=name.find_last_of('/');if(slash==std::string::npos)return finish(false);
    const auto root=name.substr(0,slash),file=root+".rs";
    if(shaderFiles_.count(file))return finish(false);
    const auto bytes=files_.open(file);if(!bytes)return finish(false);
    const auto declarations=originalStandardMeshShaderDeclarations(std::string(bytes->begin(),bytes->end()));
    for(const auto& declaration:declarations){
        if(!declaration.texture.empty())loadTexture(declaration.texture);
        shaders_.insert(path(root+"/"+declaration.name));
    }
    shaderFiles_.insert(file);return finish(shaders_.count(name)!=0);
}
void NetworkTextureLoading::loadStandardMesh(const Bytes& bytes,const std::string& geometryFileName,bool simplifyMeshes){
    if(simplifyMeshes)throw UnsupportedTextureLoading("Original simplifyMeshes shader-name substitution is not recovered");
    const auto metadata=readOriginalMeshShaderMetadata(bytes);
    if(metadata.objectLightmap)throw UnsupportedTextureLoading("Object-lightmapped geometry needs its additional original lightmap loading order");
    loadStandardMeshShaders(metadata,geometryFileName,simplifyMeshes);
}
void NetworkTextureLoading::loadStandardMeshShaders(const OriginalMeshShaderMetadata& metadata,const std::string& geometryFileName,bool simplifyMeshes){
    if(simplifyMeshes)throw UnsupportedTextureLoading("Original simplifyMeshes shader-name substitution is not recovered");
    demand(metadata.retainedLodCount<=metadata.storedLods.size(),"Invalid original retained mesh LOD count");
    for(size_t lod=0;lod<metadata.retainedLodCount;++lod)for(const auto& material:metadata.storedLods[lod].materials){
        const auto shader=!material.empty()&&material.front()=='/'?material.substr(1):"StandardMesh/"+geometryFileName+"/"+material;
        // ShaderManager230e3c returns its generated DefaultShader when no
        // handler resolves this name. Its128x128 texture is allocated directly
        // and filled from RGB bytes; it performs no file/DDS checksum read.
        (void)loadShader(shader);
    }
}
void NetworkTextureLoading::loadAnimatedMeshShaders(const OriginalMeshShaderMetadata& metadata,const std::string& geometryFileName,bool simplifyMeshes){
    // Animated useDynamicVb is true: loadLods never simplifies its blocks and
    // loadShaders retains the same names even when simplifyMeshes is enabled.
    (void)simplifyMeshes;loadStandardMeshShaders(metadata,geometryFileName,false);
}
AiStartupCommandResult NetworkTextureLoading::dispatchSettings(const AiStartupCommand& command){
    const auto name=canonical(command.name);
    if(name=="shadermanager.settextureparam"){
        try{originalConsoleArgumentCount(command.args.size(),2,2);}
        catch(const OriginalConsoleRejectedCommand& e){return {AiStartupCommandStatus::Rejected,e.what()};}
        // The name extractor uses its static argument. The ITexture* extractor
        // constructs a fresh empty filename each time and calls load(name).
        std::istringstream nameInput(command.args[0]),textureInput(command.args[1]);
        std::string parameter,texture;
        if(nameInput>>parameter)shaderParameterName_=parameter;
        textureInput>>texture;
        const bool found=loadTexture(texture);
        auto key=shaderParameterName_;
        for(char& c:key)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        shaderParameters_[key]=found?std::optional<NetworkTextureRequest>(journal_.back()):std::nullopt;
        return {AiStartupCommandStatus::Applied,{}};
    }
    const bool alternative=name=="texturemanager.alternativepath"||name=="texturemanager.setalternativepath"||name=="texturemanager.addalternativepath";
    if(!alternative&&name!="texturemanager.mipmaps"&&name!="texturemanager.skipmipmaps")return {};
    if(command.args.size()!=1)return {AiStartupCommandStatus::Unsupported,"Texture setting query/argument conversion is not implemented"};
    if(alternative){addAlternativePath(command.args[0]);return {AiStartupCommandStatus::Applied,{}};}
    // Console conversion outside this bounded numeric spelling remains a
    // diagnostic, rather than guessing its original conversion outcome.
    uint32_t value=0;const auto& text=command.args[0];
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
    if(parsed.ec!=std::errc{}||parsed.ptr!=text.data()+text.size()||(name=="texturemanager.mipmaps"&&value>1))
        return {AiStartupCommandStatus::Unsupported,"Texture setting numeric spelling requires original console conversion"};
    if(name=="texturemanager.mipmaps")setMipmapsEnabled(value!=0);else setMipSkip(value);
    return {AiStartupCommandStatus::Applied,{}};
}
AiStartupCommandResult OriginalWaterTextureResources::command(NetworkTextureLoading& textures,const AiStartupCommand& command){
    const auto key=canonical(command.name);
    const std::array<std::string_view,3> commands{"water.texlayer1","water.texlayer2","water.normalmap"};
    const auto found=std::find(commands.begin(),commands.end(),key);
    if(found==commands.end())return {};
    if(command.args.size()!=1)return {AiStartupCommandStatus::Unsupported,"Water texture setter requires one authored name"};
    const auto index=size_t(found-commands.begin());
    auto& layer=layers_[index];
    const auto& name=originalRetainedConsoleWord(arguments_,key,command.args.front());
    // equalsIgnoreCase compares raw names. A slash change may reuse the
    // named texture cache while still reloading the unnamed destination.
    if(name.empty()||(layer.hasDestination&&strcasecmp(name.c_str(),layer.name.c_str())==0))
        return {AiStartupCommandStatus::Applied,{}};
    textures.setTemporaryMipSkip(0);
    struct Restore{NetworkTextureLoading& textures;~Restore(){textures.setTemporaryMipSkip(UINT32_MAX);}} restore{textures};
    if(textures.loadTexture(name)){
        const auto source=textures.requests().back();
        if(!source.dds&&splitExtension(source.file).second!="tga")
            throw UnsupportedTextureLoading("Original water source requires its ITexture2D interface: "+source.file);
        auto destination=source.allocation;
        destination.mipCount>>=1;
        textures.loadInto2D(name,source,destination);
        layer.hasDestination=true;
        layer.name=name;
    }else if(index==2){
        if(layer.hasDestination)layer.name=name;
        else layer.hasDestination=textures.loadTexture("texture/normalmap");
    }
    return {AiStartupCommandStatus::Applied,{}};
}
}
