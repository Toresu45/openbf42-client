// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include <array>
#include <memory>
#include <functional>

namespace bf {
class ConquestState;
class MenuLexicon;
// Coordinates are the original menu's 800x600 canvas, not drawable pixels.
struct SpawnMenuDraw {
    enum class Kind { Texture, Text };
    Kind kind=Kind::Texture;
    std::array<float,4> rectangle{0,0,0,0},rgba{1,1,1,1},uv{0,0,1,1};
    std::string texture,text,font,style;
    bool localized=false,textOutline=false;
    enum class Alignment { Left, Center, Right } alignment=Alignment::Left;
    size_t sourceOffset=0;
    std::optional<std::array<float,4>> clip;
    // Original PaintData order: top-left, top-right, bottom-right, bottom-left.
    // Present only when a retained RotateEffect changes picture coordinates.
    std::optional<std::array<std::array<float,2>,4>> corners;
};
struct SpawnMenuButton {
    std::string action;
    std::array<float,4> rectangle{0,0,0,0};
    int selectedKit=-1; // Original SetVariableAction value; -1 for ordinary buttons.
    int selectedTeam=-1;
    std::map<std::string,float> numericWrites; // Authored Set/ToggleVariable actions, in their evaluated click state.
    bool strictHit=false; // BfSelectButtonNode remains strict even for a kit index.
    bool contains(float x,float y) const;
};
// Original BfListBoxData columns are absolute X offsets, including its
// constructor's first column at zero. Unknown cells are left absent.
struct SpawnMenuListCell {
    std::string text,picture;
    std::array<float,4> rgba{1,1,1,1};
    std::array<float,4> pictureRect{0,0,0,0}; // X offset,Y offset,width,height
};
struct SpawnMenuListBackground {
    std::array<float,4> rgba;
    float x,y,height,widthAdjustment;
};
struct SpawnMenuList {
    std::vector<float> columns;
    std::vector<std::vector<SpawnMenuListCell>> rows;
    std::map<size_t,SpawnMenuListBackground> backgrounds;
    size_t visibleRows=SIZE_MAX;
    unsigned firstBaselineRows=1;
    float textY=0,horizontalOffset=0;
    bool outline=false,chat=false;
    size_t selectedRow=SIZE_MAX;
    // Front-end list rows are a viewport slice; retain the full data extent.
    size_t totalRows=SIZE_MAX,firstRow=0;
};
struct SpawnMenuView {
    bool shown=true,alive=false;
    int team=2;
    // Kit selectors may be exposed as a visual preview before weapon equipping.
    bool includeKitPanel=false,includeScoreboard=false;
    bool includeTeamSelection=false;
    float mouseX=-1,mouseY=-1;
    std::map<std::string,float> numbers;
    std::map<std::string,std::string> strings;
    std::map<std::string,SpawnMenuList> lists;
};
struct SpawnMenuFrame {
    std::vector<SpawnMenuDraw> draws;
    std::vector<SpawnMenuButton> buttons;
};
class SpawnMenuProfile {
    struct Impl;
    std::shared_ptr<const Impl> impl_;
    static SpawnMenuProfile hudFromMenu(const Bytes&,bool weaponSelectionOnly);
    static SpawnMenuProfile boundHudFromMenu(const Bytes&,bool scope,const std::string& binding="Recover/ShowRecover");
public:
    float width=800,height=600;
    static SpawnMenuProfile fromMenu(const Bytes&);
    static SpawnMenuProfile load(Vfs&);
    static SpawnMenuProfile roundClockFromMenu(const Bytes& bytes){return boundHudFromMenu(bytes,false,"Time/ShowTime");}
    // Original soldier stance/health and occupied-vehicle health subtrees.
    static SpawnMenuProfile healthFromMenu(const Bytes&);
    // The weapon chooser has its own SelectingWeapon visibility condition.
    static SpawnMenuProfile weaponSelectionFromMenu(const Bytes&);
    // Original CrossHair/ScopeIndex branch, retaining authored outer gates.
    static SpawnMenuProfile scopeFromMenu(const Bytes&);
    // Independent original healing/repairing feedback subtree.
    static SpawnMenuProfile recoveryFromMenu(const Bytes&);
    // Original proximity indicators, preserving serialized order/placement.
    static SpawnMenuProfile supplyFromMenu(const Bytes&);
    static SpawnMenuProfile hitIndicationFromMenu(const Bytes&);
    static SpawnMenuProfile nearbyFlagFromMenu(const Bytes&);
    static SpawnMenuProfile damageFromMenu(const Bytes&);
    // Original submarine branches straddle the dynamically bound MapPath.
    // Only the after-map profile owns their normal-update actions.
    static SpawnMenuProfile submarineFromMenu(const Bytes&,bool beforeMap=false);
    static SpawnMenuProfile vehiclePlayersFromMenu(const Bytes&);
    static SpawnMenuProfile turretFromMenu(const Bytes&);
    // Original desertion warning, countdown, background, and visibility gate.
    static SpawnMenuProfile combatAreaFromMenu(const Bytes&);
    static SpawnMenuProfile radioFromMenu(const Bytes&);
    // Original ticket strip and aggregate control-point ownership row.
    static SpawnMenuProfile conquestFromMenu(const Bytes&);
    // Narrow original round-end heading; statistics/campaign lists remain
    // with their own unimplemented producers.
    static SpawnMenuProfile debriefingHeadingFromMenu(const Bytes&);
    // The authored local-skirmish result graph, including its timed replay
    // action. Campaign progression and multiplayer automatic cycling are
    // separate producers; this profile does not synthesize them.
    static SpawnMenuProfile debriefingFromMenu(const Bytes&);
    static SpawnMenuProfile scoreboardFromMenu(const Bytes&);
    static SpawnMenuProfile serverMessageFromMenu(const Bytes&);
    static SpawnMenuProfile voteFeedbackFromMenu(const Bytes&);
    static SpawnMenuProfile messagesFromMenu(const Bytes&);
    static SpawnMenuProfile chatFromMenu(const Bytes&,bool team);
    static SpawnMenuProfile artilleryFromMenu(const Bytes&);
    // Handles an authored variable-setting button. Its eventual function
    // action is delivered by updateNumbers, after the authored fade.
    bool activateButton(const std::string&,std::map<std::string,float>&) const;
    // Original named numeric fallbacks encountered in this projected graph.
    std::map<std::string,float> numericDefaults() const;
    // Only the supported authored ActionNode/timeout graph is retained.
    // The synchronous callback must update any changed bound values before
    // traversal continues, as an original CallFunctionAction does.
    void updateNumbers(std::map<std::string,float>&,float seconds,
        const std::function<void(const std::string&)>&) const;
    SpawnMenuFrame paint(const SpawnMenuView&) const;
    // Includes hover art; empty texture means an untextured colored quad.
    std::vector<std::string> textures() const;
    std::vector<std::string> fonts() const;
    // The original resource manager resolves authored .tga picture names to
    // the shipped menu DDS. No reconstructed/repainted menu artwork is used.
    static std::string textureAsset(Vfs&,const std::string& authoredName,const std::string& levelPrefix={},bool required=true);
};
void bindConquestHud(SpawnMenuView&,const ConquestState&,
    const std::string& alliedFlag,const std::string& axisFlag,bool mapFullscreen=false,
    const std::array<bool,3>& blink={false,false,false});
void bindTeamScoreHud(SpawnMenuView&,const std::array<int,3>& scores,const std::vector<int>& controlPoints,
    const std::string& alliedFlag,const std::string& axisFlag,bool playing,bool showControlPoints,
    const std::array<bool,3>& blink={false,false,false});
void bindConquestDebriefingHeading(SpawnMenuView&,const ConquestState&,int localTeam,const MenuLexicon&);
}
