#include "MarketFixture.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "MarketOakDisplays.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketReassortShelfVisuals, "MarketEmpire.Reassort.ShelfVisuals", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketReassortShelfVisuals::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Transient game world"),W)) return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    for(const bool bCold:{false,true})
    {
        auto* F=W->SpawnActor<AMarketFixture>(FVector(250,bCold?234:-20,0),FRotator(0,40,0));
        if(!TestNotNull(TEXT("Dry or cold store fixture"),F)) return false;
        auto* Sign=FindObjectFast<UTextRenderComponent>(F,TEXT("Sign"));
        if(!TestNotNull(TEXT("Fixture sign"),Sign)) return false;
        TestTrue(TEXT("Order sign has a localization key"), FTextInspector::GetKey(Sign->Text).IsSet());
        F->ConfigureStation(static_cast<int32>(bCold?EMarketStation::Chiller:EMarketStation::Shelf));
        TestTrue(TEXT("Unused shelf sign cooks as empty text"), Sign->Text.IsEmpty() && !Sign->Text.IsInitializedFromString());
        auto* Preview=FindObjectFast<UTextRenderComponent>(F,TEXT("ShelfPrice_00"));
        if(!TestNotNull(TEXT("Initial shelf price card"),Preview)) return false;
        TestTrue(TEXT("Shelf preview has a localization key"), FTextInspector::GetKey(Preview->Text).IsSet());
        TestTrue(TEXT("Storage accepts only its own SKU"),F->Accepts(bCold)&&!F->Accepts(!bCold));
        F->SetDeckStock({0,0,9,0},24);
        TArray<UInstancedStaticMeshComponent*> Instances; F->GetComponents(Instances);
        UInstancedStaticMeshComponent* Products=nullptr;
        for(auto* C:Instances) if(C->GetInstanceCount() && C->GetName().StartsWith(TEXT("Articles_")))
        {
            TestNull(TEXT("Only one instance group populated"),Products);
            Products=C;
        }
        if(!TestNotNull(TEXT("Products on requested shelf"),Products)) return false;
        const FString NativeName = bCold ? Market::Definition(Market::Product::Cola).Mesh : TEXT("SM_ME_Cereales");
        const bool bSplit = Products->GetStaticMesh()->GetName() == NativeName + TEXT("_CorpsRayon");
        TestTrue(TEXT("Native SKU matches the fixture"),(bCold && bSplit) || Products->GetStaticMesh()->GetName() == NativeName);
        auto* Liquid = FindObjectFast<UInstancedStaticMeshComponent>(F, TEXT("Optique_0_LiquideRayon"));
        if (bSplit)
        {
            if (!TestNotNull(TEXT("Separate liquid ISM"), Liquid)) return false;
            TestEqual(TEXT("One visual liquid per logical bottle"), Liquid->GetInstanceCount(), 9);
            TestEqual(TEXT("Liquid draws before PET"), Liquid->TranslucencySortPriority, -1);
            TestEqual(TEXT("PET priority"), Products->TranslucencySortPriority, 0);
        }
        TestEqual(TEXT("Only allocated articles appear"),Products->GetInstanceCount(),9);
        for(int32 I=0;I<9;++I)
        {
            FTransform Item;
            if(TestTrue(TEXT("Item exists"),Products->GetInstanceTransform(I,Item,true)))
            {
                if (bSplit)
                {
                    FTransform Layer;
                    TestTrue(TEXT("Matching world-space liquid pose"), Liquid->GetInstanceTransform(I, Layer, true) && Layer.Equals(Item));
                }
                const auto Center=Item.TransformPosition(Products->GetStaticMesh()->GetBounds().Origin);
                TestTrue(TEXT("Visual and player target agree"),Center.Equals(F->PlacementTarget(2,I),.03));
                TestEqual(TEXT("The real item positions resolve to the aimed deck"),F->DeckAt(Center),2);
            }
        }
        const auto Local=[&](int32 I){return F->GetActorTransform().InverseTransformPosition(F->PlacementTarget(2,I));};
        TestTrue(TEXT("Three physical depths"),Local(0).X<Local(4).X&&Local(4).X<Local(8).X);
        F->SetUnitSalePrice(180);
        TArray<UTextRenderComponent*> Labels; F->GetComponents(Labels);
        int32 Cards=0;
        for(const auto* Label:Labels)
        {
            if(!Label->GetName().StartsWith(TEXT("ShelfPrice_"))||!Label->IsVisible()) continue;
            const auto Price=Label->Text.ToString();
            TestTrue(TEXT("Label has SKU and actual price"),Price.StartsWith(bCold?TEXT("COLA 50 cl"):TEXT("CÉRÉALES"))&&Price.EndsWith(TEXT("1,80 EUR")));
            ++Cards;
        }
        TestEqual(TEXT("Four tags on each of four decks"),Cards,16);
        if (bSplit)
        {
            F->SetDeckStock({0,0,1,0},24);
            TestEqual(TEXT("One primary after restock"), Products->GetInstanceCount(), 1);
            TestEqual(TEXT("No stale layer after restock"), Liquid->GetInstanceCount(), 1);
        }
        TArray<Market::ShelfSlot> Stock; Stock.SetNum(Market::SlotsPerFixture);
        for (auto SKU : Market::Catalog)
            if (F->Compatible(SKU)) Stock[Market::Index(SKU)].AssignedProductID = static_cast<int32>(SKU);
        F->DisplaySlots(Stock,Market::Ledger{});
        auto* Paper = FindObjectFast<UInstancedStaticMeshComponent>(F,TEXT("ShelfPriceCards"));
        if (!TestNotNull(TEXT("Cartes papier"),Paper) || !Paper->GetStaticMesh()) return false;
        int32 CardIndex = 0;
        for (auto SKU : Market::Catalog)
        {
            if (!F->Compatible(SKU)) continue;
            const auto Index = Market::Index(SKU);
            auto* Tag = FindObjectFast<UTextRenderComponent>(F,*FString::Printf(TEXT("ShelfPrice_%02d"),int32(Index)));
            FTransform Card;
            if (!TestNotNull(TEXT("Étiquette du produit"),Tag) || !Paper->GetInstanceTransform(CardIndex++, Card)) return false;
            const FVector Size = Tag->GetTextLocalSize();
            const FVector PaperSize = Paper->GetStaticMesh()->GetBoundingBox().GetSize()*Card.GetScale3D();
            TestTrue(FString::Printf(TEXT("Texte du SKU %d dans le papier avec marge"),int32(Index)),
                Tag->IsVisible() && Size.Y>0. && Size.Z>0. && Size.Y<=PaperSize.Y-2.49 && Size.Z<=PaperSize.Z-1.19);
            const FVector Edge = F->GetActorTransform().TransformPosition(Tag->GetRelativeLocation()+FVector(0,PaperSize.Y*.5-.2,0));
            TestEqual(TEXT("Bord du papier sélectionnable"), F->PriceTagAt(Edge), int32(Index));
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketShelfOptics, "MarketEmpire.Reassort.OptiqueRayon", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketShelfOptics::RunTest(const FString&)
{
    auto* W = UWorld::CreateWorld(EWorldType::Game, false);
    auto* Mode = IConsoleManager::Get().FindConsoleVariable(TEXT("me.Optics.OpaqueShelfLiquids"));
    auto* RayTracing = IConsoleManager::Get().FindConsoleVariable(TEXT("me.Optics.ShelfSecondaryRayTracing"));
    if (!W || !Mode || !RayTracing) return false;
    const int32 SavedMode = Mode->GetInt();
    const int32 SavedRayTracing = RayTracing->GetInt();
    ON_SCOPE_EXIT
    {
        Mode->SetWithCurrentPriority(SavedMode);
        RayTracing->SetWithCurrentPriority(SavedRayTracing);
        IConsoleManager::Get().CallAllConsoleVariableSinks();
        W->DestroyWorld(false);
    };
    auto* Shelf = W->SpawnActor<AMarketFixture>();
    auto* Fridge = W->SpawnActor<AMarketFixture>();
    if (!Shelf || !Fridge) return false;
    Shelf->ConfigureStation(int32(EMarketStation::Shelf));
    Fridge->ConfigureStation(int32(EMarketStation::Chiller));
    for (int32 Module = 0; Module < 2; ++Module)
    {
        const FName BodyName(*FString::Printf(TEXT("Piece_%02d"),Module));
        for (auto* Fixture : {Shelf,Fridge})
        {
            auto* Body = FindObjectFast<UStaticMeshComponent>(Fixture,BodyName);
            if (!Body || !TestNotNull(TEXT("Module noir et chêne en rayon"),Body->GetStaticMesh().Get())) return false;
            TestEqual(TEXT("Référence du meuble de vente"),Body->GetStaticMesh()->GetFName(),
                FName(Fixture==Shelf?TEXT("SM_NB_Gondole"):TEXT("SM_NB_Frigo")));
        }
        for (int32 Leaf = 0; Leaf < 2; ++Leaf)
        {
            const FName PanelName(*FString::Printf(TEXT("ColdDoor_%d_%d"),Module,Leaf));
            auto* GlassPanel = FindObjectFast<UStaticMeshComponent>(Fridge, PanelName);
            if (!GlassPanel || !TestNotNull(TEXT("Maillage du vantail"), GlassPanel->GetStaticMesh().Get())) return false;
            TestEqual(TEXT("Vantail comprenant sa vitre, son cadre et sa poignée"),GlassPanel->GetStaticMesh()->GetFName(),
                FName(Leaf==0?TEXT("SM_NB_FrigoPorteYNeg"):TEXT("SM_NB_FrigoPorteYPos")));
            int32 GlassSlots=0;
            for(int32 Index=0;Index<GlassPanel->GetNumMaterials();++Index)
                if(const auto* Drawn=GlassPanel->GetMaterial(Index); Drawn && Drawn->GetFName()==TEXT("MI_ME_Optique_VitreFrigo"))
                    ++GlassSlots;
            TestEqual(TEXT("Une seule section optique par vantail"),GlassSlots,1);
        }
    }
    Fridge->ToggleColdDoors();
    Fridge->Tick(1.f);
    TestTrue(TEXT("L'ouverture des deux modules autorise le réassort"),Fridge->HasColdAccess());
    for(int32 Module=0;Module<2;++Module)
        for(int32 Leaf=0;Leaf<2;++Leaf)
        {
            const FName Name(*FString::Printf(TEXT("ColdDoor_%d_%d"),Module,Leaf));
            const auto* Door=FindObjectFast<UStaticMeshComponent>(Fridge,Name);
            TestTrue(TEXT("Chaque vantail pivote sur sa charnière vers l'allée"),
                Door->GetRelativeRotation().Equals(FRotator(0.,180.+(Leaf?73.:-73.),0.),.1));
        }
    Fridge->ToggleColdDoors();
    Fridge->Tick(1.f);
    TestFalse(TEXT("Le frigo refermé protège son stock"),Fridge->HasColdAccess());
    Market::Ledger Ledger;
    for (const auto SKU : Market::Catalog)
    {
        if (SKU == Market::Product::Cereals) continue;
        const auto Def = Market::Definition(SKU);
        auto* Fixture = Def.StorageType == Market::Storage::Shelf ? Shelf : Fridge;
        TArray<Market::ShelfSlot> Stock;
        Stock.SetNum(Market::SlotsPerFixture);
        Stock[0] = {int32(SKU), 2};
        Fixture->DisplaySlots(Stock, Ledger);
        const int32 Group = SKU == Market::Product::Cola ? 0 : int32(SKU) + 2;
        const FName BodyName(*FString::Printf(TEXT("Articles_%d"), Group));
        auto* Body = FindObjectFast<UInstancedStaticMeshComponent>(Fixture, BodyName);
        if (!TestNotNull(TEXT("Stock primaire"), Body) || !TestNotNull(TEXT("Corps visible"), Body->GetStaticMesh().Get())) return false;
        TestEqual(TEXT("Corps du SKU"), Body->GetStaticMesh()->GetName(), FString(Def.Mesh) + TEXT("_CorpsRayon"));
        TestEqual(TEXT("Deux unités de stock"), Body->GetInstanceCount(), 2);
        TestEqual(TEXT("Priorité du PET"), Body->TranslucencySortPriority, 0);
        const bool bIncludeLayers = SKU != Market::Product::EauSourcePack6;
        RayTracing->SetWithCurrentPriority(int32(bIncludeLayers));
        IConsoleManager::Get().CallAllConsoleVariableSinks();
        TestTrue(TEXT("Le corps du produit reste visible aux rayons"), bool(Body->bVisibleInRayTracing));
        const bool bPack = SKU == Market::Product::EauSourcePack6 || SKU == Market::Product::EauMineralePack6;
        const TCHAR* Layers[] = {TEXT("LiquideRayon"), TEXT("FilmRayon"), TEXT("PoigneeRayon")};
        const int32 Priorities[] = {-1, 1, 2};
        for (int32 I = 0; I < (bPack ? 3 : 1); ++I)
        {
            const FName LayerName(*FString::Printf(TEXT("Optique_%d_%s"), Group, Layers[I]));
            auto* Layer = FindObjectFast<UInstancedStaticMeshComponent>(Fixture, LayerName);
            if (!TestNotNull(TEXT("Couche optique du meuble"), Layer)) return false;
            TestEqual(TEXT("Deux instances de couche"), Layer->GetInstanceCount(), 2);
            TestEqual(TEXT("Priorité de couche"), Layer->TranslucencySortPriority, Priorities[I]);
            TestEqual(TEXT("CVar appliquée aux couches en place"), bool(Layer->bVisibleInRayTracing), bIncludeLayers);
            TestTrue(TEXT("Couche visible dans la passe principale"), Layer->bRenderInMainPass && Layer->IsVisible());
            FTransform Unit, Part;
            TestTrue(TEXT("Même pose pour la deuxième unité"),
                Body->GetInstanceTransform(1, Unit, true) && Layer->GetInstanceTransform(1, Part, true) && Unit.Equals(Part));
            if (I != 0) continue;
            const bool bDark = SKU == Market::Product::Cola || SKU == Market::Product::Orange || SKU == Market::Product::ThePeche;
            for (int32 Variant : {1, 0})
            {
                Mode->SetWithCurrentPriority(Variant);
                Fixture->RefreshShelfOptics();
                auto* Drawn = Layer->GetMaterial(0);
                if (!TestNotNull(TEXT("Matériau liquide du meuble"), Drawn)) return false;
                TestTrue(TEXT("Variante limitée aux trois SKU foncés"),
                    Drawn->GetBlendMode() == (Variant && bDark ? BLEND_Opaque : BLEND_Translucent));
                TestTrue(TEXT("Référence liquide toujours réfractive"),
                    Layer->GetStaticMesh()->GetMaterial(0)->GetBlendMode() == BLEND_Translucent);
            }
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketProduceStandClearance, "MarketEmpire.Furniture.ProduceStandClearance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketProduceStandClearance::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Monde de reprise"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Fridge = World->SpawnActor<AMarketFixture>(FVector(500.,355.,0.), FRotator(0.,180.,0.));
    if (!TestNotNull(TEXT("Frigo sauvegardé"), Fridge)) return false;
    Fridge->ConfigureStation(static_cast<int32>(EMarketStation::Chiller));
    // Its doors open into the preferred stand location at (615, 355).
    MarketOakDisplays::PlaceProduceStand(*World);
    int32 StandCount = 0;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("MarketProduceStand"))) continue;
        ++StandCount;
        TestTrue(TEXT("L'étal choisit la seconde place et libère les portes"),
            It->GetActorLocation().Equals(FVector(615.,-355.,0.)));
    }
    TestEqual(TEXT("Un étal installé"), StandCount, 1);
    TestTrue(TEXT("La pose sauvegardée du frigo est conservée"),
        Fridge->GetActorLocation().Equals(FVector(500.,355.,0.)));
    return true;
}
#endif
