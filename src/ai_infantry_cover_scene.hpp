// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_cover_selection.hpp"
#include "ai_environment_grids.hpp"
#include "ai_infantry_take_cover.hpp"
namespace bf {
class AiInfantryCoverScene {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    AiInfantryCoverScene();
    ~AiInfantryCoverScene();
    void load(Vfs&,const Scene&,const SceneAiHierarchies&,const AiTemplateRegistry&,AiLiveInformationWorld&,AiEnvironmentGrids&,
        const std::function<double()>&);
    const AiCoverSelectionInformation* information(const AiLiveInformation&);
    const void* identity(ObjectNode&)const;
    void bindSampling(AiInfantryTakeCoverPlanServices&);
};
}
