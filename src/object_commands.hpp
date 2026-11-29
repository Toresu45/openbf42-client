// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
namespace bf {
// Root IObject setters with verified inherited transform virtuals. Child and
// specialized derived virtuals are separate admission boundaries.
void originalSetRootObjectPosition(ObjectNode&,simd::float3);
void originalSetRootObjectTransformation(ObjectNode&,const simd::float4x4&);
void originalSetRootObjectRotation(ObjectNode&,simd::float3);
struct ObjectCommandCreationServices {
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>(const std::string&)> resolveTemplate;
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>()> activeTemplate;
    // The template factory constructs children in their established order but
    // does not initialize this root. The root init is called by Object.create.
    std::function<ObjectNode*(std::shared_ptr<const ObjectTemplateDeclaration>)> createObject;
    // Required original getMoveObjectToCameraMatrix0x2162c8 boundary. A caller
    // must bind actual camera/component/radius owners; a test matrix is only
    // an explicitly instrumented fixture, never complete game admission.
    std::function<simd::float4x4(ObjectNode&)> moveObjectToCameraMatrix;
    // True only when the bound placement and grid owners cannot observe a root's initial translation.
    std::function<bool(const ObjectTemplateDeclaration&)> overwritesUnusedInitialPosition;
    std::function<void(ObjectNode&)> initializeObject,queryObjectAfterInit;
};
struct ObjectCommandServices {
    std::function<ObjectNode*()> activeObject;
    std::function<void(ObjectNode*)> setActiveObject;
    // Actual ObjectManager name/ID lookup must supply the parsed object
    // argument. No template-name or scene-vector substitution is allowed.
    std::function<ObjectNode*(const std::string&)> resolveObject;
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>(ObjectNode&)> objectTemplate;
    std::function<void(std::shared_ptr<const ObjectTemplateDeclaration>)> setActiveTemplate;
    std::optional<ObjectCommandCreationServices> creation;
    std::function<const std::string&(ObjectNode&)> objectName;
    std::function<void(ObjectNode&,const std::string&)> setObjectName;
    std::function<void(ObjectNode&,int32_t)> setSpawnerGroup;
    std::function<void(ObjectNode&,int32_t)> setSpawnerTeam;
};
class ObjectCommandRuntime {
    ObjectCommandServices services_;
    std::map<ObjectNode*,std::map<std::string,AiStartupSource>> sources_;
    bool unadmittedSelection_=false;
    OriginalConsoleBoolArgument saveableArgument_;
    std::map<std::string,std::string> stringArguments_;
    void activate(ObjectNode*);
public:
    explicit ObjectCommandRuntime(ObjectCommandServices);
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    const std::map<std::string,AiStartupSource>& propertySources(ObjectNode&)const;
};
}
