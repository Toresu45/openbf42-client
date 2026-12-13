// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
#include "network_texture_loading132.hpp"
namespace bf::net {
// ParticleSystemTemplate::build/setTexture, invoked by the actual shared
// declaration consumer at ObjectTemplate.texture. This is resource loading;
// it does not fabricate initialized live objects or their network IDs.
bool buildOriginalSpriteResources132(const ObjectTemplateDeclaration&,NetworkTextureLoading&);
void setOriginalSpriteTexture132(ObjectTemplateDeclaration&,const std::string&,NetworkTextureLoading&);
void bindOriginalSpriteTextureCommands132(ObjectTemplateRegistry&,NetworkTextureLoading&);
}
