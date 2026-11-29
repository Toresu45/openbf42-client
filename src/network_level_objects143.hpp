// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_camera_placement.hpp"
#include "object_commands.hpp"
#include "object_game_context.hpp"
#include "object_identity_registry.hpp"
#include "object_precache136.hpp"
#include "network_join_content.hpp"

namespace bf {
struct OriginalLevelObjectServices143 {
    std::function<ObjectPrecacheInstance136(std::shared_ptr<const ObjectTemplateDeclaration>)> create;
    std::function<void(std::shared_ptr<const ObjectTemplateDeclaration>)> precache;
};
// Game54faa0: three team-skin constructions each, then ordered kit map,
// then the manager's live insertion-ordered extra-precache list.
void originalPrecacheLevelObjects143(const ObjectGameContext&,ObjectTemplateRegistry&,
    const ObjectIdentityRegistry&,const OriginalLevelObjectServices143&);
// Game54fc80's final registered-object traversal calls updateComponents,
// not init. All three BObject interface specializations have this same body.
void originalUpdateObjectComponents143(ObjectNode&);
void originalUpdateLoadedObjectComponents143(const ObjectIdentityRegistry&);
}

namespace bf::net {
class NetworkClientLevel143;
struct NetworkLevelObjectServices143 {
    std::function<simd::float4x4()> cameraTransformation;
    std::function<ObjectNode*(const std::string&)> resolveObject;
};
// Concrete StaticObjects console and final object phases of the retained
// network level. It neither constructs a local round nor substitutes meshes
// for missing original object classes.
class NetworkLevelObjects143 {
    NetworkClientLevel143& level_;
    NetworkLevelObjectServices143 services_;
    ObjectNode* active_=nullptr;
    std::optional<std::string> selectedSun_;
    std::map<ObjectNode*,ObjectPrecacheInstance136> created_;
    std::unique_ptr<ObjectCommandRuntime> commands_;
public:
    NetworkLevelObjects143(NetworkClientLevel143&,NetworkLevelObjectServices143);
    AiStartupCommandResult command(const AiStartupCommand&);
    bool phase(NetworkJoinLoadPhase);
};
}
