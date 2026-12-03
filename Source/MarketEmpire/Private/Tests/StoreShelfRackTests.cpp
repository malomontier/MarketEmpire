#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "StoreShelfRack.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
FVector LocalItem(const AStoreShelfRack& Rack, int32 Index)
{
    FTransform Transform;
    return Rack.ProductISM->GetInstanceTransform(Index, Transform) ? Transform.GetLocation() : FVector(MAX_dbl);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoreShelfGrid, "MarketEmpire.Checkout.Rack.Grid",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoreShelfGrid::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Rack = World->SpawnActor<AStoreShelfRack>(FVector(80, 260, 15), FRotator(0, 90, 0));
    if (!Rack) return false;
    TestTrue(TEXT("La racine porte le meuble"), Rack->GetRootComponent() == Rack->RackBaseMesh);
    TArray<UInstancedStaticMeshComponent*> Components;
    Rack->GetComponents(Components);
    TestTrue(TEXT("Un seul ISM sans collision ni influence sur la navigation"), Components.Num() == 1 &&
        Rack->ProductISM->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Rack->ProductISM->CanEverAffectNavigation());
    TestTrue(TEXT("Point client devant le meuble tourné"), Rack->GetCustomerStandLocation().Equals(FVector(80, 335, 15), .01));
    const TArray<float> Heights = {12.f, 59.f};
    auto Fill = [&](int32 Limit) { Rack->PopulateShelfGrid(Heights, {-8,-4}, {8,4}, {8,4}, Limit); };
    Fill(18);
    TestEqual(TEXT("Pas de visuel sans maillage"), Rack->GetAvailableStock(), 0);
    Rack->AssignedProduct.ProductMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Rack->AssignedProduct.ProductID = 29;
    Rack->AssignedProduct.DisplayName = FText::FromString(TEXT("Café"));
    Fill(10);
    TestEqual(TEXT("Plafond de remplissage"), Rack->GetAvailableStock(), 10);
    TestTrue(TEXT("Grille locale alignée par colonne et profondeur avant le niveau suivant"),
        LocalItem(*Rack, 0).Equals(FVector(-8,-4,12)) && LocalItem(*Rack, 2).Equals(FVector(-8,4,12)) &&
        LocalItem(*Rack, 3).Equals(FVector(0,-4,12)) && LocalItem(*Rack, 6).Equals(FVector(8,-4,12)) &&
        LocalItem(*Rack, 9).Equals(FVector(-8,-4,59)));
    Fill(100);
    TestEqual(TEXT("Une régénération respecte la capacité géométrique"), Rack->GetAvailableStock(), 18);
    TestTrue(TEXT("La dernière instance est côté allée +X"), LocalItem(*Rack, 17).Equals(FVector(8,4,59)));
    FCheckoutProductData First, Second;
    TestTrue(TEXT("Première prise à 1,35"), Rack->TryTakeOneProduct(First) && First.FrozenPriceCents == 135);
    Rack->CurrentPlayerPriceCents = 249;
    TestTrue(TEXT("La seconde prise fige son propre prix"), Rack->TryTakeOneProduct(Second) && Second.FrozenPriceCents == 249 &&
        First.FrozenPriceCents == 135 && First.ProductID == 29 && First.DisplayName.EqualTo(Rack->AssignedProduct.DisplayName) &&
        First.ProductMesh == Rack->AssignedProduct.ProductMesh && Rack->GetAvailableStock() == 16);
    Rack->CurrentPlayerPriceCents = 0;
    TestFalse(TEXT("Prix impossible refusé"), Rack->TryTakeOneProduct(First));
    TestTrue(TEXT("La prise refusée préserve prix et quantité"), Rack->GetAvailableStock() == 16 && First.FrozenPriceCents == 135);
    Rack->PopulateShelfGrid(Heights, {-8,-4}, {8,4}, {0,4}, 18);
    TestTrue(TEXT("Espacement nul ou rayon vide sans prélèvement"), Rack->GetAvailableStock() == 0 && !Rack->TryTakeOneProduct(First));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoreShelfReservations, "MarketEmpire.Checkout.Rack.Reservations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoreShelfReservations::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Rack = World->SpawnActor<AStoreShelfRack>();
    auto* Other = World->SpawnActor<AStoreShelfRack>();
    if (!Rack || !Other) return false;
    Rack->AssignedProduct.ProductMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    Rack->AssignedProduct.ProductID = 42;
    auto Fill = [&](int32 Limit) { Rack->PopulateShelfGrid({15.f}, {0,0}, {20,0}, {10,10}, Limit); };
    Fill(3);
    FCheckoutProductData First, Second;
    FGuid A, B;
    if (!TestTrue(TEXT("Première réservation"), Rack->TryReserveOneProduct(First, A))) return false;
    Rack->CurrentPlayerPriceCents = 365;
    if (!TestTrue(TEXT("Seconde réservation"), Rack->TryReserveOneProduct(Second, B))) return false;
    TestTrue(TEXT("Deux tickets et prix indépendants"), A.IsValid() && B.IsValid() && A != B && First.FrozenPriceCents == 135 && Second.FrozenPriceCents == 365);
    Rack->AssignedProduct.ProductID = 43;
    Fill(0);
    TestTrue(TEXT("Un changement de référence ne peut écraser les réservations"), Rack->GetAvailableStock() == 1 &&
        Rack->GetStockedProduct().ProductID == 42 && LocalItem(*Rack, 0).Equals(FVector(0,0,15)));
    TestFalse(TEXT("Un autre meuble refuse le ticket"), Other->ReturnReservedProduct(A));
    TestTrue(TEXT("Les deux abandons peuvent arriver dans le désordre"), Rack->ReturnReservedProduct(A) && Rack->ReturnReservedProduct(B));
    TestTrue(TEXT("Les articles regagnent leur place d’origine"), Rack->GetAvailableStock() == 3 &&
        LocalItem(*Rack, 1).Equals(FVector(10,0,15)) && LocalItem(*Rack, 2).Equals(FVector(20,0,15)));
    TestFalse(TEXT("Aucune double restitution"), Rack->ReturnReservedProduct(A));
    TestTrue(TEXT("Vente définitive"), Rack->TryReserveOneProduct(Second, B) && Rack->CommitReservedProduct(B));
    TestTrue(TEXT("Un ticket réglé ne produit plus d’unité"), !Rack->ReturnReservedProduct(B) && !Rack->CommitReservedProduct(B) && Rack->GetAvailableStock() == 2);
    Fill(1);
    TestTrue(TEXT("Réassort libéré après règlement"), Rack->GetAvailableStock() == 1 && Rack->GetStockedProduct().ProductID == 43);
    for (const auto SKU : Market::Catalog)
    {
        TestTrue(TEXT("Capture du véritable produit catalogue au prix accepté"), FCheckoutProductData::TryCaptureCatalog(SKU, 299, First) &&
            First.ProductID == int32(SKU) && First.ProductMesh && !First.DisplayName.IsEmpty() && First.FrozenPriceCents == 299);
    }
    TestFalse(TEXT("Un prix hors plage du ticket ne peut être tronqué"), First.TryFreezePrice(int64(MAX_int32) + 1, Second));
    return true;
}
#endif
