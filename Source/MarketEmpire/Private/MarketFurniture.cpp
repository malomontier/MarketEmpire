#include "MarketFixture.h"
#include "MarketCheckoutCounter.h"
#include "MarketCartonVisuals.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "MarketCustomer.h"
#include "MarketNavigation.h"
#include "MarketFurnitureKind.h"
#include "MarketOakDisplays.h"
#include "MarketFurnitureSpec.h"
#include "MarketFurnitureLabel.h"

namespace
{
using namespace Market;
constexpr double AnchorRadius=18.;
constexpr double WallRadius=16.;
constexpr double SnapAngle=22.5;
void SnapFurniture(const AMarketFixture& Self,FMarketFurniturePose& Pose)
{
    const auto OwnSpec=Market::FurnitureDefinition(*MarketFurnitureKind::For(Self.Station()));
    const auto Initial=Pose.Location;
    const FRotator Original(0.,Pose.Yaw,0.);
    double Nearest=FMath::Square(AnchorRadius);
    for(TActorIterator<AMarketFixture> It(Self.GetWorld());It;++It)
    {
        if(*It==&Self || !It->IsMovableFurniture() || It->IsBeingPositioned() || It->IsFurniturePacked()) continue;
        const auto R=It->GetActorRotation();
        const auto OtherSpec=Market::FurnitureDefinition(*MarketFurnitureKind::For(It->Station()));
        const auto Match=[&](FurnitureAnchor MovingEdge,FurnitureAnchor FixedEdge,double SnappedYaw)
        {
            if(FMath::Abs(FMath::FindDeltaAngleDegrees(Original.Yaw,SnappedYaw))>SnapAngle) return;
            const auto MovingAnchor=OwnSpec.Anchor(MovingEdge);
            const auto FixedAnchor=It->GetActorLocation()+R.RotateVector(OtherSpec.Anchor(FixedEdge));
            const auto At=FixedAnchor-FRotator(0.,SnappedYaw,0.).RotateVector(MovingAnchor);
            const double D=FMath::Min(FVector::DistSquared2D(Initial+Original.RotateVector(MovingAnchor),FixedAnchor),
                FVector::DistSquared2D(Initial,At));
            if(D>=Nearest) return;
            Nearest=D; Pose.Location.X=At.X; Pose.Location.Y=At.Y; Pose.Yaw=FRotator::NormalizeAxis(SnappedYaw);
        };
        Match(FurnitureAnchor::Left,FurnitureAnchor::Right,R.Yaw);
        Match(FurnitureAnchor::Right,FurnitureAnchor::Left,R.Yaw);
        const bool Opposite=OwnSpec.Anchor(FurnitureAnchor::Back).X*OtherSpec.Anchor(FurnitureAnchor::Back).X>0.;
        Match(FurnitureAnchor::Back,FurnitureAnchor::Back,R.Yaw+(Opposite?180.:0.));
    }
    if(Nearest<FMath::Square(AnchorRadius)) return;
    const auto Area=Self.Station()==EMarketStation::ReserveRack?StorageRoom:StoreInterior;
    const double Axis=FMath::GridSnap(Original.Yaw,90.);
    if(FMath::Abs(FMath::FindDeltaAngleDegrees(Original.Yaw,Axis))>SnapAngle) return;
    const FRotator Rotation(0.,Axis,0.);
    const FVector Offset=Rotation.Vector()*OwnSpec.CenterX;
    const FurnitureFootprint Raw{Initial+Original.Vector()*OwnSpec.CenterX,OwnSpec.HalfExtent,Original};
    const FurnitureFootprint Aligned{Initial+Offset,OwnSpec.HalfExtent,Rotation};
    for(int I=0;I<2;++I)
    {
        const auto Direction=I==0?FVector::ForwardVector:FVector::RightVector;
        const double Side=FMath::Sign(Initial[I]-Area.Center[I]);
        const double Wall=Area.Center[I]+Side*Area.Half[I];
        const double RawEdge=Raw.Center[I]+Side*Raw.Radius(Direction);
        const double At=Wall-Side*Aligned.Radius(Direction)-Offset[I];
        if(FMath::Min(FMath::Abs(RawEdge-Wall),FMath::Abs(At-Initial[I]))<=WallRadius)
        {
            Pose.Location[I]=At;
            Pose.Yaw=FRotator::NormalizeAxis(Axis);
        }
    }
}
}

