// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include "vfs.hpp"
#include "ai_weapon_template.hpp"
namespace bf {
// Ordered projection of the mounted objects' AI scripts. Non-AI console
// consumers run separately. Rejected declarations retain their file and line.
std::vector<AiStartupDiagnostic> loadAiObjectDeclarations(Vfs&,AiTemplateRegistry&,AiWeaponTemplateRegistry* weapons=nullptr);
}
