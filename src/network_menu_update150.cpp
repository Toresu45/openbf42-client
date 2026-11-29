// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_menu_update150.hpp"
#include "meme_records.hpp"
#include "player_profile.hpp"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace bf::net::menu {
namespace {
[[noreturn]] void pending(const StartupObject& n,const std::string& operation){
    throw std::runtime_error("Menu "+operation+" requires "+(n.type.empty()?"registered object":n.type)
        +(n.name.empty()?"":" "+n.name)+" in "+n.stream+" at "+std::to_string(n.offset));
}
float asFloat(uint32_t word){float f;std::memcpy(&f,&word,4);return f;}
void checkDepth(unsigned depth){demand(depth<=512,"Menu callback nesting exceeded");}
}
StartupObject* StartupGraph::add(const std::string& type,const std::string& name,const std::string& stream,size_t at){
    nodes_.emplace_back();
    auto& n=nodes_.back();n.type=type;n.name=name;n.stream=stream;n.offset=at;
    if(!name.empty())named_[name]=&n;
    return &n;
}
StartupObject* StartupGraph::find(const std::string& name)const{
    const auto it=named_.find(name);
    return it==named_.end()?nullptr:it->second;
}
void StartupGraph::bindOriginalMenuData(std::set<std::string>& names,const FrontProfiles* profiles){
    profiles_=profiles;
    // BfMenu::BfMenu +0x15c,+0x164,+0x17c,+0x188, followed by
    // registerMenuData, before Setup::initMenu calls BfMenu::load.
    auto bind=[&](const char* name,const char* type,uint32_t initial){
        names.insert(name);
        add(type,name,"BfMenu",0)->words.push_back(initial);
    };
    bind("InitEffect","IntData",0xffffffff);
    bind("FocusEffect/Init/ShowBackground","BoolData",0);
    bind("IsMainMenu","BoolData",1);
    bind("Navigate","IntData",0xffffffff);
    // Profile::registerMenuData binds its constructor byte +0x30 here.
    bind("Profile/ShowProfile","BoolData",0);
    // Profile::registerMenuData constructs a list with active row zero and
    // columns 0, 250, 400. Profile::initProfile fills it later.
    names.insert("Profile/ProfileList");add("BfListBoxData","Profile/ProfileList","Profile",0);
    names.insert("Profile/InitProfile");add("MemberFunction","Profile/InitProfile","Profile",0);
    names.insert("Options/General/PlayerName");add("StringData","Options/General/PlayerName","GeneralOptions",0);
}
float StartupGraph::value(StartupObject* n,unsigned depth){
    checkDepth(depth);
    const auto& t=n->type;
    if(t=="BoolData")return n->words.at(0)!=0;
    if(t=="IntData")return static_cast<float>(static_cast<int32_t>(n->words.at(0)));
    if(t=="FloatData")return asFloat(n->words.at(0));
    if(t=="StringData")return static_cast<float>(std::atof(n->text.c_str())); // 0x511704, stringToFloat
    if(t=="PointerXData"||t=="PointerYData")return 0; // startup pointer
    if(t=="AddData"||t=="SubData"||t=="MulData"||t=="DivData"){
        if(!n->objects[0]||!n->objects[1])return 0;
        const float right=value(n->objects[1],depth+1),left=value(n->objects[0],depth+1);
        if(t=="AddData")return left+right;
        if(t=="SubData")return left-right;
        if(t=="MulData")return left*right;
        return left/right;
    }
    if(t=="NotData")return n->objects[0]&&value(n->objects[0],depth+1)==0;
    if(t=="EqualData"||t=="NotEqualData"||t=="LessData"||t=="LessEqualData"||t=="AndData"||t=="OrData"){
        auto* a=n->objects[0];auto* b=n->objects[1];
        if(!a||!b)return 0;
        if(t=="OrData")return value(a,depth+1)!=0||value(b,depth+1)!=0;
        if(t=="AndData")return value(a,depth+1)!=0&&value(b,depth+1)!=0;
        const float right=value(b,depth+1),left=value(a,depth+1);
        if(t=="EqualData")return left==right;
        if(t=="NotEqualData")return left!=right;
        if(t=="LessData")return left<right;
        return left<=right;
    }
    pending(*n,"numeric callback");
}
void StartupGraph::streamed(StartupObject& n){
    if(n.type=="PathNode")n.requestedPath=n.objects.at(0); // PathNode::onLoad
    if(n.type=="BfBinkNode"&&!n.moviePathInitialized&&n.objects.at(1)&&!activeModDirectory_.empty()){
        // The original node rewrites the shared filename Data at onStream,
        // even when its Play binding is currently false (0x5ec0c0..0x5ec168).
        auto* filename=n.objects[1];
        if(filename->type!="StringData")pending(*filename,"Bink movie string binding");
        filename->text="../../"+activeModDirectory_+filename->text.substr(0,127);
        n.moviePathInitialized=true;
    }
    if(n.type=="BfTransformNode"||n.type=="BfTransformNodeSize")updateTransform(n);
    if(n.type=="BfNewListBoxNode"&&n.objects.at(1)&&n.objects[1]==find("Profile/ProfileList"))profileListAttached_=true;
}
void StartupGraph::updateTransform(StartupObject& n){
    const bool size=n.type=="BfTransformNodeSize";
    const unsigned dynamicStart=size?2:0,fixedStart=size?0:2;
    for(unsigned i=0;i<2;++i){
        n.transform[fixedStart+i]=asFloat(n.words.at(i));
        auto* binding=n.objects.at(1+i);
        if(binding)n.transform[dynamicStart+i]=value(binding,0);
        else n.transform[dynamicStart+i]=size?20.f:0.f;
    }
}
void StartupGraph::set(StartupObject* n,float number){
    if(n->type=="BoolData"){n->words.at(0)=number==1;return;}
    if(n->type=="FloatData"){std::memcpy(&n->words.at(0),&number,4);return;}
    if(n->type=="IntData"&&number>=-2147483648.f&&number<2147483648.f){
        const double rounded=number<0?static_cast<double>(number)-0.5:static_cast<double>(number)+0.5;
        n->words.at(0)=static_cast<uint32_t>(static_cast<int32_t>(rounded));return;
    }
    pending(*n,"numeric setter");
}
void StartupGraph::action(StartupObject* n,unsigned depth){
    if(!n)return;
    checkDepth(depth);
    if(n->type=="ActionListAction"){
        for(auto* a:n->objects)action(a,depth+1);
    }else if(n->type=="SetPathAction"){
        auto* path=n->objects.at(0);
        auto* next=n->objects.at(1);
        if(!path)return;
        if(path->type!="PathNode")pending(*path,"path selection");
        if(next&&next->type!="NameNode")pending(*next,"named path selection");
        if(path->requestedPath==next)return;
        for(unsigned i=0;i<4;++i)
            if(asFloat(n->words.at(i))!=0)pending(*n,"timed path transition");
        if(n->words.at(4))pending(*n,"alternate path transition");
        path->requestedPath=next;
    }else if(n->type=="SetVariableAction"){
        if(n->objects[0]&&n->objects[1])set(n->objects[0],value(n->objects[1],depth+1));
    }else if(n->type=="CallFunctionAction"&&n->objects[0]&&n->objects[0]==find("Profile/InitProfile")){
        if(!profiles_||profiles_->rows.empty()||profiles_->selected>=profiles_->rows.size())pending(*n,"startup profile owner");
        // clearAll and setFocusIndex notify the attached listbox. Custom
        // layouts may invoke this function during a graph read.
        if(profileListAttached_)pending(*n,"profile list notification queue");
        auto name=originalValidPlayerName(profiles_->rows[profiles_->selected].nickname,{});
        if(name.empty())pending(*n,"localized default player name");
        profileRows_=profiles_->rows.size();profileSelection_=profiles_->selected;
        find("Options/General/PlayerName")->text=std::move(name);
        ++profileInitializations_;
    }else pending(*n,"action");
}
void StartupGraph::handleEventAction(StartupObject& n,unsigned type,unsigned depth){
    if(!n.objects[1])return;
    size_t criterion=2;
    if(n.type=="CullVariableActionNode"||n.type=="CullVariableAndEventActionNode"){
        if(n.objects[2]&&value(n.objects[2],depth+1)==0)return;
        ++criterion;
    }
    if(n.type=="CullEventActionNode"||n.type=="CullVariableAndEventActionNode"){
        auto* match=n.objects[criterion];
        if(!match)return;
        if(match->type.empty())pending(*match,"event match");
        if(match->words.at(0)!=0)return; // all four startup events have device zero
        if(match->type=="AnyKeyEvent")return; // accepts only input events 1 through 6
        if(match->type!="TypeEvent"&&match->type!="ButtonEvent"&&match->type!="ExtendedButtonEvent")pending(*match,"event match");
        if(match->words.at(1)!=type)return;
        if(match->words.size()>2&&match->words.at(2)!=0)return;
        if(match->words.size()>3&&match->words.at(3)!=0)return;
    }
    action(n.objects[1],depth+1);
}
void StartupGraph::event(StartupObject* n,unsigned eventType,unsigned depth,bool stopAtModes){
    if(!n)return;
    checkDepth(depth);
    const auto& t=n->type;
    // EventIterator sends the event to self, then iterates each child before Next.
    // CullNode's cached visibility starts at zero even when its data is true.
    if(t=="CullNode"&&!n->visibility)return;
    if(t=="ActionNode"||t=="CullVariableActionNode"||t=="CullEventActionNode"||t=="CullVariableAndEventActionNode"){
        handleEventAction(*n,eventType,depth);
    }else if(t=="PathNode"&&eventType==16){
        // onPostHide publishes a request made while this nested path was hidden.
        n->objects.at(0)=n->requestedPath;
    }else if(t=="BfEditNodeInt"){
        // onPostHide releases the edit lock only when the streamed Focus
        // flag (the byte at +0x6c) is set. Startup accepts no keyboard input.
        if(eventType==16&&n->words.at(2))pending(*n,"focused numeric edit release");
    }else if(t!="BfSliderNode"&&t!="BfFixedSliderNode"&&t!="TextNode"&&t!="BfTextNode"&&t!="ClipNode"&&t!="BfLocaleNode"&&t!="BfOccupiedVehicleNode"&&t!="BfBinkNode"&&t!="NameNode"&&t!="PathNode"&&t!="TransformNode"&&t!="TranslateNode"&&t!="SplitNode"&&t!="PictureNode"&&
             t!="EffectNode"&&t!="CullNode"&&t!="BfAddSubNextEffectNode"&&t!="BfAddSubEffectNode"&&
             t!="VariablePictureNode"&&t!="BfVariablePictureNode"&&t!="TimeoutActionNode"&&t!="BfEditNode"&&t!="BfButtonNode"&&t!="BfNavigationButtonNode"&&t!="BfNewListBoxNode"&&t!="BfTransformNode"&&t!="BfTransformNodeSize"){
        pending(*n,"event "+std::to_string(eventType));
    }
    // ToModeIterator still delivers the event to a nested mode owner but
    // skips its descendants. EventIterator traverses through all mode owners.
    if(stopAtModes&&depth&&(t=="TransformNode"||t=="BfTransformNode"||t=="BfTransformNodeSize"||t=="PathNode"))return;
    if(t=="BfTransformNode"||t=="BfTransformNodeSize")event(n->objects[3],eventType,depth+1,stopAtModes);
    if(t=="SplitNode"||t=="TransformNode"||t=="BfSliderNode"||t=="BfFixedSliderNode")event(n->objects[1],eventType,depth+1,stopAtModes);
    if(t=="TranslateNode"){
        if(n->objects[1])(void)value(n->objects[1],depth+1);
        if(n->objects[2])(void)value(n->objects[2],depth+1);
    }
    event(n->objects[0],eventType,depth+1,stopAtModes);
}
void StartupGraph::focus(StartupObject& owner,StartupObject* first,bool over){
    if(over==owner.focused)return;
    // With cleared game inputs, no focus lock, enabled mode and stationary
    // pointer, Mode::update sends focus first, then mouse enter/leave.
    owner.focused=over;
    event(first,over?7:8,0,true);
    event(first,over?9:10,0,true);
}
bool StartupGraph::update(StartupObject* n,const OriginalMenuHandleConsumer& consume,unsigned depth,Rectangle area,bool over){
    if(!n)return true;
    checkDepth(depth);
    const auto& t=n->type;
    if(t=="PathNode"){
        // In the zero-duration branch the current pointer changes before the
        // old branch's hide callbacks. Requests made inside those callbacks
        // remain pending until this path's next update.
        auto* previous=n->objects.at(0);
        if(previous!=n->requestedPath){
            n->objects[0]=n->requestedPath;
            for(unsigned type:{18u,15u,16u})event(previous,type,depth+1);
            for(unsigned type:{17u,13u,14u})event(n->objects[0],type,depth+1);
        }
        focus(*n,n,over);
    }else if(t=="BfBinkNode"){
        auto* play=n->objects.at(3);
        if(play){
            const bool playing=value(play,depth+1)!=0;
            if(auto* selected=n->objects.at(playing?1:2)){
                if(selected->type!="StringData")pending(*selected,"Bink picture string binding");
                if(playing&&activeModDirectory_.empty())pending(*n,"active mod directory for Bink movie");
                // Data::stringCopy copies at most 127 bytes. Memory::stringCompare
                // is strcmp: changing only case still requests a new handle.
                const auto name=selected->text.substr(0,127);
                if(name!=n->previousMoviePicture){
                    if(playing&&name.size()>123)pending(*n,"Bink name exceeding its original suffix buffer");
                    const auto handle=playing?name+".tga":name;
                    if(!consume({OriginalMenuStreamResource143::Kind::Picture,handle,n->stream}))return false;
                    n->previousMoviePicture=name;
                }
            }
        }
    }else if(t=="TransformNode"||t=="BfTransformNode"||t=="BfTransformNodeSize"){
        const bool fixed=t=="TransformNode";
        const auto coords=fixed?std::array<float,4>{asFloat(n->words[0]),asFloat(n->words[1]),asFloat(n->words[2]),asFloat(n->words[3])}:n->transform;
        Rectangle child{area.x+coords[0],area.y+coords[1],coords[2],coords[3]};
        const bool inside=over&&child.x<=0&&child.y<=0&&0<=child.x+child.w&&0<=child.y+child.h;
        auto* branch=n->objects[fixed?1:3];
        focus(*n,branch,inside);
        if(!update(branch,consume,depth+1,child,inside))return false;
        if(!fixed)updateTransform(*n); // iterateUpdate visits child before inherited Node::iterateUpdate
    }else if(t=="TranslateNode"){
        const float dx=n->objects[1]?value(n->objects[1],depth+1):0;
        const float dy=n->objects[2]?value(n->objects[2],depth+1):0;
        // TranslateNode tests its parent's rectangle before shifting Next.
        over=over&&area.x<=0&&area.y<=0&&0<=area.x+area.w&&0<=area.y+area.h;
        area.x+=dx;area.y+=dy;
        focus(*n,n->objects[0],over);
    }else if(t=="SplitNode"){
        if(!update(n->objects[1],consume,depth+1,area,over))return false;
    }else if(t=="ActionNode"||t=="CullVariableActionNode"||t=="CullEventActionNode"||t=="CullVariableAndEventActionNode"){
        handleEventAction(*n,22,depth);
    }else if(t=="TimeoutActionNode"){
        // Startup System::load calls update(0). The constructor clears the
        // elapsed clock, and onEvent is empty. Only an elapsed timeout fires.
        if(0.f>=asFloat(n->words.at(0)))action(n->objects.at(1),depth+1);
    }else if(t=="EffectNode"){
        const auto* effect=n->objects[1];
        if(effect&&effect->type!="ColorEffect"&&effect->type!="VariableColorEffect"&&
           effect->type!="BfMultiplyColorEffect2")pending(*effect,"effect update");
    }else if(t=="BfAddSubNextEffectNode"||t=="BfAddSubEffectNode"){
        const bool hasAction=t=="BfAddSubNextEffectNode";
        const size_t goIndex=hasAction?9:8;
        for(size_t i=1;i<=goIndex;++i){
            if(hasAction&&i==8)continue; // optional completion action
            if(!n->objects[i])return false;
        }
        const auto go=value(n->objects[goIndex],depth+1);
        (void)value(n->objects[7],depth+1);
        if(go==0){
            set(n->objects[goIndex],0);
            animations_.erase(n);
        }else{
            // Constructor and the idle branch mark the next activation as
            // fresh. This replay advances only System::load's zero-time frames.
            auto it=animations_.find(n);
            if(it==animations_.end()){
                const float current=value(n->objects[1],depth+1);
                const float change=value(n->objects[2],depth+1)-current;
                const float first=change*value(n->objects[4],depth+1);
                const float last=change-first;
                const float firstRate=first/value(n->objects[3],depth+1);
                const float lastRate=last/value(n->objects[5],depth+1);
                it=animations_.emplace(n,Animation{value(n->objects[6],depth+1),firstRate,lastRate}).first;
            }
            const auto& animation=it->second;
            if(animation.delay<=0.01){
                const float firstTime=value(n->objects[3],depth+1);
                if(firstTime<=0&&value(n->objects[5],depth+1)+firstTime<=0){
                    set(n->objects[1],value(n->objects[2],depth+1));
                    set(n->objects[goIndex],0);
                    if(hasAction)action(n->objects[8],depth+1);
                }else{
                    const float rate=firstTime>0?animation.firstRate:animation.lastRate;
                    if(!std::isfinite(rate))pending(*n,"nonfinite animation step");
                    set(n->objects[1],value(n->objects[1],depth+1)+0.f*rate);
                }
            }
        }
    }else if(t=="VariablePictureNode"||t=="BfVariablePictureNode"){
        const bool gated=t=="BfVariablePictureNode";
        if(gated&&!n->objects[2])return false;
        if(!gated||value(n->objects[2],depth+1)>0){
            if(gated)set(n->objects[2],0);
            std::string name;
            for(size_t i=1;i<(gated?2:n->objects.size());++i){
                const auto* part=n->objects[i];
                if(!part)continue;
                if(part->type!="StringData")pending(*part,"picture string conversion");
                appendMenuPicturePart(name,part->text);
            }
            if(!consume({OriginalMenuStreamResource143::Kind::Picture,name,n->stream}))pending(*n,"picture handle "+name);
        }
    }else if(t=="CullNode"){
        if(!n->objects[0])return true;
        const bool show=!n->objects[1]||value(n->objects[1],depth+1)!=0;
        if(asFloat(n->words.at(show?0:1))==0)n->visibility=show?1.f:0.f;
        if(!n->visibility)return true;
    }else if(t=="BfSliderNode"||t=="BfFixedSliderNode"){
        // The child thumb receives its previous rectangle before onUpdate
        // realigns the offset with the current data value (0x6031e8, 0x603a68).
        const float low=asFloat(n->words.at(0)),high=asFloat(n->words.at(1));
        if(low==high)pending(*n,"slider with zero value range");
        const float width=asFloat(n->words.at(2))*(area.w/std::abs(high-low));
        const Rectangle thumb{area.x+n->sliderOffset,area.y,width,area.h};
        const bool inside=over&&thumb.x<=0&&thumb.y<=0&&0<=thumb.x+thumb.w&&0<=thumb.y+thumb.h;
        focus(*n,n->objects.at(1),inside);
        if(!update(n->objects[1],consume,depth+1,thumb,inside))return false;
        if(auto* data=n->objects.at(2)){
            const float current=value(data,depth+1);
            n->sliderOffset=((area.w-width)/(high-low))*(current-low);
            // 0x60363c..0x603678 caps at the upper limit, then at the lower limit.
            set(data,std::max(low,std::min(high,current)));
        }
    }else if(t=="BfNewListBoxNode"){
        auto* data=n->objects.at(1);
        if(data&&data!=find("Profile/ProfileList")&&data!=skirmishList_)pending(*data,"list state");
        // The startup frame has no mouse press, release, scroll, drag or
        // resize. The registered list selects row zero in its constructor.
        // If initialized by the profile callback, it retains the chosen row.
        if(data&&profileRows_&&profileSelection_>=profileRows_)pending(*data,"list selection");
    }else if(t=="BfNavigationButtonNode"){
        const float id=float(static_cast<int32_t>(n->words.at(1)));
        const bool inside=area.x<0&&0<area.x+asFloat(n->words.at(2))&&area.y<0&&0<area.y+asFloat(n->words.at(3));
        auto* overId=n->objects.at(2);auto* selected=n->objects.at(3);auto* active=n->objects.at(4);
        if(active)set(active,inside?1.f:0.f);
        if(overId){
            if(inside)set(overId,id);
            else if(n->buttonOver&&value(overId,depth+1)==id)set(overId,0);
        }
        n->buttonOver=inside;
        if(overId&&active){
            const bool matches=value(overId,depth+1)==id;
            if(matches&&n->words.at(0))n->buttonOver=false;
        }
        if(selected)(void)value(selected,depth+1); // chooses among three retained picture handles
    }else if(t=="BfButtonNode"){
        // The button selects an already-acquired handle using strict edges.
        n->buttonOver=area.x<0&&0<area.x+asFloat(n->words.at(0))&&
                      area.y<0&&0<area.y+asFloat(n->words.at(1));
    }else if(t=="BfEditNodeInt"){
        auto* input=n->objects.at(1);
        auto* output=n->objects.at(2);
        if(input&&output){
            if(output->type!="StringData")pending(*output,"numeric edit text binding");
            const float current=value(input,depth+1);
            const auto cached=editValues_.find(n);
            const bool initial=cached==editValues_.end();
            if(initial||(!n->words.at(2)&&cached->second!=current)){
                if(!(current>=-2147483648.f&&current<2147483648.f))pending(*n,"numeric edit integer conversion");
                output->text=std::to_string(static_cast<int32_t>(current));
            }
            if(!n->words.at(2)){
                editValues_[n]=current;
                const int low=static_cast<int32_t>(n->words.at(0)),high=static_cast<int32_t>(n->words.at(1));
                if(low!=-1||high!=-1){
                    set(input,std::max(float(low),std::min(float(high),current)));
                    if(high!=-1&&value(output,depth+1)>float(high))output->text=std::to_string(high);
                }
            }else if(initial)editValues_[n]=0;
        }
    }else if(t=="BfEditNode"){
        // Constructor clears the queued button/key operation at +0x34. The
        // startup show/focus/pointer events use its inherited no-op slots.
        // At delta zero the caret clock stays at its constructor value and
        // onUpdate reaches Next without consulting the bound string.
    }else if(t=="BfLocaleNode"){
        // Locale's Valid setter is eligible only after more than nine matching
        // updates. We count all visits as an upper bound before a setter is possible.
        if(n->objects[1]&&++n->localeVisits>9)pending(*n,"locale revision check");
    }else if(t!="NameNode"&&t!="PictureNode"&&t!="PathNode"&&t!="TextNode"&&t!="BfTextNode"&&
             t!="BfOccupiedVehicleNode"&&t!="ClipNode"){
        pending(*n,"zero-time update");
    }
    return update(n->objects[0],consume,depth+1,area,over);
}
void StartupGraph::returnToSkirmish(const std::optional<std::string>& thumbnail,const std::map<std::string,int>& settings,
        const OriginalMenuHandleConsumer& consume,OriginalMenuStreamResult143& result){
    auto binding=[&](const std::string& name){
        auto* object=find(name);
        if(!object)throw std::runtime_error("Missing registered Skirmish menu data "+name);
        return object;
    };
    set(binding("InitEffect"),2);
    set(binding("FocusEffect/Init/ShowBackground"),1);
    set(binding("Navigate"),0);
    for(const auto& [name,original]:settings)set(binding(name),float(original));
    if(const auto it=settings.find("Skirmish/SkirmishDifficultyLevel");it!=settings.end())
        set(binding("Skirmish/SkirmishCustom"),it->second==1);
    skirmishList_=binding("Skirmish/SkirmishLevelsList");
    if(skirmishList_->type!="BfListBoxData")pending(*skirmishList_,"Skirmish row owner");
    if(thumbnail){
        auto* data=binding("Skirmish/SkirmishMap");
        if(data->type!="StringData")pending(*data,"Skirmish thumbnail binding");
        data->text=*thumbnail;
    }
    // clearAll enqueues scroll state 8 for the attached widget. At startup
    // scroll and selection are both zero. setFocusIndex(0) does not enqueue
    // state 7. State 8 dirties the scrollbar for paint without invoking the
    // selection action (0x5fa7a4, 0x5fa74c, BfNewListBoxNode::onUpdate).
    if(!active_)throw std::runtime_error("Returning to Skirmish requires the retained Battlefield menu root");
    finishLoad(active_,consume,result);
}
void StartupGraph::finishLoad(StartupObject* root,const OriginalMenuHandleConsumer& consume,OriginalMenuStreamResult143& result){
    if(!active_){
        active_=root;
        for(unsigned type:{17u,13u,14u}){
            event(active_,type,0);++result.rootEvents;
        }
    }
    // System::load calls update(0), always on the first root.
    // BfMenu::load continues the precaches even if the node returned false.
    const auto updated=update(active_,consume,0,{-400,-300,800,600},true);
    result.profileInitializations=profileInitializations_;
    if(updated){
        // Ref2System::init cleared all four devices and their repeat state.
        // The admitted graph callbacks above never enqueue an input message.
        // processMessages returns true for an empty head. Pointer::onUpdate
        // copies the centered position and has no graphical child until paint.
        // The inherited System::onPostUpdate succeeds.
        ++result.rootUpdates;
    }
}
}
