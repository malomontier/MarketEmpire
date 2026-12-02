#include "MarketGameMode.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketReserveTransfers,"MarketEmpire.Reserve.Transfers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketReserveTransfers::RunTest(const FString& Parameters)
{
    using namespace Market;
    Rules Ruleset;
    Ruleset.InitialCash=12000;
    Ledger Stock(Ruleset);
    auto OrderBox=[&](Product SKU){ return Stock.Order(SKU)==Result::Ok && Stock.Pickup()==Result::Ok; };
    TestTrue(TEXT("Strict threshold"),NeedsRestocking(2,4) && !NeedsRestocking(3,4) && !NeedsRestocking(0,0));
    if(!TestTrue(TEXT("Partially used carton on rack"),OrderBox(Product::Cola) && Stock.RestockOne(true)==Result::Ok && Stock.StoreBox(0))) return false;
    if(!TestTrue(TEXT("A rack cannot mix SKUs"),OrderBox(Product::Cereals) && !Stock.StoreBox(0) && Stock.StoreBox(1))) return false;
    if(!TestTrue(TEXT("Size controls stacking; topmost box retrieved intact"),OrderBox(Product::Cola) && Stock.StoreBox(0) &&
        OrderBox(Product::Cola) && !Stock.StoreBox(0) && Stock.StoreBox(2) && Stock.RetrieveBox(0) &&
        Stock.Get().Carried==12 && Stock.StoreBox(0))) return false;
    TestTrue(TEXT("Large carton occupies a full bay"),OrderBox(Product::EauSourcePack6) && Stock.StoreBox(3) &&
        OrderBox(Product::EauSourcePack6) && !Stock.CanStoreBox(3));
    TestTrue(TEXT("Employee cannot steal from player; one lease at a time"),Stock.EmployeeTakeBox(0) && !Stock.EmployeeTakeBox(1) &&
        !Stock.RetrieveBox(0) && !Stock.EmployeePlaceUnit(Product::Cereals) && Stock.EmployeePlaceUnit(Product::Cola) &&
        Stock.Get().CarriedProduct==Product::EauSourcePack6 && Stock.Get().Carried==1);
    TestTrue(TEXT("Interrupted carton returns to identical stack"),Stock.EmployeeReleaseBox() && Stock.Get().Reserve.Bays[0].Size==2 &&
        Stock.Get().Reserve.Bays[0].Boxes[1]==11);
    Stock.EmployeeTakeBox(0);
    for(int I=0;I<11;++I) TestTrue(TEXT("Unit transfer"),Stock.EmployeePlaceUnit(Product::Cola));
    TestFalse(TEXT("Empty carton cannot add units"),Stock.EmployeePlaceUnit(Product::Cola));
    TestTrue(TEXT("Recycle empty while next carton remains"),Stock.EmployeeReleaseBox() && Stock.Get().Reserve.Bays[0].Size==1 &&
        Stock.Get().Reserve.Bays[0].Boxes[0]==11);
    Ledger Reload(Ruleset);
    TestTrue(TEXT("Unit and cash conservation"),Reload.Restore(Stock.Get(),true) && Reload.ShelfCount(Product::Cola)==13);
    auto Corrupt=Stock.Get();
    ++Corrupt.Reserve.Bays[0].Boxes[0];
    TestFalse(TEXT("Reject a duplicated unit"),Reload.Restore(Corrupt,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketReservePersistence,"MarketEmpire.Reserve.SaveAndRecovery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketReservePersistence::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Test world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Mode=World->SpawnActor<AMarketGameMode>();
    if(!TestNotNull(TEXT("Game mode"),Mode)) return false;
    const FString Root=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestReserve-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path=FPaths::Combine(Root,TEXT("state.json"));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Root,false,true); };
    auto ReadJson=[&]()
    {
        FString Text;
        TSharedPtr<FJsonObject> Json;
        if(FFileHelper::LoadFileToString(Text,*Path)) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json);
        return Json;
    };
    auto WriteJson=[&](TSharedPtr<FJsonObject> Json)
    {
        FString Text;
        return FJsonSerializer::Serialize(Json.ToSharedRef(),TJsonWriterFactory<>::Create(&Text)) && FFileHelper::SaveStringToFile(Text,*Path);
    };
    if(!TestTrue(TEXT("New save"),Mode->SaveSessionAt(Path))) return false;
    auto Json=ReadJson();
    if(!TestTrue(TEXT("Readable JSON"),Json.IsValid())) return false;
    Json->SetNumberField(TEXT("schema"),12);
    for(const TCHAR* Field:{TEXT("reserveBays"),TEXT("employeeBay"),TEXT("employeeUnits"),TEXT("freezerSlots"),TEXT("displayFurniture")})
        Json->RemoveField(Field);
    bool bRecovered=false;
    TestTrue(TEXT("v12 has empty reserve, no employee carton"),WriteJson(Json) && Mode->LoadSessionAt(Path,bRecovered) &&
        !bRecovered && Mode->Ledger.Get().Reserve.EmployeeBay==-1);
    const auto SKU=Market::Product::Cola;
    if(!TestTrue(TEXT("Save in transit"),Mode->Ledger.Order(SKU)==Market::Result::Ok && Mode->Ledger.Pickup()==Market::Result::Ok &&
        Mode->Ledger.StoreBox(2) && Mode->Ledger.EmployeeTakeBox(2) && Mode->SaveSessionAt(Path))) return false;
    if(!TestTrue(TEXT("Save after one transfer"),Mode->Ledger.EmployeePlaceUnit(SKU) &&
        Mode->PhysicalStock.Items[Market::SlotsPerFixture].Place(SKU,AMarketFixture::SlotCapacity(SKU)) && Mode->SaveSessionAt(Path))) return false;
    Mode->Ledger.Reset(); Mode->PhysicalStock={};
    TestTrue(TEXT("Resume both exclusive holders"),Mode->LoadSessionAt(Path,bRecovered) && !bRecovered &&
        Mode->Ledger.Get().Reserve.EmployeeUnits==11 && Mode->Ledger.ShelfCount(SKU)==1 &&
        Mode->Ledger.Get().Reserve.Bays[2].SKU==SKU && Mode->Ledger.Get().Reserve.EmployeeBay==2);
    Json=ReadJson();
    if(!TestTrue(TEXT("Saved reserve JSON"),Json.IsValid())) return false;
    Json->SetNumberField(TEXT("employeeUnits"),12);
    TestTrue(TEXT("Backup restores interrupted job after duplicate stock"),WriteJson(Json) && Mode->LoadSessionAt(Path,bRecovered) &&
        bRecovered && Mode->Ledger.Get().Reserve.EmployeeUnits==12 && Mode->Ledger.ShelfCount(SKU)==0);
    return true;
}
#endif
