// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include <array>
#include <list>
#include <memory>
#include <string>

namespace bf {
class PortalManager;
struct GameplaySoundPerformance;
struct EngineSoundInput;
struct AreaSoundDefinition;
using ObjectSoundPerformance=std::shared_ptr<GameplaySoundPerformance>;
// Original two zero-filled global bytes at 0x9a2910/0x9a2911. One shared
// settings owner supplies live values to declaration loading and object init.
class ObjectConstructionSoundSettings {
    uint8_t disabled_=0,reload_=0;
public:
    uint8_t disabled()const{return disabled_;}
    uint8_t reload()const{return reload_;}
    void setDisabled(uint8_t value){disabled_=value;}
    void setReload(uint8_t value){reload_=value;}
};
// Actual parser/console/performance owners supply these operations. A null
// performance after a failed parse is retained in the original ordered list.
struct ObjectSoundScriptServices {
    std::function<bool()> disabled;
    std::function<ObjectSoundPerformance()> createPerformance;
    std::function<std::string()> consoleDirectory;
    std::function<bool(const std::string&,GameplaySoundPerformance&)> parse;
};
class ObjectConstructionSoundTemplate {
    std::list<ObjectSoundPerformance> performances_;
    std::list<std::string> filenames_;
public:
    uint8_t attachToListener=0; // SimpleSoundTemplate +0xc, separate from destroyed.
    ObjectConstructionSoundTemplate()=default;
    ObjectConstructionSoundTemplate(const ObjectConstructionSoundTemplate&)=delete;
    ObjectConstructionSoundTemplate& operator=(const ObjectConstructionSoundTemplate&)=delete;
    const std::list<ObjectSoundPerformance>& performances() const{return performances_;}
    const std::list<std::string>& filenames() const{return filenames_;}
    void load(const std::string&,const ObjectSoundScriptServices&);
    void release();
    void reload(const ObjectSoundScriptServices&);
};

// Typed interface boundary for an actual native sound object. This module
// recovers construction/attachment calls, not a substitute playback engine.
struct ObjectConstructionSoundObject {
    std::function<void()> release;
    std::function<void(const ObjectSoundPerformance&)> addPerformance;
    std::function<void(ObjectNode&)> setObject;
    std::function<void()> play;
    std::function<void(unsigned,float)> setModifier;
    std::function<void()> stop;
    std::function<bool(unsigned,bool)> playPerformance; // One authored zero-based performance; true stops it.
    std::function<bool(unsigned,unsigned)> playPatch,stopPatch;
    std::function<void(const EngineSoundInput&)> sampleEngine;
    std::function<void(std::shared_ptr<const AreaSoundDefinition>)> bindArea;
};
struct ObjectConstructionTailState {
    explicit ObjectConstructionTailState(uint8_t templateDestroyed):
        destroyedBytes{templateDestroyed,templateDestroyed}{}
    // SimpleObject +f5/+f6 copied before physics. ObjectNode.destroyed (+d8)
    // is a different base-object field and is deliberately not modified here.
    std::array<uint8_t,2> destroyedBytes;
    bool decalPresent=false; // SimpleObject +f4
    std::shared_ptr<ObjectConstructionSoundObject> sound; // SimpleObject +100
};
struct ObjectConstructionDecalServices {
    std::function<uint8_t()> physicsFlags;
    uint8_t knownMask=0;
    std::function<void(ObjectNode&)> createAndAttach;
};
// Called after the dynamic-shadow flag phase, before geometry attachment.
void originalConstructObjectDecal(ObjectNode&,ObjectConstructionTailState&,
    const ObjectConstructionDecalServices&);
struct ObjectConstructionUpdateServices {
    std::function<uint8_t()> destroyed;
    std::function<bool()> hasArmor;
    std::function<void(ObjectNode&)> createAndAttachArmor;
};
// Called after geometry, before the separate AI-construction gate. Preserves
// two distinct updateFlags calls when both independent gates are true.
void originalConstructObjectUpdateArmor(ObjectNode&,const ObjectConstructionUpdateServices&);
struct ObjectSoundInitializationServices {
    std::function<bool()> disabled,reload;
    std::function<bool()> setupHasMenu;
    std::function<uint32_t()> templateClass;
    std::function<void()> configureSoldierLanguage;
    ObjectSoundScriptServices scripts;
    std::function<std::shared_ptr<ObjectConstructionSoundObject>()> createSoundObject;
};
// Called after AI construction. Disabled returns before touching prior owner.
// No sound object is created for the actual empty template-performance list.
void originalInitializeObjectSound(ObjectNode&,ObjectConstructionTailState&,
    ObjectConstructionSoundTemplate&,const ObjectSoundInitializationServices&);
struct ObjectConstructionPortalServices {
    std::function<bool()> gameIsAiLevel;
    std::function<bool()> isPortalPassing;
    std::function<simd::float3()> portalPassingPosition;
    PortalManager* manager=nullptr;
};
// Called after initSound. This is another live Game gate read, independent of
// the earlier AI gate and later SimpleObject::init sector-registration gate.
void originalConstructObjectPortalPassing(ObjectNode&,const ObjectConstructionPortalServices&);
}
