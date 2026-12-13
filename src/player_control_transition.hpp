// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include <list>
#include <optional>
namespace bf {
class PlayerConstruction;
// Normalized original ICamera/IPlayerObject pointers identify their actual
// object owner. These are constructor-owned BFPlayer fields, not extra actors.
struct PlayerControlState {
    ObjectNode* controlled=nullptr; // +54
    ObjectNode* selectedCamera=nullptr; // +58
    std::optional<ObjectNode*> defaultCamera; // +84, unwritten in constructor
    std::list<ObjectNode*> networkObjects; // +150
};
struct PlayerControlBinding {
    // Original IPlayerControlObject+20 and +34. Owners supply actual behavior
    // and their real camera list; missing producers are never successful stubs.
    std::function<void(PlayerConstruction*,bool)> enter;
    std::function<const std::list<ObjectNode*>&()> cameras;
};
struct PlayerNetworkObjectBinding {
    // A present binding means raw IObject+68 exists. Null ownerPlayerId is an
    // established absent INetworkableObject query result, not unknown state.
    int32_t* ownerPlayerId=nullptr;
};
struct PlayerControlServices {
    std::function<ObjectNode*(ObjectNode&)> queryObject;
    std::function<PlayerControlBinding*(ObjectNode&)> queryControl;
    std::function<void(ObjectNode&,int,PlayerConstruction&)> handleMessage;
    std::function<std::optional<PlayerNetworkObjectBinding>(ObjectNode&)> networkObject;
    // Actual IObject::getChild dispatch; queryObject still follows non-null.
    std::function<ObjectNode*(ObjectNode&)> child;
    std::function<uint32_t(ObjectNode&)> templateClass;
};
// Original player methods over the one constructor-owned state. Partial
// writes before a missing semantic producer remain visible, as in the reached
// original phase; callers must supply complete actual bindings for admission.
class PlayerControlTransitions {
    static PlayerControlBinding* control(ObjectNode*,const PlayerControlServices&);
    static bool setVehicleInner(PlayerConstruction&,ObjectNode*,int,const PlayerControlServices&);
    static void clearObjects(PlayerConstruction&,const PlayerControlServices&);
    static void buildObjects(PlayerConstruction&,ObjectNode&,int,const PlayerControlServices&,unsigned);
public:
    static void setDefaultCamera(PlayerConstruction&,ObjectNode*,const PlayerControlServices&);
    static void setDefaultVehicle(PlayerConstruction&,ObjectNode*);
    static bool setVehicle(PlayerConstruction&,ObjectNode*,int,const PlayerControlServices&);
};
}
