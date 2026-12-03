#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "MarketFurniturePose.h"

namespace Market
{
enum class PlacementZone : uint8 { SalesFloor, StorageRoom, AnyInterior };
enum class FurnitureAnchor : uint8 { Left, Right, Back };

struct FurnitureSpec
{
    const TCHAR* ID;
    const TCHAR* Name;
    FVector HalfExtent;
    double CenterX;
    PlacementZone Zone;
    double FrontClearance;
    FVector Anchor(FurnitureAnchor Edge) const
    {
        if(Edge==FurnitureAnchor::Back) return FVector(CenterX+(FrontClearance>0.?-HalfExtent.X:HalfExtent.X),0.,0.);
        return FVector(0.,Edge==FurnitureAnchor::Left?-HalfExtent.Y:HalfExtent.Y,0.);
    }
};
inline FurnitureSpec FurnitureDefinition(Furniture Kind)
{
    switch(Kind)
    {
        case Furniture::Shelf: return {TEXT("Shelf"),TEXT("Étagère de présentation"),{40.05,121.5,115.},-2.55,PlacementZone::SalesFloor,0.};
        case Furniture::Fridge: return {TEXT("Fridge"),TEXT("Réfrigérateur vitré"),{44.925,121.5,115.},-7.425,PlacementZone::SalesFloor,-105.};
        case Furniture::Freezer: return {TEXT("Freezer"),TEXT("Congélateur de vente"),{44.925,121.5,115.},-7.425,PlacementZone::SalesFloor,-105.};
        case Furniture::Checkout: return {TEXT("Checkout"),TEXT("Caisse de paiement"),{42.5,110.,75.5},0.,PlacementZone::SalesFloor,80.};
        case Furniture::ReserveRack: return {TEXT("ReserveRack"),TEXT("Rack de réserve"),{26.,108.,74.},0.,PlacementZone::StorageRoom,0.};
    }
    checkNoEntry();
    return {TEXT(""),TEXT("Mobilier"),FVector::ZeroVector,0.,PlacementZone::AnyInterior,0.};
}
constexpr double PlacementTolerance=2.5;
struct FurnitureFootprint
{
    FVector Center;
    FVector Half;
    FRotator Rotation;
    double Radius(const FVector& Axis) const
    {
        return Half.X*FMath::Abs(FVector::DotProduct(Rotation.Vector(),Axis))+
            Half.Y*FMath::Abs(FVector::DotProduct(Rotation.RotateVector(FVector::RightVector),Axis));
    }
    bool Intersects(const FurnitureFootprint& Other) const
    {
        const auto D=Center-Other.Center;
        for(const auto A:{Rotation.Vector(),Rotation.RotateVector(FVector::RightVector),Other.Rotation.Vector(),Other.Rotation.RotateVector(FVector::RightVector)})
            if(FMath::Abs(FVector::DotProduct(D,A))>=Radius(A)+Other.Radius(A)-.02) return false;
        return true;
    }
    bool TouchesWalker(const FVector& Location,double RadiusCm) const
    {
        const auto Local=Rotation.UnrotateVector(Location-Center);
        const double DX=FMath::Max(0.,FMath::Abs(Local.X)-Half.X);
        const double DY=FMath::Max(0.,FMath::Abs(Local.Y)-Half.Y);
        return DX*DX+DY*DY<FMath::Square(RadiusCm);
    }
};
inline const FurnitureFootprint StorageRoom{FVector(-95,-395,0),FVector(175,95,0),FRotator::ZeroRotator};
inline FurnitureFootprint Footprint(Furniture Kind,const FMarketFurniturePose& Pose,bool IncludeAccess)
{
    const FRotator R(0,Pose.Yaw,0);
    const auto Spec=FurnitureDefinition(Kind);
    auto H=Pose.bPacked?FMarketFurniturePose::HalfExtent(true):Spec.HalfExtent;
    const double Aisle=IncludeAccess && !Pose.bPacked?Spec.FrontClearance:0.;
    H.X+=FMath::Abs(Aisle)*.5-PlacementTolerance*.5; H.Y-=PlacementTolerance*.5;
    return {Pose.Location+R.Vector()*((Pose.bPacked?0.:Spec.CenterX)+Aisle*.5),H,R};
}
inline bool Inside(const FurnitureFootprint& P,const FurnitureFootprint& Area)
{
    return FMath::Abs(P.Center.X-Area.Center.X)+P.Radius(FVector::ForwardVector)<=Area.Half.X &&
        FMath::Abs(P.Center.Y-Area.Center.Y)+P.Radius(FVector::RightVector)<=Area.Half.Y;
}
inline const FurnitureFootprint StoreInterior{{0,0,0},{690,490,0},FRotator::ZeroRotator};
inline bool FitsFurnitureZone(Furniture Kind,const FMarketFurniturePose& Pose)
{
    if(!Pose.IsValid()) return false;
    const auto Envelope=Footprint(Kind,Pose,true);
    if(Pose.bPacked)
    {
        static const FurnitureFootprint Outside{{-930,0,0},{230,640,0},FRotator::ZeroRotator};
        return Inside(Envelope,StoreInterior) || Inside(Envelope,Outside);
    }
    if(!Inside(Envelope,StoreInterior)) return false;
    switch(FurnitureDefinition(Kind).Zone)
    {
        case PlacementZone::SalesFloor: return !Envelope.Intersects(StorageRoom);
        case PlacementZone::StorageRoom: return Inside(Envelope,StorageRoom);
        case PlacementZone::AnyInterior: return true;
    }
    return false;
}
}
