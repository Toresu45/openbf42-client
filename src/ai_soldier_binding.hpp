// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
namespace bf {
class SoldierPreview;
class SoldierPlayerOwner;
class SoldierInventory;
struct ObjectNode;
struct AiSoldierKitAssociation {
    const SoldierInventory* inventory=nullptr;
    const ObjectNode* object=nullptr;
};
// Bind one actual BFSoldier generation before or after player/Kit attachment.
// These relations are distinct in retail: getWeapons, getKitId/ObjectManager,
// and PCO::getPlayer. Null is established absence; a missing getter is unknown.
// Callers retain the actor and callbacks until all its plugins are removed.
// Each getter must describe this actor, never the owner's replacement life.
struct AiSoldierBinding {
    SoldierPreview* actor=nullptr;
    std::function<SoldierPlayerOwner*()> player;
    std::function<const SoldierInventory*()> inventory;
    std::function<AiSoldierKitAssociation()> kit;
    // Compatible on-foot owner adapter. Captures the current actor once and
    // returns absent relations after the owner changes to another generation.
    static AiSoldierBinding owned(SoldierPlayerOwner&);
    // The server constructs the soldier AI before BFPlayer attaches this life.
    static AiSoldierBinding forActor(SoldierPlayerOwner&,SoldierPreview&);
};
}