bool AMarketFixture::IsMovableFurniture() const
{
    return MarketFurnitureKind::For(Kind).IsSet();
}
FVector AMarketFixture::FurnitureHalfExtent(bool bPacked) const
{
    if(bPacked) return FMarketFurniturePose::HalfExtent(true);
    const auto Type=MarketFurnitureKind::For(Kind);
    return Type.IsSet()?Market::FurnitureDefinition(*Type).HalfExtent:FVector::ZeroVector;
}
void AMarketFixture::SetBeingPositioned(bool bActive)
{
    if(bBeingPositioned==bActive) return;
    bBeingPositioned=bActive;
    if(auto* Register=CheckoutCounter()) Register->SetActorHiddenInGame(bActive || bFurniturePacked);
    SetActorHiddenInGame(bActive);
    SetActorEnableCollision(!bActive || !bFurniturePacked);
    if(GetWorld() && !GetWorld()->bIsTearingDown) MarketNavigation::LayoutChanged(*this);
}

FMarketFurniturePose AMarketFixture::FurniturePose() const
{
    return {GetActorLocation(), FRotator::NormalizeAxis(GetActorRotation().Yaw), bFurniturePacked};
}

bool AMarketFixture::HasFurnitureClearance(const FMarketFurniturePose& Pose,const AActor* FloorActor) const
{
    if (!Pose.IsValid() || !GetWorld()) return false;
    const auto Type=*MarketFurnitureKind::For(Kind);
    const auto P=Market::Footprint(Type,Pose,true);
    const auto Body=Market::Footprint(Type,Pose,false);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketFurniture),false,this);
    if(FloorActor) Query.AddIgnoredActor(FloorActor);
    for(TActorIterator<AMarketFixture> It(GetWorld());It;++It)
    {
        if(*It==this || !It->IsMovableFurniture() || It->IsBeingPositioned()) continue;
        const auto Other=It->FurniturePose();
        const auto OtherType=*MarketFurnitureKind::For(It->Station());
        if(P.Intersects(Market::Footprint(OtherType,Other,false)) || Body.Intersects(Market::Footprint(OtherType,Other,true))) return false;
        Query.AddIgnoredActor(*It);
    }
    for(TActorIterator<AMarketCustomer> It(GetWorld());It;++It)
        if(P.TouchesWalker(It->GetActorLocation(),24.)) return false;
    const FVector Half=P.Half;
    const FQuat Rotation = FRotator(0., Pose.Yaw, 0.).Quaternion();

    // Leave the supporting floor below the queried volume.
    return !GetWorld()->OverlapBlockingTestByChannel(P.Center + FVector(0., 0., Half.Z + 1.), Rotation,
        ECC_Pawn, FCollisionShape::MakeBox(Half), Query);
}

