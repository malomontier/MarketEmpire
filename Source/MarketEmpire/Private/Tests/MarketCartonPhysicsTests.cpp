#include "MarketDroppedCarton.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCartonPhysicsTest,"MarketEmpire.Reassort.CartonPhysics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMarketCartonPhysicsTest::RunTest(const FString&)
{
    UWorld::InitializationValues Init;
    Init.CreatePhysicsScene(true).ShouldSimulatePhysics(true).CreateNavigation(false).CreateAISystem(false);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Transient game world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Carton=World->SpawnActor<ADroppedMarketCarton>();
    if(!TestNotNull(TEXT("Carton"),Carton)) return false;
    auto* Collider=Cast<UBoxComponent>(Carton->GetRootComponent());
    if(!TestNotNull(TEXT("Carton root is the rigid box"),Collider)) return false;
    const FVector SavedBase(-856.,300.,1.);
    Carton->PlaceOnFloor(SavedBase,42.f);
    TestTrue(TEXT("Saved pivot is restored at the base on the delivery pavement"),
        Carton->GetCartonBase().Equals(SavedBase,.01) && Carton->IsReadyToPickUp() &&
        ADroppedMarketCarton::IsPlayableFloorPoint(SavedBase));
    TestFalse(TEXT("Coordinates outside the shop and delivery pavement are rejected"),
        ADroppedMarketCarton::IsPlayableFloorPoint(FVector(-1800.,0.,1.)));
    Carton->SetContents(Market::Product::Cereals,11);
    const FVector Release=SavedBase+FVector(-50.,0.,82.);
    Carton->AnimateThrow(FTransform(FRotator::ZeroRotator,Release),SavedBase,0.f,.85f);
    TestTrue(TEXT("Released box simulates with gravity and solid collisions"),
        Collider->IsSimulatingPhysics() && Collider->IsGravityEnabled() &&
        Collider->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics);
    TestTrue(TEXT("Airborne box cannot be picked up or impede its thrower"),
        !Carton->IsReadyToPickUp() && Collider->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Ignore);
    Carton->PlaceOnFloor(SavedBase,42.f);
    TestTrue(TEXT("Restored carton supports focus and physical pushes"),
        Carton->IsReadyToPickUp() && Collider->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block &&
        Collider->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
    return true;
}
#endif
