// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_network_registration.hpp"
#include "projectile_networkable143.hpp"
#include "free_camera_networkable.hpp"
#include "simple_object_networkable.hpp"
#include "soldier_networkable151.hpp"
#include "player_control_networkable.hpp"
#include "vehicle_part_networkable150.hpp"
#include "object_rotational149.hpp"
#include "networkable_info.hpp"
#include "remote_world_managers133.hpp"
#include <algorithm>
namespace bf {
PlayerConstruction* NetworkableReference::player()const{
    const auto* value=std::get_if<PlayerConstruction*>(&value_);return value?*value:nullptr;
}
FreeCameraNetworkable* NetworkableReference::camera()const{
    const auto* value=std::get_if<FreeCameraNetworkable*>(&value_);return value?*value:nullptr;
}
RemoteManagerNetworkable* NetworkableReference::manager()const{
    const auto* value=std::get_if<RemoteManagerNetworkable*>(&value_);return value?*value:nullptr;
}
SimpleObjectNetworkable* NetworkableReference::simpleObject()const{
    const auto* value=std::get_if<SimpleObjectNetworkable*>(&value_);return value?*value:nullptr;
}
VehiclePartNetworkable150* NetworkableReference::vehiclePart()const{
    const auto* value=std::get_if<VehiclePartNetworkable150*>(&value_);return value?*value:nullptr;
}
ProjectileNetworkable143* NetworkableReference::projectile()const{
    const auto* value=std::get_if<ProjectileNetworkable143*>(&value_);return value?*value:nullptr;
}
SoldierNetworkable151* NetworkableReference::soldier()const{
    const auto* value=std::get_if<SoldierNetworkable151*>(&value_);return value?*value:nullptr;
}
PlayerControlNetworkable* NetworkableReference::position()const{
    const auto* value=std::get_if<PlayerControlNetworkable*>(&value_);return value?*value:nullptr;
}
const NetworkableInfo* NetworkableReference::info()const{
    if(auto* p=projectile())return p->info();
    if(auto* s=soldier())return s->info();
    if(auto* c=camera())return c->info();
    if(auto* s=simpleObject())return s->info();
    if(auto* pco=position())return pco->info();
    if(auto* e=vehiclePart())return e->info();
    return nullptr;
}
uint16_t NetworkableReference::networkId()const{
    return std::visit([](auto* component)->uint16_t{
        if constexpr(std::is_same_v<decltype(component),PlayerConstruction*>)return component->networkState().networkId;
        else return component->networkId();
    },value_);
}
void NetworkableReference::publishNetworkId(uint16_t id)const{
    std::visit([id](auto* component){component->publishNetworkId(id);},value_);
}
uint32_t NetworkableReference::minimumBits()const{
    return std::visit([](auto* component){return component->minimumNetworkBitSize();},value_);
}
float NetworkableReference::priority()const{
    return std::visit([](auto* component)->float{
        if constexpr(std::is_same_v<decltype(component),PlayerConstruction*>)return component->networkState().priority;
        else return component->priority();
    },value_);
}
ObjectNode* NetworkableReference::associatedObject()const{
    if(auto* p=projectile())return p->state().objectInterfacePublished?p->object():nullptr;
    if(auto* s=soldier())return s->state().objectInterfacePublished?s->object():nullptr;
    if(auto* p=player()){
        demand(p->networkState().field20==0,"Player network association has no actual native INetworkableObject owner");return nullptr;
    }
    if(auto* c=camera())return c->state().objectInterfacePublished?c->object():nullptr;
    if(auto* s=simpleObject())return s->state().objectInterfacePublished?s->object():nullptr;
    if(auto* pco=position())return pco->state().objectInterfacePublished?pco->object():nullptr;
    if(auto* e=vehiclePart())return e->state().objectInterfacePublished?e->object():nullptr;
    demand(!manager()->supportsInterface(0x57f7b4d2),"Standalone manager unexpectedly exposes an object interface");return nullptr;
}
const NetworkableReference& PlayerNetworkDescriptor::rootNetworkable()const{
    demand(!properties_.empty()&&!properties_.front().empty(),
        "NetworkableDescriptor root property has no actual INetworkable owner");return properties_.front().front();
}
PlayerConstruction& PlayerNetworkDescriptor::root()const{
    auto* player=rootNetworkable().player();demand(player,"Object descriptor root is not a BFPlayer");return *player;
}
void PlayerNetworkServerClients::attachExisting(int32_t id,const PlayerNetworkClientView& view){
    demand(view.source,"Server client association requires its actual existing ClientConnection identity");
    const auto key=uint8_t(id);
    demand(!clients_.count(key),"Native server-client association cannot replace an existing actual connection");
    clients_.emplace(key,view);
}
void PlayerNetworkServerClients::addStaticGhost(PlayerNetworkDescriptor& descriptor){
    (void)descriptor;
    for(const auto& entry:clients_){
        const auto& client=entry.second;
        demand(bool(client.activeFlag),"GameServer static publication requires actual ClientConnection active byte");
        if(!client.activeFlag())continue;
        // 3e9fcc: next original phase loads this active client's GhostManager,
        // then calls ghostObject with fixed priority and final argument zero.
        // Static publication does not query its player, Camera or visibility.
        demand(false,"Active server client static publication requires its actual GhostManager path");
    }
}
void PlayerNetworkServerClients::addScopableGhost(PlayerNetworkDescriptor& descriptor){
    (void)descriptor;
    for(const auto& entry:clients_){
        const auto& client=entry.second;
        demand(bool(client.activeFlag),"Scopable publication requires actual ClientConnection active byte");
        if(!client.activeFlag())continue;
        demand(false,"Active client scopable publication requires actual player/Camera/visibility/GhostManager owners");
    }
}
void PlayerNetworkServerClients::publishCreatedObject(bool onlyActive){
    for(const auto& entry:clients_){
        if(onlyActive){
            demand(bool(entry.second.activeFlag),"Object creation requires actual ClientConnection active byte");
            if(!entry.second.activeFlag())continue;
        }
        demand(false,"Actual object-creation recipient requires ClientConnection sendCreateObject transport");
    }
}
void PlayerNetworkServerClients::publishCreatedPlayer(PlayerConstruction& player){
    (void)player;
    for(const auto& entry:clients_){
        demand(bool(entry.second.activeFlag),"Player creation requires actual ClientConnection active byte");
        if(!entry.second.activeFlag())continue;
        demand(false,"Active player-creation recipient requires GameEventManager createPlayer transport");
    }
}
void PlayerNetworkServerClients::publishVehicleEntry(uint8_t playerId,uint16_t objectNetworkId){
    for(const auto& entry:clients_){
        demand(bool(entry.second.activeFlag),"Vehicle-entry event requires the actual client active byte");
        if(entry.second.activeFlag())throw std::runtime_error("Active remote client requires enter-vehicle event transport: player "+
            std::to_string(playerId)+", network object "+std::to_string(objectNetworkId));
    }
}
void PlayerNetworkServerClients::publishVehicleExit(uint8_t playerId,bool deadExit){
    for(const auto& entry:clients_){
        demand(bool(entry.second.activeFlag),"Vehicle-exit event requires the actual client active byte");
        if(entry.second.activeFlag())throw std::runtime_error("Active remote client requires exit-vehicle event transport: player "+
            std::to_string(playerId)+", dead exit "+std::to_string(deadExit));
    }
}
void PlayerNetworkServerClients::publishPlayerReSpawn(uint8_t playerId){
    for(const auto& entry:clients_){
        demand(bool(entry.second.activeFlag),"Player reSpawn requires the actual client active byte");
        if(entry.second.activeFlag())throw std::runtime_error("Active remote client requires reSpawn event 7 transport: player "+std::to_string(playerId));
    }
}
int32_t PlayerNetworkRegistration::regressNetworkableIds(){
    const int32_t highest=descriptors_.empty()?-1:int32_t(descriptors_.rbegin()->first);
    nextId_=uint16_t(std::max(int32_t(0x200),highest+1));
    return highest;
}
uint16_t PlayerNetworkRegistration::assignId(uint16_t requested){
    if(!requested){const auto result=nextId_;nextId_=uint16_t(uint32_t(nextId_)+1);return result;}
    if(descriptors_.count(requested)){
        diagnostics_.push_back({PlayerNetworkDiagnostic::duplicateRequestedId,requested});return 0;
    }
    if(nextId_<=requested)nextId_=uint16_t(uint32_t(requested)+1);
    return requested;
}
uint16_t PlayerNetworkRegistration::addPlayerNetworkable(PlayerConstruction& player,const PlayerNetworkGameBinding& game){
    // Actual BFPlayer queryInterface, before reading its assigned player ID.
    if(!player.supportsInterface(0x58165ffe))return 0;
    return addNetworkable(player,originalPlayerNetworkableId(player.identity().id()),game);
}
uint16_t PlayerNetworkRegistration::addNetworkable(PlayerConstruction& player,uint16_t requested,const PlayerNetworkGameBinding& game){
    demand(!player.supportsInterface(0x57f7b4d2),"Object-bearing INetworkable registration needs actual object analysis");
    auto created=std::make_unique<PlayerNetworkDescriptor>();
    // Original makes a one-element temporary vector, then copies that vector
    // into one UniqueNetProperty. No player reference-count increment occurs.
    const std::vector<NetworkableReference> property{NetworkableReference(player)};
    created->properties_.push_back(property);
    auto& descriptor=*created;owned_.push_back(std::move(created));
    const auto id=assignId(requested);
    if(!id)diagnostics_.push_back({PlayerNetworkDiagnostic::zeroAssignedId,0});
    addDescriptor(descriptor,id,game);
    descriptor.owned_=true; // Only after complete addDescriptor returns.
    return player.networkState().networkId;
}
uint16_t PlayerNetworkRegistration::addNetworkable(RemoteManagerNetworkable& manager,uint16_t requested,const PlayerNetworkGameBinding& game){
    demand(manager.supportsInterface(0x58165ffe)&&!manager.supportsInterface(0x57f7b4d2),
        "Manager registration requires its actual standalone INetworkable interface");
    auto created=std::make_unique<PlayerNetworkDescriptor>();created->properties_.push_back({NetworkableReference(manager)});
    auto& descriptor=*created;owned_.push_back(std::move(created));const auto id=assignId(requested);
    if(!id)diagnostics_.push_back({PlayerNetworkDiagnostic::zeroAssignedId,0});
    addDescriptor(descriptor,id,game);descriptor.owned_=true;return manager.networkId();
}
namespace {
ObjectNode* networkQuery(ObjectNode& object,const ObjectNetworkRegistrationServices& services){
    demand(bool(services.queryObject),"Network object analysis requires actual IObject query");return services.queryObject(object);
}
std::optional<NetworkableReference> networkComponent(ObjectNode& object,const ObjectNetworkRegistrationServices& services){
    demand(services.component||services.simpleComponent||services.positionComponent||services.vehiclePartComponent||services.soldierComponent||services.projectileComponent,"Network object analysis requires actual raw component binding");
    auto* projectile=services.projectileComponent?services.projectileComponent(object):nullptr;
    auto* soldier=services.soldierComponent?services.soldierComponent(object):nullptr;
    auto* camera=services.component?services.component(object):nullptr;
    auto* simple=services.simpleComponent?services.simpleComponent(object):nullptr;
    auto* position=services.positionComponent?services.positionComponent(object):nullptr;
    auto* part=services.vehiclePartComponent?services.vehiclePartComponent(object):nullptr;
    demand(unsigned(camera!=nullptr)+unsigned(simple!=nullptr)+unsigned(position!=nullptr)+unsigned(part!=nullptr)+unsigned(soldier!=nullptr)+unsigned(projectile!=nullptr)<=1,
        "A raw network component cannot expose multiple native owners");
    if(camera)return NetworkableReference(*camera);
    if(simple)return NetworkableReference(*simple);
    if(position)return NetworkableReference(*position);
    if(part)return NetworkableReference(*part);
    if(soldier)return NetworkableReference(*soldier);
    if(projectile)return NetworkableReference(*projectile);
    return std::nullopt;
}
uint32_t networkTemplateId(ObjectNode& object,const ObjectNetworkRegistrationServices& services){
    demand(bool(services.templateId),"Network object analysis requires actual template ID");return services.templateId(object);
}
struct NetworkObjectInfo {uint32_t kind;ObjectNode* object;};
using NetworkPcos=std::vector<std::optional<ObjectNetworkPco>>;
void collectPcos(ObjectNode& object,NetworkPcos& result,const ObjectNetworkRegistrationServices& services,unsigned depth=0){
    demand(depth<4096&&bool(services.queryPco),"Network PCO traversal requires actual query and acyclic hierarchy");
    if(services.queryPco(object))result.push_back(services.queryPco(object)); // Original queries twice.
    demand(bool(services.child),"Network PCO traversal requires actual child selector");
    auto* child=services.child(object);if(child)child=networkQuery(*child,services);
    unsigned siblings=0;
    while(child){
        demand(++siblings<4096,"Native guard: cyclic network PCO siblings");
        collectPcos(*child,result,services,depth+1);
        child=child->sibling;if(child)child=networkQuery(*child,services);
    }
}
void collectNetworkObjects(ObjectNode& object,std::vector<NetworkObjectInfo>& result,const ObjectNetworkRegistrationServices& services,unsigned depth=0){
    demand(depth<4096,"Native guard: cyclic network property hierarchy");
    if(networkComponent(object,services)){
        demand(bool(services.templateClass),"Network property analysis requires actual template class");
        result.push_back({services.templateClass(object),&object});
    }
    demand(bool(services.child),"Network property analysis requires actual child selector");
    auto* child=services.child(object);if(child)child=networkQuery(*child,services);
    unsigned siblings=0;
    while(child){
        demand(++siblings<4096&&bool(services.queryPco),"Network property traversal requires real PCO query and acyclic siblings");
        if(!services.queryPco(*child))collectNetworkObjects(*child,result,services,depth+1);
        child=child->sibling;if(child)child=networkQuery(*child,services);
    }
}
ObjectNode& pcoObject(ObjectNode& root,const std::optional<ObjectNetworkPco>& pco,bool readId,
    const ObjectNetworkRegistrationServices& services){
    ObjectNode* source=&root;
    if(pco){
        demand(pco->object,"Actual PCO interface has no object identity");source=pco->object;
        if(readId){demand(bool(pco->id),"Network layout analysis requires actual PCO ID getter");pco->id();}
    }
    auto* queried=networkQuery(*source,services);
    demand(queried,"Native guard: original network PCO IObject query returned null");return *queried;
}
bool sameProperty(const NetworkObjectInfo& a,const NetworkObjectInfo& b,const ObjectNetworkRegistrationServices& services){
    demand(bool(services.templateIdentity),"Network property equivalence requires actual shared template identity");
    const auto* first=services.templateIdentity(*a.object);const auto* second=services.templateIdentity(*b.object);
    demand(first&&second,"Network object has no actual template owner");
    if(first==second)return true;
    if(a.kind!=b.kind)return false;
    demand(bool(services.rotationalTemplate),"Different same-class property comparison requires the template interface query");
    const auto* aRotation=services.rotationalTemplate(*a.object);
    if(!aRotation)return false;
    const auto* bRotation=services.rotationalTemplate(*b.object);
    demand(bRotation,"Same-class rotational property lost its template layout");
    return aRotation->automaticReset==bRotation->automaticReset&&aRotation->input==bRotation->input&&
        simd::all(aRotation->maximum==bRotation->maximum)&&simd::all(aRotation->minimum==bRotation->minimum)&&
        simd::all(aRotation->maximumSpeed==bRotation->maximumSpeed)&&simd::all(aRotation->acceleration==bRotation->acceleration);
}
}
uint16_t PlayerNetworkRegistration::addNetworkable(FreeCameraNetworkable& component,uint16_t requested,
    const PlayerNetworkGameBinding& game,const ObjectNetworkRegistrationServices& services){
    demand(component.supportsInterface(0x57f7b4d2),"Actual camera component lacks original INetworkableObject interface");
    auto* object=component.object();demand(object,"NetworkableObject has not initialized its original object pointer");
    return addObject(*object,requested,game,services);
}
uint16_t PlayerNetworkRegistration::addObject(ObjectNode& object,uint16_t requested,const PlayerNetworkGameBinding& game,
    const ObjectNetworkRegistrationServices& services){
    templateUsage_.emplace(networkTemplateId(object,services),true);
    auto* actual=networkQuery(object,services);
    demand(actual,"Native guard: original addObject IObject query returned null");
    return analyseObject(*actual,requested,game,services);
}
uint16_t PlayerNetworkRegistration::analyseObject(ObjectNode& root,uint16_t requested,const PlayerNetworkGameBinding& game,
    const ObjectNetworkRegistrationServices& services){
    if(!networkComponent(root,services))return 0;
    auto cached=layouts_.find(int32_t(networkTemplateId(root,services)));
    if(cached==layouts_.end()){
        std::vector<PropertyLayout> layout;NetworkPcos pcos;collectPcos(root,pcos,services);
        if(pcos.empty())pcos.push_back(std::nullopt);
        for(const auto& pco:pcos){
            auto& object=pcoObject(root,pco,true,services);
            if(!networkComponent(object,services))continue;
            std::vector<NetworkObjectInfo> records;collectNetworkObjects(object,records,services);
            PropertyLayout properties;
            for(uint32_t i=0;i<records.size();++i){
                const auto& record=records[i];auto& value=*record.object;
                if(record.kind==0x9495&&value.parent)continue; // CID_ProjectileTemplate,8f02bc.
                auto component=networkComponent(value,services);
                demand(component&&component->info(),"Network property layout requires original NetworkableInfo");
                if(component->info()->forceNetworkableId()&&&value!=&root&&value.parent)continue;
                bool merged=false;
                if(!component->info()->isUnique()){
                    for(auto& group:properties){
                        demand(!group.empty()&&group.front()<records.size(),"Network property cache has no first actual member");
                        if(sameProperty(record,records[group.front()],services)){group.push_back(i);merged=true;break;}
                    }
                }
                if(!merged)properties.push_back({i});
            }
            layout.push_back(std::move(properties));
        }
        layouts_.emplace(int32_t(networkTemplateId(root,services)),std::move(layout));
        cached=layouts_.find(int32_t(networkTemplateId(root,services)));
        demand(cached!=layouts_.end(),"Live template ID changed across original layout publication");
    }
    NetworkPcos pcos;collectPcos(root,pcos,services);if(pcos.empty())pcos.push_back(std::nullopt);
    size_t layoutIndex=0;
    for(const auto& pco:pcos){
        auto& object=pcoObject(root,pco,false,services);
        std::vector<NetworkObjectInfo> records;collectNetworkObjects(object,records,services);
        demand(layoutIndex<cached->second.size(),"Original cached network layout does not cover actual PCO order");
        const auto& layout=cached->second[layoutIndex++];
        auto created=std::make_unique<PlayerNetworkDescriptor>();
        for(const auto& indices:layout){
            std::vector<NetworkableReference> property;
            for(const auto index:indices){
                demand(index<records.size(),"Original cached property index exceeds actual network-object traversal");
                auto component=networkComponent(*records[index].object,services);
                demand(bool(component),"Cached network property lost its actual raw component");property.emplace_back(*component);
            }
            created->properties_.push_back(std::move(property));
        }
        auto& descriptor=*created;owned_.push_back(std::move(created));
        if(!descriptor.properties_.empty()){
            const auto id=assignId(requested);requested=0;
            if(!id)diagnostics_.push_back({PlayerNetworkDiagnostic::zeroAssignedId,0});
            addDescriptor(descriptor,id,game,&services);
            if(&object==&root)descriptor.owned_=true;
        }
    }
    auto component=networkComponent(root,services);demand(bool(component),"Original root network component vanished before returned ID");
    return component->networkId();
}
void PlayerNetworkRegistration::addDescriptor(PlayerNetworkDescriptor& descriptor,uint16_t id,const PlayerNetworkGameBinding& game,
    const ObjectNetworkRegistrationServices* objects){
    const auto& root=descriptor.rootNetworkable();
    root.publishNetworkId(id);
    descriptor.id_=id;descriptor.owned_=false;descriptor.minimumBits_=0;
    auto* object=root.associatedObject();
    if(object){
        objects_.emplace(id,object); // Original non-overwriting map insert before PCO query.
        demand(objects&&bool(objects->queryPco),"Object descriptor requires actual PCO query");
        if(const auto pco=objects->queryPco(*object)){
            demand(bool(pco->id),"Object descriptor requires actual PCO ID getter");descriptor.controlObjectId_=pco->id();
        }else{
            auto component=networkComponent(*object,*objects);demand(component&&component->info(),"Object descriptor metadata is absent");
            if(!component->info()->forceNetworkableId()){
                demand(bool(objects->queryObject),"Object descriptor requires actual root IObject query");
                auto* queried=objects->queryObject(*object);
                auto* ancestor=queried?&queried->root():object;
                demand(ancestor==object,"Non-root descriptor diagnostic branch requires actual template-name producers");
            }
            descriptor.controlObjectId_=-1;
        }
    }
    const auto existing=descriptors_.find(id);
    if(existing!=descriptors_.end()){
        diagnostics_.push_back({PlayerNetworkDiagnostic::duplicateDescriptor,id});
        existing->second=&descriptor; // Original does not repair side maps.
    }else{
        descriptors_.emplace(id,&descriptor);
        const bool isStatic=!object||root.priority()<0.f; // Raw bge: unordered takes scopable.
        if(isStatic)static_.emplace(id,&descriptor);else scopable_.emplace(id,&descriptor);
        if(isStatic||root.priority()>0.f){ // Second raw ble skips zero and unordered.
            demand(bool(game.gamePresent),"Network descriptor publication requires actual Game-global presence");
            if(game.gamePresent()){
                demand(bool(game.queryServer),"Present Game requires its actual IGameServer query");
                if(auto* server=game.queryServer()){
                    if(isStatic)server->addStaticGhost(descriptor);else server->addScopableGhost(descriptor);
                }
            }
        }
    }
    descriptor.minimumBits_=0;
    for(const auto& property:descriptor.properties_){
        demand(!property.empty(),"Network property minimum-bit query lacks actual first component");
        *descriptor.minimumBits_+=property.front().minimumBits();
    }
}
void PlayerNetworkRegistration::removeClientNetworkable(uint16_t id){
    const auto found=descriptors_.find(id);
    if(found==descriptors_.end())return;
    auto* descriptor=found->second;
    objects_.erase(id);descriptors_.erase(found);static_.erase(id);scopable_.erase(id);
    owned_.erase(std::remove_if(owned_.begin(),owned_.end(),
        [descriptor](const auto& owner){return owner.get()==descriptor;}),owned_.end());
}
void PlayerNetworkRegistration::removeClientObject(ObjectNode& root,const ObjectNetworkRegistrationServices& services){
    NetworkPcos pcos;collectPcos(root,pcos,services);
    auto remove=[&](ObjectNode& object){
        auto component=networkComponent(object,services);if(!component)return;
        removeClientNetworkable(component->networkId());
    };
    if(pcos.empty())remove(root);
    else for(const auto& pco:pcos)if(auto* object=networkQuery(*pco->object,services))remove(*object);
}
void PlayerNetworkRegistration::clear(){
    objects_.clear();descriptors_.clear();scopable_.clear();static_.clear();field12_=1;nextId_=0x201;
}
}
