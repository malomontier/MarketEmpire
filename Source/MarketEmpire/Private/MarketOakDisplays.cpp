#include "MarketOakDisplays.h"
#include "MarketFurnitureKind.h"
#include "MarketFurnitureSpec.h"
#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

UStaticMesh* MarketOakDisplays::Mesh(const TCHAR* Name)
{
    const FString Path = FString::Printf(TEXT("/Game/MarketEmpire/Art/NoirBois/%s.%s"), Name, Name);
    return LoadObject<UStaticMesh>(nullptr, *Path);
}

void MarketOakDisplays::PlaceProduceStand(UWorld& World)
{
    auto* StandMesh = Mesh(TEXT("SM_NB_EtalFruitsLegumes"));
    if (!StandMesh) return;
    // Older layouts may already use the preferred location or its aisle.
    TArray<Market::FurnitureFootprint> Occupied;
    for(TActorIterator<AMarketFixture> It(&World);It;++It)
        if(const auto Type=MarketFurnitureKind::For(It->Station()); Type.IsSet())
            Occupied.Add(Market::Footprint(*Type,It->FurniturePose(),true));

    const FVector Half(36.5,60.,72.5);
    for(double X:{615.,475.}) for(double Y:{355.,-355.,220.,-220.})
    {
        const FVector Location(X,Y,0.);
        const Market::FurnitureFootprint Proposed{Location,Half,FRotator::ZeroRotator};
        if(Occupied.ContainsByPredicate([&](const auto& Bound){return Proposed.Intersects(Bound);})) continue;
        if(World.OverlapBlockingTestByChannel(Location+FVector(0,0,Half.Z+2.),FQuat::Identity,
            ECC_Pawn,FCollisionShape::MakeBox(Half))) continue;
        auto* Stand=World.SpawnActor<AStaticMeshActor>(Location,FRotator(0.,180.,0.));
        if(!Stand) return;
        Stand->Tags.Add(TEXT("MarketProduceStand"));
        auto* Display=Stand->GetStaticMeshComponent();
        Display->SetMobility(EComponentMobility::Movable);
        Display->SetStaticMesh(StandMesh);
        Display->SetCollisionProfileName(TEXT("BlockAll"));
        return;
    }
}
