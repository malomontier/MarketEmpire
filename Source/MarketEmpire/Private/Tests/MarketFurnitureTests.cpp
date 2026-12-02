#include "MarketFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketFurnitureTest, "MarketEmpire.Reassort.Furniture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMarketFurnitureTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Shelf = World->SpawnActor<AMarketFixture>();
    auto* Desk = World->SpawnActor<AMarketFixture>(FVector(-250., 0., 0.), FRotator::ZeroRotator);
    if (!Shelf || !Desk) return false;
    Shelf->ConfigureStation(int32(EMarketStation::Shelf));
    Desk->ConfigureStation(int32(EMarketStation::Order));
    TestFalse(TEXT("Desk cannot be packed"), Desk->SetFurniturePacked(true));
    TArray<Market::ShelfSlot> Stock;
    Stock.SetNum(Market::SlotsPerFixture);
    Stock[0] = {int32(Market::Product::Cereals), 2};
    Stock[1] = {int32(Market::Product::Cereals), 0};
    Market::Ledger Ledger;
    Shelf->DisplaySlots(Stock, Ledger);
    auto* Items = FindObjectFast<UInstancedStaticMeshComponent>(Shelf, TEXT("Articles_1"));
    auto* Tag = FindObjectFast<UTextRenderComponent>(Shelf, TEXT("ShelfPrice_01"));
    if (!TestNotNull(TEXT("Product instances"), Items) || !TestNotNull(TEXT("Stockout label"), Tag)) return false;
    TestEqual(TEXT("Two units initially visible"), Items->GetInstanceCount(), 2);
    FTransform LocalItem;
    if (!Items->GetInstanceTransform(1, LocalItem, false)) return false;
    const FVector LocalTag = Tag->GetRelativeLocation();

    TestTrue(TEXT("Packed furniture retains its contents and hides the stockout tag"),
        Shelf->SetFurniturePacked(true) && Shelf->IsFurniturePacked() && Tag->bHiddenInGame
        && Items->bHiddenInGame && Items->GetInstanceCount() == 2 && Shelf->PriceTagAt(Tag->GetComponentLocation()) == INDEX_NONE);
    Ledger.SetPrice(Market::Product::Cereals, 234);
    Shelf->DisplaySlots(Stock, Ledger);
    FHitResult Floor;
    Floor.bBlockingHit = true;
    Floor.ImpactNormal = FVector::UpVector;
    Floor.ImpactPoint = FVector(330., 225., 0.);
    TestTrue(TEXT("Carton moved on clear store floor"), Shelf->TryPlaceFurniture(Floor, 90.));
    const auto Packed = Shelf->FurniturePose();
    TestTrue(TEXT("Moved and rotated state is available to the save system"),
        Packed.bPacked && Packed.Location.Equals(Floor.ImpactPoint) && FMath::IsNearlyEqual(Packed.Yaw, 90.));
    Floor.ImpactPoint = FVector(700., 300., 0.);
    TestFalse(TEXT("Outside floor rejected"), Shelf->TryPlaceFurniture(Floor, 0.));
    Floor.ImpactPoint = Desk->GetActorLocation();
    TestFalse(TEXT("Existing station blocks placement"), Shelf->TryPlaceFurniture(Floor, 0.));
    TestTrue(TEXT("Failed placement keeps previous location"), Shelf->GetActorLocation().Equals(Packed.Location));
    TestTrue(TEXT("Unpack reveals both units and the empty slot with its current price"), Shelf->SetFurniturePacked(false)
        && !Tag->bHiddenInGame && Tag->IsVisible() && !Items->bHiddenInGame && Items->GetInstanceCount() == 2
        && Tag->Text.ToString().EndsWith(TEXT("2,34 EUR")));
    FTransform WorldItem;
    Items->GetInstanceTransform(1, WorldItem, true);
    TestTrue(TEXT("Instances and labels follow the same rotated fixture"),
        WorldItem.GetLocation().Equals(Shelf->GetActorTransform().TransformPosition(LocalItem.GetLocation()), .02)
        && Tag->GetComponentLocation().Equals(Shelf->GetActorTransform().TransformPosition(LocalTag), .02)
        && Shelf->PriceTagAt(Tag->GetComponentLocation()) == 1);
    Shelf->RestoreFurniturePose(Packed);
    TestTrue(TEXT("Packed state restored"), Shelf->IsFurniturePacked() && Tag->bHiddenInGame);
    FMarketFurniturePose Invalid = Packed;
    Invalid.Location.Z = 50.;
    Shelf->RestoreFurniturePose(Invalid);
    TestTrue(TEXT("Corrupt transform rejected"), !Invalid.IsValid() && Shelf->GetActorLocation().Equals(Packed.Location));
    return true;
}
#endif
