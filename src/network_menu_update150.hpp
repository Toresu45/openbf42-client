// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_menu_resources143.hpp"
#include <deque>

namespace bf::net::menu {
struct StartupObject {
    std::string type,name,stream;
    size_t offset=0;
    std::vector<StartupObject*> objects;
    std::vector<uint32_t> words;
    std::string text,previousMoviePicture;
    std::array<float,4> transform{0,0,0,0};
    StartupObject* requestedPath=nullptr;
    float visibility=0,sliderOffset=0;
    unsigned localeVisits=0;
    bool focused=false,buttonOver=false,moviePathInitialized=false;
};

// The original keeps a single working root when loading additional named graphs.
class StartupGraph {
    std::deque<StartupObject> nodes_;
    std::map<std::string,StartupObject*> named_;
    StartupObject* active_=nullptr;
    std::string activeModDirectory_;
    struct Animation {float delay,firstRate,lastRate;};
    std::map<StartupObject*,Animation> animations_;
    std::map<StartupObject*,float> editValues_;
    const FrontProfiles* profiles_=nullptr;
    size_t profileRows_=0,profileSelection_=0;
    unsigned profileInitializations_=0;
    bool profileListAttached_=false;
    StartupObject* skirmishList_=nullptr;
    void handleEventAction(StartupObject&,unsigned,unsigned);
    void event(StartupObject*,unsigned,unsigned,bool stopAtModes=false);
    void action(StartupObject*,unsigned);
    float value(StartupObject*,unsigned);
    void set(StartupObject*,float);
    void updateTransform(StartupObject&);
    struct Rectangle {float x,y,w,h;};
    void focus(StartupObject&,StartupObject*,bool);
    bool update(StartupObject*,const OriginalMenuHandleConsumer&,unsigned,Rectangle,bool);
public:
    explicit StartupGraph(std::string activeModDirectory={}):activeModDirectory_(std::move(activeModDirectory)){}
    StartupObject* add(const std::string& type,const std::string& name,const std::string& stream,size_t at);
    StartupObject* find(const std::string& name) const;
    void streamed(StartupObject&);
    void bindOriginalMenuData(std::set<std::string>&,const FrontProfiles*);
    void returnToSkirmish(const std::optional<std::string>& thumbnail,const std::map<std::string,int>& settings,
        const OriginalMenuHandleConsumer&,OriginalMenuStreamResult143&);
    void finishLoad(StartupObject*,const OriginalMenuHandleConsumer&,OriginalMenuStreamResult143&);
};
}
