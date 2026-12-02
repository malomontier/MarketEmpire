#include "MarketNavigation.h"
#include "MarketCustomer.h"
#include "MarketDoor.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace MarketNavigation
{
void PrepareStore(UWorld& World)
{
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    if(!Nav) return;
    for(TActorIterator<AMarketDoor> Door(&World);Door;++Door)
    {
        TInlineComponentArray<UBoxComponent*> Panels(*Door);
        for(auto* Panel:Panels) Panel->SetCanEverAffectNavigation(false);
    }
    const FVector Centre(-240.,0.,105.), Extent(1060.,650.,180.);
    for(TActorIterator<ANavMeshBoundsVolume> It(&World);It;++It)
        if(It->GetComponentsBoundingBox(true).IsInsideOrOn(Centre-Extent) &&
            It->GetComponentsBoundingBox(true).IsInsideOrOn(Centre+Extent)) return;
    auto* Volume=World.SpawnActor<ANavMeshBoundsVolume>(Centre,FRotator::ZeroRotator);
    if(!Volume) return;
    auto* Size=NewObject<UBoxComponent>(Volume,TEXT("SurfaceMagasinEtLivraison"));
    Size->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Size->SetCanEverAffectNavigation(false);
    Size->InitBoxExtent(Extent);
    Size->SetupAttachment(Volume->GetRootComponent());
    Volume->AddInstanceComponent(Size);
    Size->RegisterComponent();
    Nav->OnNavigationBoundsUpdated(Volume);
}

void LayoutChanged(AActor& Furniture)
{
    UNavigationSystemV1::UpdateActorAndComponentsInNavOctree(Furniture);
    for(TActorIterator<AMarketCustomer> It(Furniture.GetWorld());It;++It) It->InvalidateRoute();
}

bool ClearStep(const AActor& Walker,const FVector& Start,const FVector& End)
{
    UWorld* W=Walker.GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketPedestrianStep),false,&Walker);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(W,0));
    const FVector Hip(0,0,84.);
    const auto Capsule=FCollisionShape::MakeCapsule(24.,73.);
    FHitResult Hit;
    if(!W->SweepSingleByChannel(Hit,Start+Hip,End+Hip,FQuat::Identity,ECC_Pawn,Capsule,Query)) return true;
    auto* Surface=Hit.GetComponent();
    const auto* Floor=Hit.GetActor();
    if(!Surface || !Floor || (!Floor->ActorHasTag(TEXT("MarketPlacementFloor")) &&
        !Floor->ActorHasTag(TEXT("ME_AfterRain_Terrain_v1")))) return false;

    // Waypoints use the nominal shop datum; the outdoor curb rises eleven centimetres above it.
    const auto Supported=[&](FVector Point)
    {
        FHitResult Support;
        if(Surface->LineTraceComponent(Support,Point+FVector(0,0,35.),Point-FVector(0,0,5.),Query) &&
            Support.ImpactNormal.Z>.70) Point.Z=FMath::Max(Point.Z,Support.ImpactPoint.Z);
        return Point;
    };
    const FVector A=Supported(Start), B=Supported(End);
    if(A.Z==Start.Z && B.Z==End.Z) return false;
    return !W->SweepTestByChannel(A+Hip,B+Hip,FQuat::Identity,ECC_Pawn,Capsule,Query);
}

bool Route(AActor& Walker,const FVector& Goal,TArray<FVector>& OutPoints)
{
    OutPoints.Reset();
    UWorld* W=Walker.GetWorld();
    const auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
    if(!Nav) return false;
    FNavLocation From,To;
    const FVector QuerySize(65.,65.,120.);
    if(!Nav->ProjectPointToNavigation(Walker.GetActorLocation(),From,QuerySize) ||
        !Nav->ProjectPointToNavigation(Goal,To,QuerySize) || FVector::DistSquared2D(To.Location,Goal)>FMath::Square(32.) ||
        FMath::Abs(To.Location.Z-Goal.Z)>35.)
        return false;
    const FVector LastFloor(To.Location.X,To.Location.Y,Goal.Z);
    if(!ClearStep(Walker,LastFloor,Goal+FVector(0.,0.,.1))) return false;
    const auto* NavPath=UNavigationSystemV1::FindPathToLocationSynchronously(W,From.Location,To.Location);
    if(!NavPath || !NavPath->IsValid() || NavPath->IsPartial()) return false;
    for(int32 I=1;I<NavPath->PathPoints.Num();++I)
    {
        auto Point=NavPath->PathPoints[I];
        Point.Z=Goal.Z;
        OutPoints.Add(Point);
    }
    if(OutPoints.IsEmpty() || !OutPoints.Last().Equals(Goal,1.)) OutPoints.Add(Goal);
    return true;
}

bool RouteNearby(AActor& Walker,const FVector& Preferred,double Radius,TArray<FVector>& OutPoints)
{
    if(Route(Walker,Preferred,OutPoints)) return true;
    constexpr int32 Directions=8;
    for(double Ring:{.5,1.}) for(int32 I=0;I<Directions;++I)
    {
        const double Angle=UE_TWO_PI*I/Directions;
        const FVector Delta(FMath::Cos(Angle),FMath::Sin(Angle),0.);
        if(Route(Walker,Preferred+Delta*(Radius*Ring),OutPoints)) return true;
    }
    return false;
}
}
