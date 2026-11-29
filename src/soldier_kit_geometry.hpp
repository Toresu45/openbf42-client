// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include "scene.hpp"
namespace bf {
class ObjectTemplateRegistry;
struct SoldierKitGeometryDefinition {
    std::string type,file,source;
    size_t line=0;
    V3 scale={1,1,1};
    std::string skin;
};
// GeometryTemplate projection shared by dropped Kits, worn KitParts and handheld meshes. Uses
// the mounted FileManager providers and recovered object CON execution order;
// this is not a complete GeometryTemplate class/runtime implementation.
struct SoldierKitGeometryCatalog {
    std::map<std::string,SoldierKitGeometryDefinition> definitions;
    std::vector<AiStartupDiagnostic> diagnostics,selectorDiagnostics;
    std::shared_ptr<const ObjectTemplateRegistry> lodSelectors;
    static std::shared_ptr<const SoldierKitGeometryCatalog> load(Vfs&);
    AiStartupCommandResult command(const AiStartupCommand&);
private:
    std::string active_;
};
}
