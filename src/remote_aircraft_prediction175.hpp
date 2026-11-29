// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <memory>
namespace bf {
struct AiPlayerInput;
struct ObjectNode;
struct Terrain;
class RemoteActorWorld143;
// One client's controlled aircraft. Only numbered physics states are retained;
// the network registration and world-object owners remain with the level.
class RemoteAircraftPrediction175 {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    RemoteAircraftPrediction175();
    ~RemoteAircraftPrediction175();
    void clear();
    void beforeInput(RemoteActorWorld143&,ObjectNode&,uint32_t sequence);
    bool restore(RemoteActorWorld143&,ObjectNode&,uint32_t confirmed);
    bool advance(RemoteActorWorld143&,ObjectNode&,const Terrain&,const AiPlayerInput&,float seconds,uint32_t sequence,bool normalFrame);
    ObjectNode* retainedRoot()const;
    ObjectNode* pendingRoot()const;
    bool finishDeferredContacts(RemoteActorWorld143&,const Terrain&,bool replay=false);
};
}
