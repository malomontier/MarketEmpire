#include "MarketCartonDeposit.h"
#include "MarketDroppedCarton.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCartonDepositTest, "MarketEmpire.Reassort.CartonDeposit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMarketCartonDepositTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient game world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    const FRotator Rotation(0, 62, 0);
    auto* Bin = World->SpawnActor<AStaticMeshActor>(FVector(-848, -354, 2), Rotation);
    if (!TestNotNull(TEXT("Bin"), Bin)) return false;
    UMarketCartonDeposit::Install(*Bin);
    auto* Deposit = Bin->FindComponentByClass<UMarketCartonDeposit>();
    if (!TestNotNull(TEXT("Interior box installed"), Deposit)) return false;
    TestTrue(TEXT("Interior centre and half extents"), Deposit->GetRelativeLocation().Equals(FVector(0, 0, 75)) &&
        Deposit->GetUnscaledBoxExtent().Equals(FVector(43.5, 61.5, 45)));
    const FTransform& Mesh = Bin->GetActorTransform();
    const FVector Start = Mesh.TransformPosition(FVector(220, 0, 154));
    FVector Base;
    const float Yaw = 17.f;
    if (!TestTrue(TEXT("Aim crosses rotated bin"), Deposit->FindLanding(Start,
            Mesh.TransformPosition(FVector(0, 0, 75)), Yaw, Base))) return false;
    const FTransform End(FRotator(0, Yaw, 0), Base);
    TestTrue(TEXT("Whole closed carton fits"), Deposit->ContainsCarton(End));
    TestFalse(TEXT("Carton crosses side wall"), Deposit->ContainsCarton(FTransform(
        End.GetRotation(), Mesh.TransformPosition(FVector(37, 0, 56)))));
    TestFalse(TEXT("Carton crosses upper limit"), Deposit->ContainsCarton(FTransform(
        End.GetRotation(), Mesh.TransformPosition(FVector(0, 0, 100)))));
    TestFalse(TEXT("Ray aimed above interior"), Deposit->FindLanding(Start,
        Mesh.TransformPosition(FVector(0, 0, 142)), Yaw, Base));
    TestFalse(TEXT("Short ray stops before interior"), Deposit->FindLanding(Start,
        Mesh.TransformPosition(FVector(90, 0, 75)), Yaw, Base));
    auto* Carton = World->SpawnActor<ADroppedMarketCarton>();
    if (!TestNotNull(TEXT("Flying carton"), Carton)) return false;
    Carton->AnimateDiscard(FTransform(FRotator::ZeroRotator, Start), End.GetLocation(), Yaw, Deposit);
    Carton->Tick(.25f);
    TestFalse(TEXT("Carton survives above the opening"), Carton->IsActorBeingDestroyed());
    Carton->Tick(.5f);
    TestTrue(TEXT("Frame crossing the whole interior still registers receipt"), Carton->IsActorBeingDestroyed());
    return true;
}
#endif
