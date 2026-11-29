// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include "player_action.hpp"
#include <memory>
#include <optional>

namespace bf {
class SoldierPlayerOwner;
// One shared game-lifetime projection of AIPlayer::identityMatrix. The first
// wrapper constructor allocates it; destroying a wrapper does not release it.
class AiPlayerSharedState {
    friend class AiPlayerOwner;
    std::unique_ptr<simd::float4x4> identity_;
    void initialize();
public:
    AiPlayerSharedState()=default;
    AiPlayerSharedState(const AiPlayerSharedState&)=delete;
    bool identityInitialized()const{return bool(identity_);}
    const simd::float4x4& identity()const;
};
// Concrete selected ICamera interface, not a presentation/chase-camera pose.
// Missing selection and an unresolved selection provider are distinct.
struct AiPlayerCameraBinding {
    std::function<simd::float4x4()> objectTransformation;
    std::function<void(float,simd::float4x4&)> lookAtTransformation;
};
struct AiPlayerCameraServices {
    std::function<std::optional<AiPlayerCameraBinding>(SoldierPlayerOwner&)> selectedCamera;
};
struct AiPlayerSideServices {
    // PlayerManager::getLocalPlayer, read AFTER actual side/group writes.
    std::function<SoldierPlayerOwner*()> localPlayer;
    // Actual BfMenu::checkLanguageSoundDir on the current Setup menu.
    std::function<void()> checkLanguageSoundDirectory;
};
struct AiPlayerAssociationServices {
    // IObject::getComponent(IID_IAIObject,IID_IAIObject): nullopt is unknown;
    // present nullptr is an established absent component.
    std::function<std::optional<const void*>(ObjectNode&)> objectAi;
    // BFPlayer+78 is setDefaultVehicle: it initially holds the real free camera
    // and later the soldier. An explicit provider admits that unspawned phase.
    std::function<ObjectNode*(SoldierPlayerOwner&)> defaultObject={};
};
struct AiPlayerActionServices {
    // Resolve this actual BFPlayer's existing +0x15c buffer, never another
    // player's queue or a newly constructed temporary action owner.
    std::function<PlayerActionBuffer&(SoldierPlayerOwner&)> actionBuffer;
};

// Original four-byte AIPlayer wrapper projected onto the existing native
// actual-player ownership record. It borrows the player: construction does not
// create an actor, name, input, action buffer, kit, spawn or BFPlayer.
class AiPlayerOwner {
    AiPlayerSharedState& shared_;
    SoldierPlayerOwner* player_;
    SoldierPlayerOwner& requirePlayer()const;
public:
    explicit AiPlayerOwner(AiPlayerSharedState&,SoldierPlayerOwner* player=nullptr);
    AiPlayerOwner(const AiPlayerOwner&)=delete;
    ~AiPlayerOwner()=default; // Original destructor is blr; not player removal.
    void setPlayer(SoldierPlayerOwner* player){player_=player;}
    SoldierPlayerOwner* getPlayer()const{return player_;}
    SoldierPlayerOwner* getBFPlayer()const{return player_;}
    const AiPlayerSharedState& sharedState()const{return shared_;}
    int getId()const;
    bool getIsAlive()const;
    int getSide()const;
    void setSide(int,const AiPlayerSideServices&);
    int getSpawnGroup()const;
    void setSpawnGroup(int);
    int getSpawnKit()const;
    void setSpawnKit(int);
    // BFPlayer input ID +0x5c is not its player ID +0x60. No fallback.
    int getInputId(const std::function<int(SoldierPlayerOwner&)>&)const;
    std::string getName(const std::function<std::string(SoldierPlayerOwner&)>&)const;
    void setName(const std::string&,const std::function<void(SoldierPlayerOwner&,const std::string&)>&);
    simd::float4x4 getCameraTransformation(const AiPlayerCameraServices&)const;
    void getCameraLookAtTransformation(simd::float4x4&,const AiPlayerCameraServices&)const;
    const void* getSoldier(const AiPlayerAssociationServices&)const;
    const void* getCurrentVehicle(const AiPlayerAssociationServices&)const;
    // Reuses the established twenty-byte conversion and real pushBack. The
    // action tail remains unknown; neither clock nor queue index is invented.
    void addInput(const AiPlayerInput&,const AiPlayerActionServices&);
};
}
