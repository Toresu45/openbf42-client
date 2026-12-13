// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_free_camera_owner.hpp"
#include "free_camera_networkable.hpp"
#include "networkable_info.hpp"
#include "player_control_transition.hpp"
#include "player_network_registration.hpp"
#include "portal_mesh.hpp"
#include "vfs.hpp"
#include <set>
#include <strings.h>
namespace bf {
inline std::vector<AiStartupDiagnostic> loadHostedCameraNetworkInfo(Vfs& assets,NetworkableInfoManager& info){
    const std::string file="objects/move_files/freecamera/network.con";
    std::string working;
    auto previous=std::move(info.workingFile);
    info.workingFile=[&]{return working;};
    struct RestoreWorkingFile {
        NetworkableInfoManager& info;
        std::function<std::string()>& previous;
        ~RestoreWorkingFile(){info.workingFile=std::move(previous);}
    } restore{info,previous};
    std::set<std::pair<std::string,size_t>> legacy;
    AiStartupConsole console([&](const std::string& p)->std::optional<std::string>{
        return assets.contains(p)?std::optional<std::string>(assets.text(p)):std::nullopt;},
        [&](const AiStartupCommand& c){
            working=c.source.file;
            auto result=info.dispatch(c);
            if(result.status==AiStartupCommandStatus::Unsupported&&
                    (!strcasecmp(c.name.c_str(),"NetworkableInfo.setIsControlledBy")||
                     !strcasecmp(c.name.c_str(),"NetworkableInfo.setHasOrientation")))
                legacy.emplace(working,c.source.line);
            return result;
        });
    console.relativePaths=true;
    demand(console.run({file}),"Could not load authored FreeCamera network script");
    for(const auto& diagnostic:console.diagnostics){
        if(!legacy.count({diagnostic.source.file,diagnostic.source.line}))
            throw std::runtime_error(diagnostic.source.file+" line "+std::to_string(diagnostic.source.line)+" "+diagnostic.message);
    }
    return console.diagnostics;
}
// Shared owners, with explicit Game/global-setting checkpoints. This
// supplies neither the full global startup order nor transport success stubs.
struct HostedFreeCameraWorld {
    ObjectTemplateRegistry& templates;FreeCameraNetworkMemory& memory;
    NetworkableInfoManager* currentInfo;
    uint8_t enableFreeCamera=1;
    ObjectIdentityRegistry localIdentities;
    ObjectIdentityRegistry& identities;ObjectGameContext game;
    CollisionTraversalContext traversal;PortalManager portals;PortalMeshBindings meshes;
    ObjectConstructionSoundSettings sounds;
    std::vector<std::unique_ptr<ObjectFreeCameraOwner>> cameras;
    std::map<ObjectNode*,PlayerControlBinding> pcos;
    std::vector<int> messages;
    ObjectNode* activeObject=nullptr;
    ObjectWorldRegistry world;
    ObjectResponseRegistry responses;
    ObjectFreeCameraOwner& owner(ObjectNode& object){
        for(auto& camera:cameras)if(camera->allocatedObject()==&object)return *camera;
        throw std::runtime_error("FreeCamera world queried an object it does not own");
    }
    explicit HostedFreeCameraWorld(ObjectTemplateRegistry& t,FreeCameraNetworkMemory& m,NetworkableInfoManager& i,simd::float2 bounds={2048,2048},ObjectIdentityRegistry* shared=nullptr)
        :templates(t),memory(m),currentInfo(&i),identities(shared?*shared:localIdentities),world(identities,
            originalObjectWorldGridParameters(simd::float2{0,0},bounds),
            {[](const std::string& a,const std::string& b){return strcasecmp(a.c_str(),b.c_str())==0;},{}}),
        responses([this](ObjectNode& o)->ObjectResponseRegistration*{
            auto& c=owner(o);demand(c.response(o),"Response registry queried an absent actual camera component");
            return &c.response(o)->registration;
        }){game.setIsAiLevel(true);sounds.setReload(1);}
    ObjectFreeCameraServices services(){
        ObjectFreeCameraServices s;s.identities=&identities;s.world=&world;s.responses=&responses;s.game=&game;
        s.aiMainPresent=[]{return true;};s.sound.disabled=[this]{return bool(sounds.disabled());};
        s.sound.reload=[this]{return bool(sounds.reload());};s.sound.setupHasMenu=[]{return true;};
        s.portals=&meshes;s.portalManager=&portals;s.traversal=&traversal;
        s.network=ObjectFreeCameraNetworkServices{[this]{return currentInfo;},
            [](uint32_t cid)->std::optional<ObjectNetworkableClassInfo>{
                demand(cid==FreeCameraNetworkable::classId,"Unexpected network class lookup");
                return ObjectNetworkableClassInfo{cid,0x80c55c};},&memory,[this]{return enableFreeCamera;}};
        return s;
    }
    ObjectFreeCameraOwner& allocate(std::shared_ptr<const ObjectTemplateDeclaration> definition,
        ObjectFreeCameraServices s){
        cameras.push_back(std::make_unique<ObjectFreeCameraOwner>(std::move(definition),std::move(s)));
        return *cameras.back();
    }
    ObjectFreeCameraOwner& allocate(const std::string& name){return allocate(templates.find(name),services());}
    ObjectNetworkRegistrationServices networkServices(){
        ObjectNetworkRegistrationServices s;
        s.templateId=[this](ObjectNode& o){return owner(o).definition().id();};
        s.templateIdentity=[this](ObjectNode& o){return &owner(o).definition();};
        s.templateClass=[this](ObjectNode& o){return owner(o).definition().templateClass;};
        s.queryObject=[this](ObjectNode& o){return &owner(o).object();};
        s.child=[this](ObjectNode& o){return o.child(traversal);};
        s.queryPco=[this](ObjectNode& o)->std::optional<ObjectNetworkPco>{
            auto* camera=&owner(o);return ObjectNetworkPco{&camera->object(),[camera]{return camera->pcoId();}};};
        s.component=[this](ObjectNode& o){return owner(o).networkable();};return s;
    }
    PlayerControlServices controls(){
        PlayerControlServices s;s.queryObject=[this](ObjectNode& o){return &owner(o).object();};
        s.queryControl=[this](ObjectNode& o)->PlayerControlBinding*{
            auto* camera=&owner(o);const auto found=pcos.find(&o);if(found!=pcos.end())return &found->second;
            auto& pco=pcos[&o];
            pco.enter=[this,camera](PlayerConstruction* p,bool value){camera->enter(p,value,
                [this](PlayerConstruction& p,ObjectNode* o,int input){PlayerControlTransitions::setVehicle(p,o,input,controls());});};
            pco.cameras=[camera]() ->const std::list<ObjectNode*>& {return camera->cameras();};return &pco;
        };
        s.handleMessage=[this](ObjectNode& o,int m,PlayerConstruction& p){messages.push_back(m);owner(o).handleMessage(m,&p);};
        s.networkObject=[this](ObjectNode& o)->std::optional<PlayerNetworkObjectBinding>{
            auto* component=owner(o).networkable();if(!component)return std::nullopt;
            return PlayerNetworkObjectBinding{&component->ownerPlayerId()};};
        s.child=[this](ObjectNode& o){return o.child(traversal);};
        s.templateClass=[this](ObjectNode& o){return owner(o).definition().templateClass;};return s;
    }
};
}
