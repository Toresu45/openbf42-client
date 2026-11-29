// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace bf {
struct ObjectTemplateDeclaration;
// Declaration-construction projection. These concrete constructor chains have
// no file opens, resource requests, nested template construction or publication.
// Derived simulation fields remain owned by their specific implementations;
// this does not authorize a live actor factory or silence unknown setters.
struct ObjectTemplateConstructor140 {
    const char* name;
    uint32_t classId,baseClassId,constructorAddress;
    bool bundleBase;
    uint32_t baseFlags=0,simplePhysicsFlags=0x10,collisionGroups=0;
};
const std::array<ObjectTemplateConstructor140,32>& originalTemplateConstructors140();
const ObjectTemplateConstructor140* originalTemplateConstructor140(std::string_view);
const ObjectTemplateConstructor140* originalTemplateConstructor140(uint32_t classId);
bool originalTemplateHasBundleBase(uint32_t classId);
// Must be called on a fresh declaration before manager ID/name publication.
void initializeOriginalTemplateDeclaration140(ObjectTemplateDeclaration&,
                                             const ObjectTemplateConstructor140&);
}
