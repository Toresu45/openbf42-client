// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_effect_resources132.hpp"
#include "binary.hpp"
namespace bf::net {
namespace {
bool loadSpriteTexture(const std::string& name,NetworkTextureLoading& textures){
    textures.setTemporaryMipSkip(0);
    try{
        const bool loaded=textures.loadTexture("texture/"+name);
        textures.setTemporaryMipSkip(UINT32_MAX);
        return loaded;
    }catch(...){textures.setTemporaryMipSkip(UINT32_MAX);throw;}
}
}
bool buildOriginalSpriteResources132(const ObjectTemplateDeclaration& object,NetworkTextureLoading& textures){
    demand(object.templateClass==0x94a0,"Sprite resource build requires the original SpriteParticle class");
    if(object.spriteGeometryBuilt)return true;
    if(!object.spriteTextureName.empty()){
        object.spriteTextureLoaded=loadSpriteTexture(object.spriteTextureName,textures);
        if(!object.spriteTextureLoaded)return false;
    }
    object.spriteGeometryBuilt=true;return true;
}
void setOriginalSpriteTexture132(ObjectTemplateDeclaration& object,const std::string& name,NetworkTextureLoading& textures){
    demand(object.templateClass==0x94a0,"Sprite texture setter requires the original SpriteParticle class");
    const bool oldMipmaps=textures.mipmapsEnabled();
    if(!object.spriteUseMipMaps)textures.setMipmapsEnabled(false);
    try{
        // The original setter ignores build's false result, releases the prior
        // texture reference, then attempts the new request independently.
        if(!object.spriteGeometryBuilt)buildOriginalSpriteResources132(object,textures);
        object.spriteTextureLoaded=false;
        object.spriteTextureLoaded=loadSpriteTexture(name,textures);
        if(object.spriteTextureLoaded)object.spriteTextureName=name;
    }catch(...){if(!object.spriteUseMipMaps)textures.setMipmapsEnabled(oldMipmaps);throw;}
    if(!object.spriteUseMipMaps)textures.setMipmapsEnabled(oldMipmaps);
}
void bindOriginalSpriteTextureCommands132(ObjectTemplateRegistry& registry,NetworkTextureLoading& textures){
    registry.spriteTexture=[&textures](ObjectTemplateDeclaration& object,const std::string& name){setOriginalSpriteTexture132(object,name,textures);};
}
}
