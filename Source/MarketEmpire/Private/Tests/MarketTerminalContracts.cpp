#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Tests/MarketTerminalFixture.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketTerminalCheckoutLimits,"MarketEmpire.Terminal.CheckoutLimits",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketTerminalCheckoutLimits::RunTest(const FString&)
{
    using namespace Market;
    constexpr Amount Fee=20;
    Rules Budget;
    Budget.InitialCash=10*(Budget.PackCost+Fee);
    BasketContents Ten{};
    Ten[Index(Product::Cola)]=4; Ten[Index(Product::Cereals)]=6;
    Ledger Exact(Budget);
    Amount Count=0, Subtotal=0;
    TestTrue(TEXT("Ten mixed cartons quoted including shipping at the exact balance"),
        Exact.QuoteBatch(Ten,Fee,Count,Subtotal)==Result::Ok && Count==10 && Subtotal+Count*Fee==Exact.Get().Cash);
    auto Eleven=Ten;
    ++Eleven[Index(Product::Cola)];
    TestTrue(TEXT("Eleven cartons reject every line without a debit"),Exact.OrderBatch(Eleven,Fee)==Result::LimitReached &&
        Exact.Get().Orders==0 && Exact.Get().Cash==Budget.InitialCash && !Exact.PendingCartons());
    TestTrue(TEXT("Exact balance accepted with 10 delivered cartons and 10 shipping fees"),Exact.OrderBatch(Ten,Fee)==Result::Ok &&
        Exact.PendingCartons()==10 && Exact.Get().Cash==0 && Exact.Get().DeliveryFeesPaid==10*Fee);
    --Budget.InitialCash;
    Ledger Short(Budget);
    TestTrue(TEXT("One cent below checkout cannot purchase"),Short.OrderBatch(Ten,Fee)==Result::InsufficientFunds &&
        Short.Get().Cash==Budget.InitialCash && !Short.PendingCartons() && !Short.Get().DeliveryFeesPaid);

    Budget.InitialCash=50000;
    Ledger Pallet(Budget);
    if(!TestTrue(TEXT("Fill first 10 spaces"),Pallet.OrderBatch(Ten,Fee)==Result::Ok)) return false;
    BasketContents Six{}; Six[Index(Product::Orange)]=6;
    auto Seven=Six; ++Seven[Index(Product::Orange)];
    const auto Before=Pallet.Get();
    TestTrue(TEXT("Seven cannot use the last six spaces"),Pallet.OrderBatch(Seven,Fee)==Result::DeliveryWaiting &&
        Pallet.Get().Cash==Before.Cash && Pallet.Get().DeliveryFeesPaid==Before.DeliveryFeesPaid && Pallet.PendingCartons()==10);
    TestTrue(TEXT("Six fills the pallet exactly"),Pallet.OrderBatch(Six,Fee)==Result::Ok && Pallet.PendingCartons()==DeliveryLimit);
    BasketContents One{}; One[0]=1;
    TestTrue(TEXT("Full pallet refuses further orders"),Pallet.OrderBatch(One,Fee)==Result::DeliveryWaiting &&
        Pallet.Get().Orders==16 && Pallet.Get().DeliveryFeesPaid==16*Fee);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketTerminalMixedParcels,"MarketEmpire.Terminal.MixedParcels",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketTerminalMixedParcels::RunTest(const FString&)
{
    using namespace Market;
    Rules Budget; Budget.InitialCash=10*20+7*Budget.PackCost+2500+6000+9000;
    BasketContents Goods{}; Goods[Index(Product::Cola)]=7;
    FurnitureContents Fixtures{1,1,1};
    Ledger Exact(Budget);
    Amount Count=0, Subtotal=0;
    TestTrue(TEXT("Mixed ten parcels require exact subtotal and delivery cost"),
        Exact.QuoteBatch(Goods,Fixtures,20,Count,Subtotal)==Result::Ok && Count==10 && Subtotal==25900 &&
        Exact.OrderBatch(Goods,Fixtures,20)==Result::Ok && !Exact.Get().Cash && Exact.Get().Orders==7 &&
        Exact.Get().FurnitureOrders==Fixtures && Exact.Get().DeliveryFeesPaid==200);
    TestTrue(TEXT("Two FIFO zones share ten spaces"),Exact.PendingFurniture()==3 && Exact.PendingCartons()==7 && Exact.PendingParcels()==10);
    for(auto Kind:{Furniture::Shelf,Furniture::Fridge,Furniture::Freezer})
    {
        Furniture Received{};
        TestTrue(TEXT("Furniture taken in invoice type order"),Exact.ReceiveFurniture(Received) && Received==Kind &&
            Exact.ReceivedFurniture(Kind)==1 && Exact.PendingCartons()==7 && Exact.Get().Cash==0);
    }
    Furniture Out{};
    TestFalse(TEXT("No duplicate furniture on empty furniture pallet"),Exact.ReceiveFurniture(Out));
    TestTrue(TEXT("Received inventory conserves all three purchases"),Ledger(Budget).Restore(Exact.Get(),true));
    --Budget.InitialCash;
    Ledger Under(Budget);
    TestTrue(TEXT("Insufficient mixed invoice is atomic"),Under.OrderBatch(Goods,Fixtures,20)==Result::InsufficientFunds &&
        Under.Get().Cash==Budget.InitialCash && Under.PendingParcels()==0 && Under.Get().FurnitureOrders==FurnitureContents{} && !Under.Get().DeliveryFeesPaid);
    Budget.InitialCash=100000;
    Ledger Full(Budget);
    auto Oversized=Fixtures; ++Oversized[0];
    TestTrue(TEXT("Shared ten-carton limit applies to mixed lines"),Full.OrderBatch(Goods,Oversized,20)==Result::LimitReached);
    TestTrue(TEXT("Reserve first ten slots"),Full.OrderBatch(Goods,Fixtures,20)==Result::Ok);
    FurnitureContents Seven{7,0,0}, Six{6,0,0};
    TestTrue(TEXT("Furniture respects space occupied by groceries"),Full.OrderBatch({},Seven,20)==Result::DeliveryWaiting &&
        Full.PendingParcels()==10 && Full.OrderBatch({},Six,20)==Result::Ok && Full.PendingParcels()==16 &&
        Full.Order(Product::Cola)==Result::DeliveryWaiting);
    auto* W=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Save verification world"),W)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    ON_SCOPE_EXIT { W->DestroyWorld(false); GEngine->DestroyWorldContext(W); };
    auto* M=W->SpawnActor<AMarketGameMode>();
    if(!TestNotNull(TEXT("Verification mode"),M)) return false;
    const FString Root=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestMixed-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Root,false,true); };
    TestTrue(TEXT("v15 mixed invoice roundtrip, v14 migration and rollback of duplicated queue entry"),
        FMarketTerminalFixture::MixedSaveRoundTrip(*M,FPaths::Combine(Root,TEXT("state.json"))));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketFurnitureResale,"MarketEmpire.Terminal.FurnitureResale",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketFurnitureResale::RunTest(const FString&)
{
    using namespace Market;
    Rules Budget; Budget.InitialCash=100000;
    Ledger Shop(Budget);
    Rules UpgradeFunds; UpgradeFunds.InitialCash=5200;
    Ledger Furnished(UpgradeFunds);
    TestTrue(TEXT("A subsequent furnishing purchase cannot trigger the old opening-upgrade refund on reload"),
        Furnished.Upgrade()==Result::Ok && Furnished.OrderBatch({},FurnitureContents{1},20)==Result::Ok &&
        Furnished.Get().Cash==180 && !Furnished.UndoBlockedOpeningUpgrade() && Furnished.Get().Upgraded);
    for(auto Kind:FurnitureCatalog)
    {
        TestEqual(TEXT("Exact half-price resale"),FurnitureResale(Kind)*2,FurniturePrice(Kind));
        if(Kind==Furniture::ReserveRack) continue;
        const auto Before=Shop.Get().Cash;
        TestTrue(TEXT("Native sale once"),Shop.SellNativeFurniture(Kind) && !Shop.SellNativeFurniture(Kind) &&
            Shop.Get().Cash==Before+FurnitureResale(Kind) && !Shop.SellReceivedFurniture(Kind));
    }
    FurnitureContents Lines{};
    Lines[Index(Furniture::Checkout)]=1; Lines[Index(Furniture::ReserveRack)]=3;
    const auto Before=Shop.Get().Cash;
    if(!TestTrue(TEXT("Buy a till and three racks"),Shop.OrderBatch({},Lines,20)==Result::Ok &&
        Shop.Get().Cash==Before-10000-3*4000-80)) return false;
    TestTrue(TEXT("Reverse one specific queued rack without consuming head"),Shop.SellQueuedFurniture(2) &&
        Shop.PendingFurniture()==3 && Shop.Get().FurnitureQueue[0]==Furniture::Checkout &&
        Shop.ReceivedFurniture(Furniture::ReserveRack)==0 && !Shop.SellQueuedFurniture(3));
    Furniture Out{};
    if(!TestTrue(TEXT("Receive deployed fixtures"),Shop.ReceiveFurniture(Out) && Out==Furniture::Checkout &&
        Shop.ReceiveFurniture(Out) && Out==Furniture::ReserveRack && Shop.ReceiveFurniture(Out) && Out==Furniture::ReserveRack &&
        Shop.Get().Reserve.Bays.size()==12)) return false;
    const auto AtCounter=Shop.Get().Cash;
    TestTrue(TEXT("A received till sells exactly once independent of the native till"),Shop.SellReceivedFurniture(Furniture::Checkout) &&
        !Shop.SellReceivedFurniture(Furniture::Checkout) && Shop.Get().Cash==AtCounter+5000);
    if(!TestTrue(TEXT("Employee holds a parcel from the second purchased rack"),Shop.Order()==Result::Ok && Shop.Pickup()==Result::Ok &&
        Shop.StoreBox(8) && !Shop.SellReceivedFurniture(Furniture::ReserveRack,1) && Shop.EmployeeTakeBox(8))) return false;
    TestTrue(TEXT("Leased source cannot sell; deleting earlier rack remaps worker and quantity"),
        !Shop.SellReceivedFurniture(Furniture::ReserveRack,1) && Shop.SellReceivedFurniture(Furniture::ReserveRack,0) &&
        Shop.Get().Reserve.Bays.size()==8 && Shop.Get().Reserve.EmployeeBay==4 && Shop.Get().Reserve.EmployeeUnits==12 &&
        Shop.EmployeeReleaseBox() && Shop.Get().Reserve.Bays[4].Boxes[0]==12 && !Shop.SellReceivedFurniture(Furniture::ReserveRack,0));
    TestTrue(TEXT("Occupied native prevents resale"),Shop.RetrieveBox(4) && Shop.StoreBox(0) && !Shop.SellNativeFurniture(Furniture::ReserveRack));
    TestTrue(TEXT("Selling the empty native rack keeps an unavailable sentinel and the purchased rack addressable"),
        Shop.RetrieveBox(0) && Shop.SellNativeFurniture(Furniture::ReserveRack) && !Shop.SellNativeFurniture(Furniture::ReserveRack) &&
        !Shop.StoreBox(0) && Shop.StoreBox(4) && Shop.ReceivedFurniture(Furniture::ReserveRack)==1);
    Ledger Restored(Budget);
    TestTrue(TEXT("All independent financial and reserve owners validate"),Restored.Restore(Shop.Get(),true));
    auto Corrupt=Shop.Get(); ++Corrupt.FurnitureSold[Index(Furniture::Checkout)];
    TestFalse(TEXT("Reject a repeated furniture sale"),Restored.Restore(Corrupt,true));
    Corrupt=Shop.Get(); Corrupt.Reserve.Bays.resize(4);
    TestFalse(TEXT("Reject disappeared purchased rack bays"),Restored.Restore(Corrupt,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketTerminalLicenseContract,"MarketEmpire.Terminal.LicenseAndDemand",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketTerminalLicenseContract::RunTest(const FString&)
{
    using namespace Market;
    Ledger L;
    int32 InitiallyUnlocked=0;
    for(Product P:Catalog)
    {
        InitiallyUnlocked+=L.Unlocked(P);
        if(L.Unlocked(P)) continue;
        BasketContents Line{}; Line[Index(P)]=1;
        TestTrue(TEXT("Locked SKU cannot reach the order queue"),L.OrderBatch(Line,20)==Result::LicenseLocked);
    }
    TestTrue(TEXT("Starter license grants three of nine references"),InitiallyUnlocked==3 && ProductCount-InitiallyUnlocked==6);
    TestTrue(TEXT("Level one cannot buy the extension"),L.BuyExpansion()==Result::LicenseLocked && L.Get().Cash==3000);
    const FString MapPackage=TEXT("/Temp/MarketTerminalQA_")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT("/StoreV02");
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("StoreV02")),CreatePackage(*MapPackage));
    if(!TestNotNull(TEXT("Disposable store"),W)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    ON_SCOPE_EXIT { W->DestroyWorld(false); GEngine->DestroyWorldContext(W); };
    auto* Mode=W->SpawnActor<AMarketGameMode>();
    if(!TestNotNull(TEXT("Mode"),Mode)) return false;
    const FString Root=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestTerminal-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Root,false,true); };
    TestTrue(TEXT("New expansion stock enters an actual customer shopping list only after next opening; v13 restores paid license and stock"),
        FMarketTerminalFixture::CheckExpansionDemand(*Mode,FPaths::Combine(Root,TEXT("state.json"))));
    for(Product P:Catalog) TestTrue(TEXT("Level two paid extension grants every additional reference"),Mode->Economy().Unlocked(P));
    return true;
}
#endif