bool AMarketFixture::EvaluatePlacement(const FHitResult& FloorHit,double Yaw,FMarketFurniturePose& Pose,FString& Reason,bool bSnap) const
{
    Pose={FloorHit.ImpactPoint,FRotator::NormalizeAxis(Yaw),false};
    if (!IsMovableFurniture() || !FloorHit.bBlockingHit || FloorHit.ImpactNormal.Z<.98 || !Pose.IsValid() || FloorHit.GetActor()==this)
    { Reason=TEXT("Visez le sol à l’intérieur du magasin."); return false; }
    if(bSnap) SnapFurniture(*this,Pose);
    const auto Type=*MarketFurnitureKind::For(Kind);
    if(!Market::FitsFurnitureZone(Type,Pose))
    {
        Reason=Market::FurnitureDefinition(Type).Zone==Market::PlacementZone::StorageRoom?
            TEXT("Gardez le rack dans la réserve."):TEXT("Gardez le meuble et son accès sur la surface de vente.");
        return false;
    }
    if(!HasFurnitureClearance(Pose,FloorHit.GetActor())) {Reason=TEXT("Emplacement occupé ou dégagement insuffisant."); return false;}
    Reason=TEXT("Emplacement libre."); return true;
}
bool AMarketFixture::TryPlaceFurniture(const FHitResult& FloorHit,double Yaw,bool bSnap)
{
    FMarketFurniturePose Pose;
    FString Reason;
    if(!EvaluatePlacement(FloorHit,Yaw,Pose,Reason,bSnap)) return false;
    if(!SetActorLocationAndRotation(Pose.Location,FRotator(0,Pose.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics)) return false;
    if(bFurniturePacked) ShowFurnitureCarton(false);
    return true;
}
bool AMarketFixture::TryDropFurnitureCarton(const FHitResult& Hit,double Yaw)
{
    const FMarketFurniturePose Pose{Hit.ImpactPoint,FRotator::NormalizeAxis(Yaw),true};
    if(!IsFurniturePacked() || !Hit.bBlockingHit || Hit.ImpactNormal.Z<.98 ||
        !Market::FitsFurnitureZone(*MarketFurnitureKind::For(Kind),Pose) || !HasFurnitureClearance(Pose,Hit.GetActor())) return false;
    return SetActorLocationAndRotation(Pose.Location,FRotator(0,Pose.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
}

void AMarketFixture::ShowFurnitureCarton(bool bPacked)
{
    bFurniturePacked = bPacked;
    if(auto* Register=CheckoutCounter()) Register->SetActorHiddenInGame(bBeingPositioned || bPacked);
    if (bPacked && !FurnitureCarton->GetStaticMesh())
    {
        auto* Mesh = MarketCartonVisuals::ClosedAsset();
        const bool bFallback = !Mesh;
        if (bFallback) Mesh = MarketVisuals::Shape(TEXT("Cube"));
        FurnitureCarton->SetStaticMesh(Mesh);
        if (Mesh)
        {
            const auto Bounds = Mesh->GetBounds();
            const FVector Half = FMarketFurniturePose::HalfExtent(true);
            const FVector Scale = Half / Bounds.BoxExtent.ComponentMax(FVector(.01));
            FurnitureCarton->SetRelativeScale3D(Scale);
            FurnitureCarton->SetRelativeLocation(FVector(0., 0., Half.Z) - Bounds.Origin * Scale);
            if (bFallback) MarketVisuals::Paint(FurnitureCarton, TEXT("Kraft"));
        }
    }

    for (USceneComponent* Child : Scene->GetAttachChildren())
        if (Child != FurnitureCarton && Child != FurnitureCartonLabel && Child != Interaction && Child != Target)
            Child->SetHiddenInGame(bPacked, true);
    FurnitureCarton->SetVisibility(bPacked);
    if (bPacked)
    {
        MarketFurnitureLabel::Print(*FurnitureCartonLabel,*FurnitureCarton,*MarketFurnitureKind::For(Kind));
        bPlayerDoor = false;
        ColdLeases = 0;
        DoorAlpha = 0.f;
        PoseColdDoors();
        SetActorTickEnabled(false);
        HighlightSlot(INDEX_NONE);
    }
    FurnitureCartonLabel->SetVisibility(bPacked,true);
    for (const auto& Light : ColdLighting)
        Light->SetVisibility(!bPacked && (Kind==EMarketStation::Chiller || Kind==EMarketStation::Freezer));

    const bool bArchive=Kind==EMarketStation::Shelf || Kind==EMarketStation::Chiller;
    const FVector Half=bPacked?FurnitureHalfExtent(true):bArchive?MarketOakDisplays::InteractionExtent(Kind==EMarketStation::Chiller):Kind==EMarketStation::ReserveRack?FVector(26,108,74):
        Kind==EMarketStation::Checkout?FVector(42.5,110,44):FVector(41,121,110);
    Interaction->SetBoxExtent(Half);
    Interaction->SetRelativeLocation(FVector(0., 0., Half.Z));
    const FVector TargetHalf=bPacked?Half:bArchive?Half+FVector(6.,2.,6.):Kind==EMarketStation::Checkout?FVector(48.5,112,75.5):Kind==EMarketStation::ReserveRack?Half:FVector(47,123,117);
    Target->SetBoxExtent(TargetHalf);
    Target->SetRelativeLocation(FVector(0., 0., TargetHalf.Z));
}

bool AMarketFixture::SetFurniturePacked(bool bPacked)
{
    if (!IsMovableFurniture() || bPacked == bFurniturePacked) return false;
    auto Pose = FurniturePose();
    Pose.bPacked = bPacked;
    if (!bPacked && !HasFurnitureClearance(Pose)) return false;
    ShowFurnitureCarton(bPacked);
    return true;
}

void AMarketFixture::RestoreFurniturePose(const FMarketFurniturePose& Pose)
{
    if (!IsMovableFurniture() || !Pose.IsValid()) return;
    SetActorLocationAndRotation(Pose.Location, FRotator(0., Pose.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    if (Pose.bPacked != bFurniturePacked) ShowFurnitureCarton(Pose.bPacked);
}
