// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "player_render_view.hpp"
#include <string>
#include <vector>
namespace bf {
class PlayerConstruction;
struct EngineClassDeclaration {uint32_t id=0;std::string name;uint32_t factoryAddress=0;};
struct EngineClassInfo:EngineClassDeclaration {const void* server=nullptr;};
// ClassManager's class-list subgroup. Module references/singleton registration,
// other factories and full initSingletons remain separate. Factory addresses
// identify recovered native implementations; no original pointer is executed.
class EngineClassRegistry {
    std::vector<EngineClassInfo> classes_;
    std::function<bool(const std::string&,const std::string&)> equals_;
    std::vector<std::string> diagnostics_;
public:
    explicit EngineClassRegistry(std::function<bool(const std::string&,const std::string&)> equals):equals_(std::move(equals)){}
    const EngineClassInfo* find(uint32_t)const;
    const EngineClassInfo* find(const std::string&)const;
    void appendClassDeclarations(const void* actualServer,const std::vector<EngineClassDeclaration>&);
    const auto& classes()const{return classes_;}
    const auto& diagnostics()const{return diagnostics_;}
};
class RendererMiscModule {
public:
    static std::vector<EngineClassDeclaration> originalClassList();
    void registerClasses(EngineClassRegistry& registry)const{registry.appendClassDeclarations(this,originalClassList());}
};
// Owns the recovered RenderView factory/reference-count subgroup and the
// independently mutable current-view slot. This does not render a frame or
// initialize the platform renderer. Shared FOV state outlives these objects.
class PlayerRenderViewRuntime {
    struct Allocation {std::unique_ptr<PlayerRenderView> view;uint32_t references=1;bool retired=false;};
    EngineClassRegistry& classes_;
    PlayerRenderViewSharedState& shared_;
    std::vector<Allocation> allocations_;
    PlayerRenderView* current_=nullptr;
    Allocation& owned(PlayerRenderView*);
public:
    static constexpr uint32_t classId=0x0b02c400,interfaceId=0x7a13e;
    PlayerRenderViewRuntime(EngineClassRegistry& classes,PlayerRenderViewSharedState& shared):classes_(classes),shared_(shared){}
    PlayerRenderViewRuntime(const PlayerRenderViewRuntime&)=delete;
    PlayerRenderViewRuntime& operator=(const PlayerRenderViewRuntime&)=delete;
    PlayerRenderView* create(uint32_t classId,uint32_t interfaceId,const void* outer=nullptr);
    uint32_t addRef(PlayerRenderView*);
    uint32_t release(PlayerRenderView*);
    size_t liveAllocations()const;
    // Original release -> class lookup/factory -> publish, including null.
    void createCurrentSingleton(uint32_t selectedClass=classId,uint32_t selectedInterface=interfaceId);
    PlayerRenderView* current()const{return current_;}
    const PlayerRenderView& currentView()const;
    void setCurrentFieldOfView(float);
    // Admitted renderWorld view-selection/FOV subphase. The complete render
    // caller saves current() beforehand and later restores it without addRef.
    void selectPlayerView(const PlayerConstruction&,const PlayerRenderView* saved,uint8_t renderSetupFlag);
    void restoreCurrentView(PlayerRenderView* saved){current_=saved;}
};
}
