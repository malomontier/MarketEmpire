#include "MarketFixture.h"
#include "MarketFurnitureSpec.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "MarketFurnitureLabel.h"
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
    auto* Box=FindObjectFast<UStaticMeshComponent>(Shelf,TEXT("FurnitureCarton"));
    auto* Label=FindObjectFast<UTextRenderComponent>(Shelf,TEXT("FurnitureCartonLabel"));
    auto* Ink=FindObjectFast<UInstancedStaticMeshComponent>(Shelf,TEXT("EtiquetteMobilierPicto"));
    if(!TestNotNull(TEXT("Furniture parcel mesh"),Box) || !TestNotNull(TEXT("Printed furniture name"),Label) ||
        !TestNotNull(TEXT("Pictogram ink"),Ink)) return false;
    TSet<int32> Pictograms;
    for(auto Type:Market::FurnitureCatalog)
    {
        MarketFurnitureLabel::Print(*Label,*Box,Type);
        const auto Size=Label->GetTextLocalSize();
        TestTrue(TEXT("Full name fits inside the paper beside the pictogram"),Size.Y>0. && Size.Y<=52.01 && Size.Z<=21.01 &&
            Label->Text.ToString().Replace(TEXT("<br>"),TEXT(" "))==Market::FurnitureDefinition(Type).Name);
        Pictograms.Add(Ink->GetInstanceCount());
    }
    TestEqual(TEXT("Five distinct printed pictograms"),Pictograms.Num(),int32(Market::FurnitureCatalog.size()));
    MarketFurnitureLabel::Print(*Label,*Box,Market::Furniture::Shelf);
    Ledger.SetPrice(Market::Product::Cereals, 234);
    Shelf->DisplaySlots(Stock, Ledger);
    FHitResult Floor;
    Floor.bBlockingHit = true;
    Floor.ImpactNormal = FVector::UpVector;
    Floor.ImpactPoint = FVector(330., 225., 0.);
    TestTrue(TEXT("Carton can be set down still boxed"), Shelf->TryDropFurnitureCarton(Floor,90.));
    const auto Packed = Shelf->FurniturePose();
    TestTrue(TEXT("Moved and rotated state is available to the save system"),
        Packed.bPacked && Packed.Location.Equals(Floor.ImpactPoint) && FMath::IsNearlyEqual(Packed.Yaw, 90.));
    Floor.ImpactPoint = FVector(700., 300., 0.);
    TestFalse(TEXT("Outside floor rejected"), Shelf->TryPlaceFurniture(Floor, 0.));
    Floor.ImpactPoint = Desk->GetActorLocation();
    TestFalse(TEXT("Existing station blocks placement"), Shelf->TryPlaceFurniture(Floor, 0.));
    TestTrue(TEXT("Failed placement keeps previous location"), Shelf->GetActorLocation().Equals(Packed.Location));
    Floor.ImpactPoint=Packed.Location;
    TestTrue(TEXT("Confirmed ghost restores legacy packed stock and price"), Shelf->TryPlaceFurniture(Floor,90.)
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
    FMarketFurniturePose Candidate;
    FString Reason;
    Floor.ImpactPoint=FVector(-130.,-421.,0.);
    TestFalse(TEXT("Sale furniture cannot cover the stockroom"),Shelf->EvaluatePlacement(Floor,90.,Candidate,Reason));
    auto* Reserve=World->SpawnActor<AMarketFixture>();
    Reserve->ConfigureStation(int32(EMarketStation::ReserveRack));
    TestTrue(TEXT("Rack wholly inside stockroom"),Reserve->EvaluatePlacement(Floor,-90.,Candidate,Reason));
    Floor.ImpactPoint=FVector(400.,0.,0.);
    TestFalse(TEXT("Rack cannot occupy sales floor"),Reserve->EvaluatePlacement(Floor,0.,Candidate,Reason));
    Floor.ImpactPoint=FVector(641.,175.,0.);
    TestTrue(TEXT("Wall magnet aligns the visual back flush to the wall"),Shelf->EvaluatePlacement(Floor,0.,Candidate,Reason)
        && FMath::IsNearlyEqual(Candidate.Location.X,652.5));
    TestTrue(TEXT("Holding Alt leaves the unsnapped location"),Shelf->EvaluatePlacement(Floor,0.,Candidate,Reason,false)
        && Candidate.Location.Equals(Floor.ImpactPoint));
    for(double Yaw:{-15.,15.})
    {
        Floor.ImpactPoint=FVector(618.,175.,0.);
        TestTrue(TEXT("A rotated corner near the wall snaps from a full rotation step"),
            Shelf->EvaluatePlacement(Floor,Yaw,Candidate,Reason) &&
            Candidate.Location.Equals(FVector(652.5,175.,0.),.01) && FMath::IsNearlyZero(Candidate.Yaw));
        TestTrue(TEXT("Holding Alt keeps the original corner and angle beside the wall"),
            Shelf->EvaluatePlacement(Floor,Yaw,Candidate,Reason,false) &&
            Candidate.Location.Equals(Floor.ImpactPoint) && FMath::IsNearlyEqual(Candidate.Yaw,Yaw));
        Floor.ImpactPoint=FVector(490.,175.,0.);
        TestTrue(TEXT("A turn in the open aisle keeps its position and orientation"),
            Shelf->EvaluatePlacement(Floor,Yaw,Candidate,Reason) && Candidate.Location.Equals(Floor.ImpactPoint) &&
            FMath::IsNearlyEqual(Candidate.Yaw,Yaw));
    }
    auto* Neighbor=World->SpawnActor<AMarketFixture>(FVector(200.,-100.,0.),FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Neighbor"),Neighbor)) return false;
    Neighbor->ConfigureStation(int32(EMarketStation::Shelf));
    Floor.ImpactPoint=FVector(202.,151.,0.);
    TestTrue(TEXT("Side anchors bring visual side faces into contact"),Shelf->EvaluatePlacement(Floor,15.,Candidate,Reason) &&
        Candidate.Location.Equals(FVector(200.,143.,0.),.01) && FMath::IsNearlyZero(Candidate.Yaw));
    const auto ShelfSpec=Market::FurnitureDefinition(Market::Furniture::Shelf);
    for(double Yaw:{-15.,15.})
    {
        const auto FixedAnchor=Neighbor->GetActorLocation()+ShelfSpec.Anchor(Market::FurnitureAnchor::Right);
        Floor.ImpactPoint=FixedAnchor-FRotator(0.,Yaw,0.).RotateVector(ShelfSpec.Anchor(Market::FurnitureAnchor::Left));
        TestTrue(TEXT("Actual rotated side anchor reaches its neighbor before the pivot aligns"),
            Shelf->EvaluatePlacement(Floor,Yaw,Candidate,Reason) && Candidate.Location.Equals(FVector(200.,143.,0.),.01) &&
            FMath::IsNearlyZero(Candidate.Yaw));
    }
    Floor.ImpactPoint=FVector(286.,-101.,0.);
    TestTrue(TEXT("Back-to-back alignment captures a whole rotation step with no visible gap"),
        Shelf->EvaluatePlacement(Floor,165.,Candidate,Reason) && Candidate.Location.Equals(FVector(275.,-100.,0.),.01) &&
        FMath::IsNearlyEqual(FMath::Abs(Candidate.Yaw),180.));
    Floor.ImpactPoint=FVector(200.,141.,0.);
    TestTrue(TEXT("Lateral fit tolerates two cm of bounding-box overlap"),
        Shelf->EvaluatePlacement(Floor,0.,Candidate,Reason,false));
    Floor.ImpactPoint.Y-=1.;
    TestFalse(TEXT("Three cm of intersection blocks placement"),Shelf->EvaluatePlacement(Floor,0.,Candidate,Reason,false));
    const FMarketFurniturePose Origin{{0.,0.,0.},0.,false};
    const auto Till=Market::Footprint(Market::Furniture::Checkout,Origin,true);
    TestTrue(TEXT("Queue clearance extends toward local positive X only"),Till.TouchesWalker({125.,0.,0.},10.) &&
        !Till.TouchesWalker({-125.,0.,0.},10.));
    TestFalse(TEXT("Packed item cannot straddle the sidewalk edge"),
        Market::FitsFurnitureZone(Market::Furniture::Checkout,{{-1150.,0.,0.},0.,true}));
    return true;
}
#endif
