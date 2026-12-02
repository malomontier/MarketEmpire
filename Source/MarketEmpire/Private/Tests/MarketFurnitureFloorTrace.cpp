#if WITH_DEV_AUTOMATION_TESTS
#include "MarketCharacter.h"
#include "MarketFixture.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketFurnitureFloorTrace,"MarketEmpire.Furniture.PlacementFloorTrace",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FMarketFurnitureFloorTrace::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);
    if(!W) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    ON_SCOPE_EXIT { W->DestroyWorld(false); GEngine->DestroyWorldContext(W); };
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!Cube) return false;
    auto Floor=[&](double Height,FName Tag)
    {
        auto* A=W->SpawnActor<AStaticMeshActor>(FVector(0,0,Height),FRotator::ZeroRotator);
        if(!A) return A;
        auto* Mesh=A->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Cube);
        Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        A->SetActorScale3D(FVector(14.,10.,.25));
        A->Tags.Add(Tag);
        return A;
    };
    const auto* Foundation=Floor(-12.5,TEXT("MarketV02Generated"));
    const auto* Lower=Floor(-22.5,TEXT("MarketPlacementFloor"));
    auto* P=W->SpawnActor<AMarketCharacter>(FVector(162,225,89),FRotator::ZeroRotator);
    auto* Shelf=W->SpawnActor<AMarketFixture>();
    if(!Foundation || !Lower || !P || !Shelf) return false;
    Shelf->ConfigureStation(int32(EMarketStation::Shelf));
    P->CacheFurnitureFloors();
    const FVector Target(330.,225.,0.);
    auto* Cam=P->FindComponentByClass<UCameraComponent>();
    if(!Cam) return false;
    Cam->SetWorldRotation((Target-Cam->GetComponentLocation()).Rotation());
    FHitResult Hit;
    if(!TestTrue(TEXT("Both approved slabs are cached and the nearer physical surface is accepted"),
        P->FurnitureFloors.Num()==2 && P->QueryFurnitureFloor(Hit) && Hit.bBlockingHit && Hit.GetActor()==Foundation &&
        Hit.ImpactPoint.Equals(Target,.1))) return false;
    FMarketFurniturePose Candidate;
    FString Reason;
    return TestTrue(TEXT("The real floor trace supports shelf placement"),Shelf->EvaluatePlacement(Hit,0.,Candidate,Reason,false));
}
#endif
