// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_weapon_template.hpp"
#include "vehicle_graph.hpp"
namespace bf {
// Owns the original PrimaryReal secondary array and SecondaryReal parent
// pointers, independently of the underlying Real object's Information storage.
// Instances, retained definitions and the object graph must outlive this owner.
class AiRealPositions {
public:
    struct Position {
        ObjectNode& object;
        const AiTemplateDefinition& definition;
        const AiObjectClass instanceClass;
        Position* primary=nullptr; // SecondaryReal +44; null at construction.
        std::vector<Position*> secondaries; // PrimaryReal +44/+48.
        bool isPrimary()const{return instanceClass==AiObjectClass::PrimaryReal||instanceClass==AiObjectClass::PrimaryShared;}
    };
    // AIObjectReal::setSide owns side/Information mutation. Read its actual
    // published field on each call, including the secondary's return to the
    // primary. Neither a topology entry nor an object team is an AI side.
    struct RealSide {
        const int& current;
        std::function<void(int)> setRealSide;
    };
    using SideOwner=std::function<RealSide(Position&)>;
    explicit AiRealPositions(VehicleCollisionGraph&);
    void bind(ObjectNode&,const AiTemplateDefinition&);
    void bindVehicleDeclarations(const AiTemplateRegistry&,const AiWeaponTemplateRegistry&);
    const auto& unresolvedDeclarations()const{return unresolvedDeclarations_;}
    Position* find(ObjectNode&)const;
    // Only the post-Real-init phase of PrimaryReal::init. Repeated calls
    // append again, as in the original, and observe current hierarchy/LOD.
    void registerSecondaries(Position& primary);
    // Construction-time hierarchy gate for the PrimaryShared empty-secondary branch.
    bool sharedHierarchyHasNoSecondary(Position&,const std::function<bool(ObjectNode&)>& constructed)const;
    void setSide(Position&,int,const SideOwner&)const;
    size_t size()const{return positions_.size();}
    VehicleCollisionGraph& graph()const{return graph_;}
private:
    VehicleCollisionGraph& graph_;
    std::map<ObjectNode*,std::unique_ptr<Position>> positions_;
    std::vector<std::string> unresolvedDeclarations_;
    void visit(Position&,ObjectNode*,unsigned depth);
    void change(Position&,int,const SideOwner&,unsigned depth)const;
};
}
