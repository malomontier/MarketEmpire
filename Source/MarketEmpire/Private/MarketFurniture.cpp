#include "MarketFixture.h"
#include "MarketCartonVisuals.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"

FMarketFurniturePose AMarketFixture::FurniturePose() const
{
    return {GetActorLocation(), FRotator::NormalizeAxis(GetActorRotation().Yaw), bFurniturePacked};
}

bool AMarketFixture::HasFurnitureClearance(const FMarketFurniturePose& Pose) const
{
    if (!Pose.IsValid() || !GetWorld()) return false;
    const FVector Half = FMarketFurniturePose::HalfExtent(Pose.bPacked);
    const FQuat Rotation = FRotator(0., Pose.Yaw, 0.).Quaternion();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketFurniture), false, this);
    // Leave the supporting floor below the queried volume.
    return !GetWorld()->OverlapBlockingTestByChannel(Pose.Location + FVector(0., 0., Half.Z + 1.), Rotation,
        ECC_Pawn, FCollisionShape::MakeBox(Half), Query);
}

bool AMarketFixture::TryPlaceFurniture(const FHitResult& FloorHit, double Yaw)
{
    if (!StorageType().IsSet() || !FloorHit.bBlockingHit || FloorHit.ImpactNormal.Z < .98
        || FloorHit.GetActor() == this || !FMath::IsFinite(Yaw)) return false;
    const FMarketFurniturePose Pose{FloorHit.ImpactPoint, FRotator::NormalizeAxis(Yaw), bFurniturePacked};
    if (!HasFurnitureClearance(Pose)) return false;
    return SetActorLocationAndRotation(Pose.Location, FRotator(0., Pose.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
}

void AMarketFixture::ShowFurnitureCarton(bool bPacked)
{
    bFurniturePacked = bPacked;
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
    FurnitureCartonLabel->SetVisibility(bPacked);
    if (bPacked)
    {
        const TCHAR* Name = Kind == EMarketStation::Shelf ? TEXT("RAYON SEC") :
            Kind == EMarketStation::Chiller ? TEXT("RÉFRIGÉRATEUR") : TEXT("CONGÉLATEUR");
        FurnitureCartonLabel->SetText(FText::FromString(Name));
        bPlayerDoor = false;
        ColdLeases = 0;
        DoorAlpha = 0.f;
        PoseColdDoors();
        SetActorTickEnabled(false);
        HighlightSlot(INDEX_NONE);
    }
    for (const auto& Light : ColdLighting)
        Light->SetVisibility(!bPacked && Kind != EMarketStation::Shelf);

    const FVector Half = bPacked ? FMarketFurniturePose::HalfExtent(true) : FVector(41., 121., 110.);
    Interaction->SetBoxExtent(Half);
    Interaction->SetRelativeLocation(FVector(0., 0., Half.Z));
    const FVector TargetHalf = bPacked ? Half : FVector(47., 123., 117.);
    Target->SetBoxExtent(TargetHalf);
    Target->SetRelativeLocation(FVector(0., 0., TargetHalf.Z));
}

bool AMarketFixture::SetFurniturePacked(bool bPacked)
{
    if (!StorageType().IsSet() || bPacked == bFurniturePacked) return false;
    auto Pose = FurniturePose();
    Pose.bPacked = bPacked;
    if (!bPacked && !HasFurnitureClearance(Pose)) return false;
    ShowFurnitureCarton(bPacked);
    return true;
}

void AMarketFixture::RestoreFurniturePose(const FMarketFurniturePose& Pose)
{
    if (!StorageType().IsSet() || !Pose.IsValid()) return;
    SetActorLocationAndRotation(Pose.Location, FRotator(0., Pose.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    if (Pose.bPacked != bFurniturePacked) ShowFurnitureCarton(Pose.bPacked);
}
