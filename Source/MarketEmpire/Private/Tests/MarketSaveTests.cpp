#include "MarketGameMode.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketSaveRecovery, "MarketEmpire.Economy.SaveRecovery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketSaveRecovery::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Disposable world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Mode = World->SpawnActor<AMarketGameMode>();
    if (!TestNotNull(TEXT("Game mode"),Mode)) return false;
    const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestRecovery-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path = FPaths::Combine(Root,TEXT("state.json"));
    const FString Bak = Path+TEXT(".bak");
    ON_SCOPE_EXIT
    {
        for (const FString& File : {Path,Bak,Path+TEXT(".tmp"),Bak+TEXT(".tmp")}) IFileManager::Get().Delete(*File);
        IFileManager::Get().DeleteDirectory(*Root);
    };
    if (!TestTrue(TEXT("Initial write"),Mode->SaveSessionAt(Path))) return false;
    if (!TestTrue(TEXT("Order"),Mode->Ledger.Order()==Market::Result::Ok)) return false;
    if (!TestTrue(TEXT("Second write"),Mode->SaveSessionAt(Path))) return false;
    bool bRecovered = false;
    TestTrue(TEXT("Valid main"),Mode->LoadSessionAt(Path,bRecovered));
    TestFalse(TEXT("Healthy main preferred"),bRecovered);
    TestEqual(TEXT("Order restored"),int64(Mode->Ledger.Get().Orders),int64(1));
    FString BackupBefore, BackupAfter;
    if (!TestTrue(TEXT("Read backup"),FFileHelper::LoadFileToString(BackupBefore,*Bak))) return false;
    if (!TestTrue(TEXT("Corrupt main"),FFileHelper::SaveStringToFile(TEXT("{broken"),*Path))) return false;
    TestTrue(TEXT("Recover backup"),Mode->LoadSessionAt(Path,bRecovered));
    TestTrue(TEXT("Recovery reported"),bRecovered);
    TestEqual(TEXT("Known good state"),int64(Mode->Ledger.Get().Orders),int64(0));
    if (!TestTrue(TEXT("Rewrite without transaction"),Mode->SaveSessionAt(Path))) return false;
    TestTrue(TEXT("Backup still readable"),FFileHelper::LoadFileToString(BackupAfter,*Bak));
    TestEqual(TEXT("Good backup not replaced by corrupt main"),BackupAfter,BackupBefore);
    TestTrue(TEXT("Repaired main"),Mode->LoadSessionAt(Path,bRecovered));
    TestFalse(TEXT("Repaired main no fallback"),bRecovered);
    TestTrue(TEXT("Remove main"),IFileManager::Get().Delete(*Path));
    TestTrue(TEXT("Backup only"),Mode->LoadSessionAt(Path,bRecovered) && bRecovered);
    TestTrue(TEXT("Corrupt backup"),FFileHelper::SaveStringToFile(TEXT("{broken"),*Bak));
    TestFalse(TEXT("No usable save"),Mode->LoadSessionAt(Path,bRecovered));
    TestFalse(TEXT("Double failure not reported as recovery"),bRecovered);
    Market::Rules UpgradedRules;
    UpgradedRules.BaseCapacity=24; UpgradedRules.ExpandedCapacity=48;
    Mode->Ledger=Market::Ledger(UpgradedRules);
    const FString Legacy=TEXT("{\"schema\":1,\"cash\":2160,\"orders\":1,\"pending\":0,\"carried\":4,\"shelf\":6,\"sold\":2,\"upgraded\":false,\"initialCash\":3000,\"packSize\":12,\"packCost\":1200,\"unitPrice\":180,\"baseCapacity\":12,\"expandedCapacity\":24,\"upgradeCost\":2500}");
    if(!TestTrue(TEXT("Legacy save with old capacities"),FFileHelper::SaveStringToFile(Legacy,*Path)
        && Mode->LoadSessionAt(Path,bRecovered))) return false;
    TestTrue(TEXT("Legacy stock unchanged and assigned to cereals"),!bRecovered && Mode->Ledger.Get().Cash==2160
        && Mode->Ledger.Get().Carried==4 && Mode->Ledger.Get().Shelf==6 && Mode->Ledger.Get().ColaShelf==0 && Mode->DeckStock(Market::Product::Cereals,1)==6);
    TestTrue(TEXT("Drop legacy cereal carton"),Mode->Ledger.Drop()==Market::Result::Ok);
    Mode->DroppedLocation=FVector(10,-15,1); Mode->DroppedYaw=90.f;
    for(int32 I=0;I<Market::Lanes;++I)
    {
        Mode->PhysicalStock.Items[3*Market::Lanes+I]=Mode->PhysicalStock.Items[Market::Lanes+I];
        Mode->PhysicalStock.Items[Market::Lanes+I]={};
    }
    Mode->PhysicalStock.Items[0]={int32(Market::Product::Cereals),0};
    TestTrue(TEXT("Variable price"),Mode->Ledger.SetPrice(Market::Product::Cereals,215));
    if(!TestTrue(TEXT("Persist grounded carton, schema 4"),Mode->SaveSessionAt(Path))) return false;
    Mode->DroppedLocation=FVector::ZeroVector; Mode->DroppedYaw=0.f;
    Mode->Ledger.Reset();
    TestTrue(TEXT("Ground position and stock survive reload"),Mode->LoadSessionAt(Path,bRecovered) && !bRecovered
        && Mode->Ledger.Get().Dropped==4 && Mode->Ledger.Get().Carried==0
        && Mode->DroppedLocation.Equals(FVector(10,-15,1),.01) && Mode->DroppedYaw==90.f
        && Mode->DeckStock(Market::Product::Cereals,3)==6 && Mode->DeckStock(Market::Product::Cereals,1)==0
        && Mode->PhysicalStock.Items[0].Assigned() && Mode->PhysicalStock.Items[0].Count==0
        && Mode->Ledger.Price(Market::Product::Cereals)==215 && Mode->Ledger.Get().GrossSales==360);
    TestTrue(TEXT("Ground reload keeps one owner"),Mode->Ledger.PickupDropped()==Market::Result::Ok
        && Mode->Ledger.Get().Carried==4 && Mode->Ledger.Get().Dropped==0);

    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    for(auto SKU:{Market::Product::Orange,Market::Product::CitronVert})
    {
        const int32 At=Market::SlotsPerFixture+int32(SKU)-2;
        TestTrue(TEXT("Order and receive each added SKU"),Mode->Ledger.Order(SKU)==Market::Result::Ok&&Mode->Ledger.Pickup()==Market::Result::Ok);
        TestTrue(TEXT("Restock each SKU independently"),Mode->Ledger.RestockOne()==Market::Result::Ok
            &&Mode->PhysicalStock.Items[At].Place(SKU,AMarketFixture::SlotCapacity(SKU)));
        TestTrue(TEXT("Set distinct price"),Mode->Ledger.SetPrice(SKU,190+int32(SKU)*10));
        if(SKU==Market::Product::Orange) while(Mode->Ledger.Get().Carried)
        {
            TestTrue(TEXT("Place orange in its own slot"),Mode->Ledger.RestockOne()==Market::Result::Ok
                &&Mode->PhysicalStock.Items[At].Place(SKU,AMarketFixture::SlotCapacity(SKU)));
        }
    }
    const auto SellOrange=Mode->Ledger.Sell(Market::Product::Orange);
    TestTrue(TEXT("Sale changes only the correct soda"),SellOrange==Market::Result::Ok&&Mode->Ledger.Get().GrossSales==210);
    --Mode->PhysicalStock.Items[Market::SlotsPerFixture].Count;
    const int32 EmptyTag=Market::SlotsPerFixture+2;
    Mode->PhysicalStock.Items[EmptyTag]={int32(Market::Product::Orange),0};
    if(!TestTrue(TEXT("Save distinct variants"),Mode->SaveSessionAt(Path))) return false;
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    TestTrue(TEXT("Roundtrip both additional SKUs and actual sale"),Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered
        && Mode->Ledger.Get().CarriedProduct==Market::Product::CitronVert && Mode->Ledger.Get().Carried==11
        && Mode->Ledger.ShelfCount(Market::Product::Orange)==11 && Mode->Ledger.ShelfCount(Market::Product::CitronVert)==1
        && Mode->Ledger.Price(Market::Product::Orange)==210 && Mode->Ledger.Price(Market::Product::CitronVert)==220
        && Mode->Ledger.Get().GrossSales==210);
    FString CurrentText;
    TSharedPtr<FJsonObject> Previous;
    if(!TestTrue(TEXT("Read saved layout for v5 migration fixture"),FFileHelper::LoadFileToString(CurrentText,*Path)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(CurrentText),Previous)&&Previous.IsValid())) return false;
    auto Four=Previous->GetArrayField(TEXT("additionalProducts"));
    Four.SetNum(2);
    Previous->SetArrayField(TEXT("additionalProducts"),Four);
    Previous->SetNumberField(TEXT("schema"),5);
    FString V5;
    if(!TestTrue(TEXT("Recreate four-product save"),FJsonSerializer::Serialize(Previous,TJsonWriterFactory<>::Create(&V5))
        && FFileHelper::SaveStringToFile(V5,*Path))) return false;
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    if(!TestTrue(TEXT("Load four-product save without fallback"),Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered)) return false;
    const auto& Restored=Mode->Ledger.Get();
    TestTrue(TEXT("Previous stocks, price and partially filled carton preserved"),
        Mode->Ledger.ShelfCount(Market::Product::Orange)==11 && Mode->Ledger.ShelfCount(Market::Product::CitronVert)==1
        && Restored.CarriedProduct==Market::Product::CitronVert && Restored.Carried==11
        && Mode->Ledger.Price(Market::Product::Orange)==210 && Mode->Ledger.Price(Market::Product::CitronVert)==220);
    auto& Label=Mode->PhysicalStock.Items[EmptyTag];
    TestTrue(TEXT("Existing empty slot rejects a new same-storage SKU before explicit removal"),
        Label.AssignedProductID==int32(Market::Product::Orange)&&Label.Count==0
        && !Label.Place(Market::Product::ThePeche,12));
    TestTrue(TEXT("Reassign only after explicit removal"),Label.RemoveLabel()&&Label.Place(Market::Product::ThePeche,12));
    TestTrue(TEXT("Legacy price still governs the next sale"),Mode->Ledger.Sell(Market::Product::Orange)==Market::Result::Ok
        && Mode->Ledger.Get().GrossSales==420);
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    const auto SKU=Market::Product::ThePeche;
    const int32 At=Market::SlotsPerFixture;
    if(!TestTrue(TEXT("Fill chilled slot with new SKU"),Mode->Ledger.Order(SKU)==Market::Result::Ok
        && Mode->Ledger.Pickup()==Market::Result::Ok&&Mode->Ledger.Restock()==Market::Result::Ok)) return false;
    Mode->PhysicalStock.Items[At]={int32(SKU),int32(Mode->Ledger.ShelfCount(SKU))};
    TestTrue(TEXT("Keep empty physical carton in schema 7"),
        Mode->Ledger.Drop()==Market::Result::Ok && Mode->SaveSessionAt(Path));
    TestTrue(TEXT("Empty carton and chilled stock survive, without fallback"),
        Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered&&Mode->Ledger.Get().EmptyDroppedCarton
        &&Mode->Ledger.Get().Dropped==0&&Mode->Ledger.ShelfCount(SKU)==12);
    FString V7Text;
    TSharedPtr<FJsonObject> V7;
    if(!TestTrue(TEXT("Read v8 layout for pre-pack migration"),FFileHelper::LoadFileToString(V7Text,*Path)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(V7Text),V7)&&V7.IsValid())) return false;
    auto Seven=V7->GetArrayField(TEXT("additionalProducts"));
    Seven.SetNum(5);
    V7->SetArrayField(TEXT("additionalProducts"),Seven);
    V7->SetNumberField(TEXT("schema"),7);
    FString V7Fixture;
    if(!TestTrue(TEXT("Read seven-product saves without charging for the new SKU"),
        FJsonSerializer::Serialize(V7,TJsonWriterFactory<>::Create(&V7Fixture))
        && FFileHelper::SaveStringToFile(V7Fixture,*Path)&&Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered
        && Mode->Ledger.Get().EmptyDroppedCarton && Mode->Ledger.Get().Cash==1800)) return false;
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    const auto Pack=Market::Product::EauSourcePack6;
    if(!TestTrue(TEXT("Buy one ambient six-pack at its own cost"),Mode->Ledger.Order(Pack)==Market::Result::Ok
        && Mode->Ledger.Get().Pending==1 && Mode->Ledger.Get().Cash==2760
        && Mode->Ledger.Pickup()==Market::Result::Ok&&Mode->Ledger.RestockOne()==Market::Result::Ok)) return false;
    Mode->PhysicalStock.Items[0]={int32(Pack),1};
    TestTrue(TEXT("Save one pack in dry shelving"),Mode->SaveSessionAt(Path)&&Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered
        && Mode->DeckStock(Pack,0)==1 && Mode->Ledger.Price(Pack)==360 && Mode->Ledger.UnitCost(Pack)==240
        && Mode->Ledger.ShelfCount(Market::Product::EauSource)==0);
    TSharedPtr<FJsonObject> V8;
    FString V8Text;
    if(!TestTrue(TEXT("Read v9 layout for previous pack migration"),FFileHelper::LoadFileToString(V8Text,*Path)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(V8Text),V8)&&V8.IsValid())) return false;
    auto Eight=V8->GetArrayField(TEXT("additionalProducts"));
    Eight.SetNum(6);
    V8->SetArrayField(TEXT("additionalProducts"),Eight);
    V8->SetNumberField(TEXT("schema"),8);
    FString V8Fixture;
    if(!TestTrue(TEXT("Existing spring six-pack and its cash survive v8 migration"),
        FJsonSerializer::Serialize(V8,TJsonWriterFactory<>::Create(&V8Fixture))&&FFileHelper::SaveStringToFile(V8Fixture,*Path)
        && Mode->LoadSessionAt(Path,bRecovered)&&!bRecovered&&Mode->Ledger.ShelfCount(Pack)==1&&Mode->Ledger.Get().Cash==2760
        && Mode->Ledger.ShelfCount(Market::Product::EauMineralePack6)==0)) return false;
    TestTrue(TEXT("Sell pack as one unit, not six single bottles"),
        Mode->Ledger.Sell(Pack)==Market::Result::Ok && Mode->Ledger.Get().Sold==1 && Mode->Ledger.Get().Cash==3120
        && Market::Ledger(UpgradedRules).Restore(Mode->Ledger.Get()));
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    TestTrue(TEXT("Save and reload three mixed parcel orders in schema 10"),
        Mode->Ledger.Order(Market::Product::Orange)==Market::Result::Ok
        && Mode->Ledger.Order(Pack)==Market::Result::Ok
        && Mode->Ledger.Order(Market::Product::EauMineralePack6)==Market::Result::Ok
        && Mode->SaveSessionAt(Path) && Mode->LoadSessionAt(Path,bRecovered) && !bRecovered
        && Mode->Ledger.PendingCartons()==3 && Mode->Ledger.Get().PendingProduct==Market::Product::Orange
        && Mode->Ledger.Get().PendingTail[0]==Pack && Mode->Ledger.Get().PendingTail[1]==Market::Product::EauMineralePack6
        && Mode->Ledger.Get().Cash==1320);
    return true;
}
#endif

