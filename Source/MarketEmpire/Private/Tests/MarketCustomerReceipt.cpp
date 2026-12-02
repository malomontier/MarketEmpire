#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "MarketCustomer.h"
#include "MarketGameMode.h"
#include "MarketTuning.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCustomerReceipt,"MarketEmpire.Furniture.CustomerReceipt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FMarketCustomerReceipt::RunTest(const FString&)
{
    using namespace Market;
    const FString Id=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("StoreV02")),CreatePackage(*(TEXT("/Temp/Receipt_")+Id+TEXT("/StoreV02"))));
    if(!TestNotNull(TEXT("Disposable store"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    auto* M=World->SpawnActor<AMarketGameMode>();
    auto* Shopper=World->SpawnActor<AMarketCustomer>();
    if(!M || !Shopper) return false;
    M->Tuning=GetMutableDefault<UMarketTuning>();
    Rules Budget;
    Budget.InitialCash=25000;
    M->Ledger=Ledger(Budget);
    auto& L=M->Ledger;
    constexpr Product SKU=Product::Cola;
    BasketContents Goods{};
    Goods[Index(SKU)]=1;
    FurnitureContents Equipment{};
    Equipment[Index(Furniture::Checkout)]=1;
    auto* Shelf=M->Fixture(EMarketStation::Chiller,FVector(250,-30,0));
    auto* Till=M->Fixture(EMarketStation::Checkout,FVector(-360,310,0));
    const FVector OtherAt(400,270,0);
    auto* Other=M->SpawnFurniture(Furniture::Checkout,OtherAt);
    Furniture Received;
    if(!Shelf || !Till || !Other || L.OrderBatch(Goods,Equipment,20)!=Result::Ok || !L.ReceiveFurniture(Received) ||
        L.Pickup()!=Result::Ok || L.RestockOne(true)!=Result::Ok || L.RestockOne(true)!=Result::Ok || !L.StoreBox(0)) return false;
    M->Installed.Add(Other);
    M->PhysicalStock.Purchased.Add({Received,Other->FurniturePose()});
    M->PhysicalStock.Items.AddDefaulted(SlotsPerFixture);
    constexpr int32 Slot=5;
    auto& Cell=M->PhysicalStock.Items[M->SlotIndex(*Shelf,Slot)];
    if(!Cell.Place(SKU,AMarketFixture::SlotCapacity(SKU)) || !Cell.Place(SKU,AMarketFixture::SlotCapacity(SKU))) return false;
    Shopper->Initialize(1,150.f,0);
    Shopper->Stage=EMarketCustomerStage::Browsing;
    Shopper->BrowseRemaining=0;
    M->Customers.Add(Shopper);
    M->UpdateCustomers(.01f);
    auto* Basket=M->Reservations.Find(Shopper->Id);
    if(!TestTrue(TEXT("Customer reserves two units of the same drink"),Basket && Basket->Count()==2 && Basket->AcceptedTotal==0)) return false;
    auto Approach=[&](int32 Item)
    {
        const auto Pose=Shelf->GetActorTransform();
        const FVector Center=Shelf->SlotItemTarget(Slot,Item,SKU);
        Shopper->SetActorLocation(Pose.TransformPosition(FVector(-92.,Pose.InverseTransformPosition(Center).Y,0.)));
        Shopper->SetPath({});
        M->UpdateCustomers(.01f);
        Shelf->Tick(.5f);
        M->UpdateCustomers(.01f);
    };
    Approach(1);
    if(!TestTrue(TEXT("First pickup locks its 1.80 price and the fridge while in flight"),
        Basket->bTransferring && Basket->AcceptedTotal==180 && !M->CanHandleFurniture(*Shelf))) return false;
    L.SetPrice(SKU,175);
    M->UpdateCustomers(1.2f);
    Shelf->Tick(.5f);
    if(!TestTrue(TEXT("Settled article frees the fridge and closes its door while its unit remains reserved"),
        Basket->ActiveSlot==INDEX_NONE && !Basket->ColdLease.IsValid() && !Shelf->HasColdAccess() &&
        M->CanHandleFurniture(*Shelf) && M->DisplayedStock(SKU)==1 && L.ShelfCount(SKU)==2)) return false;
    Approach(0);
    if(!TestTrue(TEXT("Second unit locks its new price"),Basket->bTransferring && Basket->AcceptedTotal==355)) return false;
    L.SetPrice(SKU,10000);
    M->UpdateCustomers(1.2f);
    M->UpdateCustomers(.01f);
    Shopper->SetActorLocation(M->QueuePointFor(Shopper->Id));
    Shopper->SetPath({});
    M->UpdateCustomers(.01f);
    if(!TestTrue(TEXT("Only the customer's own till offers payment at the locked total"),
        M->CustomerReady() && M->StationHint(EMarketStation::Checkout,Till).Contains(TEXT("3,55")) &&
        !M->StationHint(EMarketStation::Checkout,Other).Contains(TEXT("Encaisser")) && M->CanHandleFurniture(*Shelf))) return false;
    const auto Before=L.Get().Cash;
    M->UseCheckout(*Other);
    if(!TestTrue(TEXT("Wrong till preserves the queue and balance"),M->CustomerReady() && L.Get().Cash==Before)) return false;
    if(!TestTrue(TEXT("Correct till settles the accepted unit prices and removes both physical units"),
        M->PayBasket(*Shopper,*Basket)==Result::Ok && L.Get().Cash==Before+355 && L.Get().GrossSales==355 &&
        L.Get().Sold==2 && !Cell.Count && !M->QueueCount())) return false;
    const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestCustomerReceipt-")+Id);
    ON_SCOPE_EXIT {IFileManager::Get().DeleteDirectory(*Folder,false,true);};
    const FString File=FPaths::Combine(Folder,TEXT("state.json"));
    Ledger Reloaded(Budget);
    return TestTrue(TEXT("JSON preserves actual sales revenue despite a 100 euro shelf price"),
        M->SaveSessionAt(File) && M->ReadSessionFile(File,Reloaded) && Reloaded.Get().GrossSales==355 &&
        Reloaded.Get().Cash==Before+355 && Reloaded.Price(SKU)==10000);
}
#endif
