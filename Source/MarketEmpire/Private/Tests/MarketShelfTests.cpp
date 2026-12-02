#include "MarketFixture.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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
        F->ConfigureStation(static_cast<int32>(bCold?EMarketStation::Chiller:EMarketStation::Shelf));
        TestTrue(TEXT("Storage accepts only its own SKU"),F->Accepts(bCold)&&!F->Accepts(!bCold));
        F->SetDeckStock({0,0,9,0},24);
        TArray<UInstancedStaticMeshComponent*> Instances; F->GetComponents(Instances);
        UInstancedStaticMeshComponent* Products=nullptr;
        for(auto* C:Instances) if(C->GetInstanceCount() && C->GetFName()!=TEXT("ShelfPriceCards"))
        {
            TestNull(TEXT("Only one instance group populated"),Products);
            Products=C;
        }
        if(!TestNotNull(TEXT("Products on requested shelf"),Products)) return false;
        TestTrue(TEXT("Native SKU matches the fixture"),Products->GetStaticMesh()->GetFName()==FName(bCold?Market::Definition(Market::Product::Cola).Mesh:TEXT("SM_ME_Cereales")));
        TestEqual(TEXT("Only allocated articles appear"),Products->GetInstanceCount(),9);
        for(int32 I=0;I<9;++I)
        {
            FTransform Item;
            if(TestTrue(TEXT("Item exists"),Products->GetInstanceTransform(I,Item,true)))
            {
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
    }
    return true;
}
#endif
