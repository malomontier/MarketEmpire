#if WITH_DEV_AUTOMATION_TESTS
#include "MarketGameMode.h"
#include "MarketReserveRack.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketFurnitureLifecycle,"MarketEmpire.Furniture.InstalledInventory",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FMarketFurnitureLifecycle::RunTest(const FString&)
{
    using namespace Market;
    const FString MapPackage=TEXT("/Temp/MarketFurniture_")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT("/StoreV02");
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("StoreV02")),CreatePackage(*MapPackage));
    if(!TestNotNull(TEXT("Transient store"),W)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    ON_SCOPE_EXIT
    {
        W->DestroyWorld(false);
        GEngine->DestroyWorldContext(W);
    };
    auto* M=W->SpawnActor<AMarketGameMode>();
    if(!TestNotNull(TEXT("Mode"),M)) return false;
    if(!TestTrue(TEXT("Fixture runs in a store map"),M->IsStore())) return false;
    const auto Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestFurniture-")+FGuid::NewGuid().ToString());
    const auto Path=FPaths::Combine(Folder,TEXT("state.json"));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Folder,false,true); };
    Rules Budget; Budget.InitialCash=25000;
    M->Ledger=Ledger(Budget);
    const FurnitureContents Equipment={2,0,0,1,1};
    if(!TestTrue(TEXT("Invoice includes two separate shelves, one till and one rack"),
        M->Ledger.OrderBatch({},Equipment,20)==Result::Ok)) return false;
    for(const auto At:{FVector(-80.,80.,0.),FVector(190.,80.,0.),FVector(-145.,-431.,0.),FVector(-380.,260.,0.)})
    {
        Furniture Kind;
        const size_t ChosenIndex=M->Ledger.PendingFurniture()==2?1:0;
        if(!M->Ledger.ReceiveFurniture(Kind,ChosenIndex)) return false;
        M->PhysicalStock.Purchased.Add({Kind,{At,Kind==Furniture::ReserveRack?-90.:0.,false}});
        M->PhysicalStock.Items.AddDefaulted(SlotsPerFixture);
    }
    const auto SKU=Product::Cereals;
    const int32 First=StorageCount*SlotsPerFixture, Second=First+SlotsPerFixture;
    if(!TestTrue(TEXT("Each purchased shelf owns its own cells"),
        M->Ledger.Order(SKU)==Result::Ok && M->Ledger.Pickup()==Result::Ok &&
        M->Ledger.RestockOne(true)==Result::Ok && M->PhysicalStock.Items[First].Place(SKU,12) &&
        M->Ledger.RestockOne(true)==Result::Ok && M->PhysicalStock.Items[Second+1].Place(SKU,12) &&
        M->Ledger.StoreBox(ReserveBays+1))) return false;
    M->PhysicalStock.Items[Second+2]={int32(SKU),0};
    if(!TestTrue(TEXT("Save both displays, rack stock and till"),M->SaveSessionAt(Path) && M->SaveSessionAt(Path))) return false;
    bool Recovered=false;
    const auto Cash=M->Ledger.Get().Cash;
    M->PhysicalStock={};
    if(!TestTrue(TEXT("Reload succeeds"),M->LoadSessionAt(Path,Recovered))) return false;
    TestFalse(TEXT("Healthy primary save does not require the backup"),Recovered);
    TestEqual(TEXT("Reload retains the cash balance"),M->Ledger.Get().Cash,Cash);
    if(!TestEqual(TEXT("Reload creates one actor for each received fixture"),M->Installed.Num(),4)) return false;
    auto* A=M->Installed[0].Get(); auto* B=M->Installed[1].Get();
    auto* Rack=Cast<AMarketReserveRack>(M->Installed[2].Get());
    if(!TestTrue(TEXT("The same SKU can occupy either newly purchased shelf"),A && B && A!=B &&
        M->SlotIndex(*A,0)==First && M->SlotIndex(*B,1)==Second+1 && M->DisplayedStock(SKU)==2 &&
        M->DeckStock(SKU,0)==2 && M->ProductAt(*B,2).IsSet() && !M->ProductAt(*A,2).IsSet())) return false;
    TestTrue(TEXT("Purchased rack holds the remaining ten units in its own bay"),
        Rack && M->GlobalReserveBay(*Rack,1)==ReserveBays+1 && M->RackForBay(ReserveBays+1)==Rack &&
        M->Ledger.Get().Reserve.Bays[ReserveBays+1].Boxes[0]==10);
    TestTrue(TEXT("Purchased till is eligible after reload"),
        IsValid(M->Installed[3].Get()) && M->ShortestQueue()==M->Installed[3].Get());
    TestNull(TEXT("An unknown customer has no assigned counter"),M->TillFor(1));
    FString Data;
    TSharedPtr<FJsonObject> Json;
    if(!FFileHelper::LoadFileToString(Data,*Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data),Json)) return false;
    auto Records=Json->GetArrayField(TEXT("purchasedFurniture"));
    Records.RemoveAt(0); Json->SetArrayField(TEXT("purchasedFurniture"),Records);
    Data.Reset();
    if(!FJsonSerializer::Serialize(Json.ToSharedRef(),TJsonWriterFactory<>::Create(&Data)) || !FFileHelper::SaveStringToFile(Data,*Path)) return false;
    TestTrue(TEXT("A missing paid fixture restores the complete backup exactly once"),M->LoadSessionAt(Path,Recovered) && Recovered &&
        M->Installed.Num()==4 && M->DisplayedStock(SKU)==2 && M->Ledger.Get().Cash==Cash);
    return true;
}
#endif
