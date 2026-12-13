// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_construction_tail.hpp"
#include "gameplay_audio.hpp"
#include "portal_manager.hpp"

namespace bf {
namespace {
ObjectSoundPerformance createPerformance(const ObjectSoundScriptServices& services) {
    demand(bool(services.createPerformance),"Sound template requires actual performance factory");
    return services.createPerformance();
}
void parsePerformance(ObjectSoundPerformance& performance,const std::string& path,
    const ObjectSoundScriptServices& services) {
    demand(performance&&bool(services.parse),"Sound template requires actual performance/parser owner");
    if(!services.parse(path,*performance))performance.reset();
}
}
void ObjectConstructionSoundTemplate::load(const std::string& filename,const ObjectSoundScriptServices& services) {
    demand(bool(services.disabled),"Sound template needs current disableSoundScript state");
    if(services.disabled())return;
    auto performance=createPerformance(services);
    demand(bool(services.consoleDirectory),"Sound template needs actual console working directory");
    filenames_.push_back(services.consoleDirectory()+filename);
    parsePerformance(performance,filenames_.back(),services);
    performances_.push_back(std::move(performance));
}
void ObjectConstructionSoundTemplate::release() {
    // Preserve sequential releases before the list is cleared.
    for(auto& performance:performances_)performance.reset();
    performances_.clear();
}
void ObjectConstructionSoundTemplate::reload(const ObjectSoundScriptServices& services) {
    release();
    // reloadSoundScript does not test the global disable flag or query the
    // console directory again. Filenames are retained, including failed loads.
    for(const auto& filename:filenames_) {
        auto performance=createPerformance(services);
        parsePerformance(performance,filename,services);
        performances_.push_back(std::move(performance));
    }
}
void originalConstructObjectDecal(ObjectNode& object,ObjectConstructionTailState& state,
    const ObjectConstructionDecalServices& services) {
    demand((services.knownMask&0x40)&&bool(services.physicsFlags),"Object decal stage needs actual known template flag");
    if(!(services.physicsFlags()&0x40))return;
    demand(bool(services.createAndAttach),"Object decal stage needs actual DecalManager creation/attachment");
    services.createAndAttach(object);
    state.decalPresent=true;
}
void originalConstructObjectUpdateArmor(ObjectNode& object,const ObjectConstructionUpdateServices& services) {
    demand(bool(services.destroyed),"Object update stage needs actual destroyed template byte");
    if(services.destroyed())object.updateFlags(0x1000);
    demand(bool(services.hasArmor),"Object update stage needs actual hasArmor template byte");
    if(services.hasArmor()) {
        object.updateFlags(0x1000);
        demand(bool(services.createAndAttachArmor),"Object Armor stage needs actual template component factory");
        services.createAndAttachArmor(object);
    }
}
void originalInitializeObjectSound(ObjectNode& object,ObjectConstructionTailState& state,
    ObjectConstructionSoundTemplate& definition,const ObjectSoundInitializationServices& services) {
    demand(bool(services.disabled),"Object sound init needs current disableSoundScript state");
    if(services.disabled())return;
    if(state.sound) {
        demand(bool(state.sound->release),"Object sound init needs actual prior sound release");
        state.sound->release();
        state.sound.reset();
    }
    demand(bool(services.setupHasMenu),"Object sound init needs actual Setup BfMenu presence");
    if(services.setupHasMenu()) {
        demand(bool(services.templateClass),"Object sound language gate needs actual template class");
        if(services.templateClass()==0x9493) {
            demand(bool(services.configureSoldierLanguage),"Soldier sound init needs actual language-directory producer");
            services.configureSoldierLanguage();
        }
    }
    demand(bool(services.reload),"Object sound init needs current reloadSoundScript state");
    if(services.reload())definition.reload(services.scripts);
    if(definition.performances().empty())return;
    demand(bool(services.createSoundObject),"Object sound init needs actual SoundObject factory");
    state.sound=services.createSoundObject();
    if(!state.sound)return; // Actual factory allocation failure leaves a null field.
    for(const auto& performance:definition.performances()) {
        demand(bool(state.sound->addPerformance),"SoundObject needs actual addPerformance operation");
        state.sound->addPerformance(performance);
    }
    demand(bool(state.sound->setObject),"SoundObject needs actual owner binding");
    state.sound->setObject(object);
    demand(bool(state.sound->play),"SoundObject needs actual initial play operation");
    state.sound->play();
}
void originalConstructObjectPortalPassing(ObjectNode& object,const ObjectConstructionPortalServices& services) {
    demand(bool(services.gameIsAiLevel),"Object portal stage needs live Game::getIsAiLevel");
    if(!services.gameIsAiLevel())return;
    demand(bool(services.isPortalPassing),"Object portal stage needs actual template isPortalPassing");
    if(!services.isPortalPassing())return;
    demand(services.manager&&bool(services.portalPassingPosition),"Object portal stage needs actual manager and authored coordinate");
    services.manager->registerPassing(object,services.portalPassingPosition());
}
}
