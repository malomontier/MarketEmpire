#include "MarketGameMode.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketOptionalFreezer,"MarketEmpire.Storage.OptionalFreezer",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketOptionalFreezer::RunTest(const FString& Parameters)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Test world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Mode=World->SpawnActor<AMarketGameMode>();
    if(!TestNotNull(TEXT("Game mode"),Mode)) return false;
    const FString Root=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestFreezer-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path=FPaths::Combine(Root,TEXT("state.json"));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Root,false,true); };
    TestNull(TEXT("A store can ship without a freezer"),Mode->FixtureFor(Market::Storage::Freezer));
    for(const auto Kind:{EMarketStation::Shelf,EMarketStation::Chiller,EMarketStation::Freezer})
    {
        auto* F=World->SpawnActor<AMarketFixture>();
        if(!TestNotNull(TEXT("Native fixture"),F)) return false;
        F->ConfigureStation(int32(Kind));
        if(!TestTrue(TEXT("Registered display type"),Mode->RegisterFixture(F))) return false;
        const auto Type=*F->StorageType();
        TestTrue(TEXT("Registered lookup"),Mode->FixtureFor(Type)==F);
        for(int I=0;I<Market::SlotsPerFixture;++I)
            TestEqual(TEXT("Slot offset"),Mode->SlotIndex(*F,I),int(Type)*Market::SlotsPerFixture+I);
    }
    for(const auto SKU:Market::Catalog)
        TestFalse(TEXT("Current catalogue has no frozen goods"),Mode->Freezer->Compatible(SKU));
    Mode->Freezer->SetCustomerColdAccess(true);
    Mode->Freezer->Tick(.5f);
    TestTrue(TEXT("Freezer door lease opens the correct fixture"),Mode->Freezer->HasColdAccess() && !Mode->Chiller->HasColdAccess());
    Mode->Freezer->SetCustomerColdAccess(false);
    Mode->Freezer->Tick(.5f);
    TestFalse(TEXT("Releasing freezer lease closes its doors"),Mode->Freezer->HasColdAccess());
    const FMarketFurniturePose Packed{FVector(325.,220.,0.),90.,true};
    Mode->PhysicalStock.Furniture[int32(Market::Storage::Freezer)]=Packed;
    bool bRecovered=false;
    if(!TestTrue(TEXT("Freezer has independent packing transform"),Mode->SaveSessionAt(Path) &&
        Mode->LoadSessionAt(Path,bRecovered) && !bRecovered && Mode->Freezer->IsFurniturePacked() &&
        Mode->Freezer->GetActorLocation()==Packed.Location && !Mode->Chiller->IsFurniturePacked())) return false;

    FString Text;
    TSharedPtr<FJsonObject> Json;
    if(!TestTrue(TEXT("Read freezer layout"),FFileHelper::LoadFileToString(Text,*Path) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json))) return false;
    TestEqual(TEXT("Original 32 cells retained"),Json->GetArrayField(TEXT("shelfSlots")).Num(),2*Market::SlotsPerFixture);
    TestEqual(TEXT("16 frozen cells"),Json->GetArrayField(TEXT("freezerSlots")).Num(),Market::SlotsPerFixture);
    Json->GetArrayField(TEXT("freezerSlots")).Last()->AsObject()->SetNumberField(TEXT("product"),int(Market::Product::Cola)+1);
    FString Corrupt;
    Market::Ledger Candidate;
    TestTrue(TEXT("Cannot label a frozen cell with a chilled SKU"),FJsonSerializer::Serialize(Json.ToSharedRef(),TJsonWriterFactory<>::Create(&Corrupt)) &&
        FFileHelper::SaveStringToFile(Corrupt,*Path) && !Mode->ReadSessionFile(Path,Candidate));
    Json->RemoveField(TEXT("freezerSlots"));
    Json->RemoveField(TEXT("displayFurniture"));
    Json->SetNumberField(TEXT("schema"),12);
    FString Legacy;
    TestTrue(TEXT("v12 retains original indices and migrates an unassigned freezer"),FJsonSerializer::Serialize(Json.ToSharedRef(),TJsonWriterFactory<>::Create(&Legacy)) &&
        FFileHelper::SaveStringToFile(Legacy,*Path) && Mode->LoadSessionAt(Path,bRecovered) && !bRecovered &&
        !Mode->PhysicalStock.Items[2*Market::SlotsPerFixture].Assigned() && !Mode->PhysicalStock.Furniture[2].IsSet() &&
        !Mode->Freezer->IsFurniturePacked() && Mode->Freezer->GetActorLocation()==FVector::ZeroVector);
    return true;
}
#endif
