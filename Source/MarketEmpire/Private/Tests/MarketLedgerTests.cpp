#include "MarketLedger.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketLedgerCycle, "MarketEmpire.Economy.FullCycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketLedgerCycle::RunTest(const FString& Parameters)
{
    Market::Ledger L;
    using Market::Result;
    TestTrue(TEXT("Opening upgrade cannot strand the shop"),L.Upgrade()==Result::KeepOrderReserve);
    TestEqual(TEXT("Rejected upgrade costs nothing"),int64(L.Get().Cash),int64(3000));
    Market::State Legacy = L.Get();
    Legacy.Cash = 500;
    Legacy.Upgraded = true;
    Market::Ledger Recovered;
    TestTrue(TEXT("Legacy save is accepted"),Recovered.Restore(Legacy));
    TestTrue(TEXT("Blocked opening is recovered"),Recovered.UndoBlockedOpeningUpgrade());
    TestFalse(TEXT("Refund is idempotent"),Recovered.UndoBlockedOpeningUpgrade());
    TestEqual(TEXT("Opening funds restored"),int64(Recovered.Get().Cash),int64(3000));
    TestTrue(TEXT("First order now succeeds"),Recovered.Order()==Result::Ok);
    Market::Rules BadTuning;
    BadTuning.InitialCash=500;
    TestFalse(TEXT("Starting cash must buy a carton"),BadTuning.Valid());
    TestTrue(TEXT("Order"), L.Order()==Result::Ok);
    TestTrue(TEXT("Pickup"), L.Pickup()==Result::Ok);
    TestTrue(TEXT("Restock"), L.Restock()==Result::Ok);
    for (int32 I=0;I<12;++I) TestTrue(TEXT("Sale"),L.Sell()==Result::Ok);
    TestTrue(TEXT("Upgrade"),L.Upgrade()==Result::Ok);
    TestEqual(TEXT("Cash after upgrade"),static_cast<int64>(L.Get().Cash),int64(1460));
    TestFalse(TEXT("Normal upgrade remains intact"),L.UndoBlockedOpeningUpgrade());
    TestEqual(TEXT("Capacity"),static_cast<int64>(L.Capacity()),int64(24));
    TestTrue(TEXT("Duplicate upgrade blocked"), L.Upgrade()==Result::AlreadyUpgraded);
    Market::Ledger Restored;
    TestTrue(TEXT("Restore valid snapshot"),Restored.Restore(L.Get()));
    auto S=L.Get(); ++S.Cash;
    TestFalse(TEXT("Corrupt cash rejected"),Restored.Restore(S));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketSingleRestock, "MarketEmpire.Economy.SingleRestock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketSingleRestock::RunTest(const FString& Parameters)
{
    using Market::Result;
    Market::Ledger L;
    TestTrue(TEXT("No phantom stock on empty hands"),L.RestockOne()==Result::EmptyHands);
    TestTrue(TEXT("Order and pickup"),L.Order()==Result::Ok && L.Pickup()==Result::Ok);
    TestTrue(TEXT("One placement"),L.RestockOne()==Result::Ok);
    TestEqual(TEXT("One visible unit now belongs to the shelf"),int64(L.Get().Shelf),int64(1));
    TestEqual(TEXT("One unit leaves the carton"),int64(L.Get().Carried),int64(11));
    const auto Saved=L.Get();
    Market::Ledger Reloaded;
    TestTrue(TEXT("An open partially emptied carton needs no save migration"),Reloaded.Restore(Saved));
    for (int32 I=0;I<11;++I) TestTrue(TEXT("Fill one more slot"),Reloaded.RestockOne()==Result::Ok);
    TestEqual(TEXT("Filled base shelf"),int64(Reloaded.Get().Shelf),int64(12));
    TestTrue(TEXT("Order and carry another carton"),Reloaded.Order()==Result::Ok && Reloaded.Pickup()==Result::Ok);
    TestTrue(TEXT("Full shelf rejects placement"),Reloaded.RestockOne()==Result::ShelfFull);
    TestEqual(TEXT("Rejected placement preserves whole carton"),int64(Reloaded.Get().Carried),int64(12));
    TestEqual(TEXT("Rejected placement preserves shelf"),int64(Reloaded.Get().Shelf),int64(12));
    TestTrue(TEXT("Conservation still holds"),L.Restore(Reloaded.Get()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketEmptyCartonRecycle, "MarketEmpire.Economy.RecycleEmptyCarton", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketEmptyCartonRecycle::RunTest(const FString& Parameters)
{
    using namespace Market;
    Ledger L;
    TestFalse(TEXT("No phantom recycling"),L.RecycleEmptyCarton());
    if(!TestTrue(TEXT("A loaded carton already waits on the ground"),L.Order(Product::Cola)==Result::Ok && L.Pickup()==Result::Ok && L.Drop()==Result::Ok)) return false;
    if(!TestTrue(TEXT("Pickup a separately ordered water pack"),L.Order(Product::EauSourcePack6)==Result::Ok && L.Pickup()==Result::Ok)) return false;
    TestFalse(TEXT("Loaded carton is never destroyed"),L.RecycleEmptyCarton());
    TestTrue(TEXT("Restock single pack"),L.RestockOne()==Result::Ok);
    const auto Before=L.Get();
    TestTrue(TEXT("Empty carton recycled despite occupied floor"),L.RecycleEmptyCarton());
    TestFalse(TEXT("Hands released"),L.HasCartonInHands());
    TestFalse(TEXT("Recycling does not repeat"),L.RecycleEmptyCarton());
    TestTrue(TEXT("No stock or cash is lost"),L.Get().Dropped==Before.Dropped && L.Get().DroppedProduct==Before.DroppedProduct && L.Get().Cash==Before.Cash && L.Get().Shelf==Before.Shelf);
    Ledger RoundTrip;
    TestTrue(TEXT("Existing save schema accepts state"),RoundTrip.Restore(L.Get()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketDeliveryQueue, "MarketEmpire.Economy.DeliveryQueue", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketDeliveryQueue::RunTest(const FString& Parameters)
{
    using namespace Market;
    Ledger L;
    const Product Orders[]={Product::Orange,Product::EauSourcePack6,Product::EauMineralePack6,
        Product::EauMineralePack6,Product::EauSourcePack6,Product::EauSourcePack6};
    for(const Product SKU:Orders) if(!TestTrue(TEXT("Buy carton without retrieving earlier orders"),L.Order(SKU)==Result::Ok)) return false;
    TestEqual(TEXT("Six physical cartons on pallet"),int32(L.PendingCartons()),6);
    TestEqual(TEXT("Price debited exactly once per carton"),int64(L.Get().Cash),int64(600));
    TestTrue(TEXT("Six package order count and cost remain unchanged"),L.PendingCartons()==6 && L.Get().Cash==600);
    const auto Before=L.Get();
    auto Corrupt=Before; Corrupt.PendingTail[2]=Product::Cereals;
    Ledger Restored;
    TestFalse(TEXT("Corrupt queued SKU rejected"),Restored.Restore(Corrupt));
    if(!TestTrue(TEXT("Mixed queue survives reload"),Restored.Restore(Before))) return false;
    for(const Product SKU:Orders)
    {
        if(!TestTrue(TEXT("Pickup in purchase order and preserve product quantity"),
            Restored.Pickup()==Result::Ok && Restored.Get().CarriedProduct==SKU && Restored.Get().Carried==Restored.CartonCapacity(SKU))) return false;
        if(Restored.PendingCartons()) TestTrue(TEXT("Cannot take another loaded carton"),Restored.Pickup()==Result::HandsFull);
        while(Restored.Get().Carried) if(!TestTrue(TEXT("Place a unit"),Restored.RestockOne()==Result::Ok)) return false;
        while(Restored.ShelfCount(SKU)) if(!TestTrue(TEXT("Sell one unit"),Restored.Sell(SKU)==Result::Ok)) return false;
        TestTrue(TEXT("Clear empty carton"),Restored.RecycleEmptyCarton());
    }
    TestTrue(TEXT("Nothing lost or duplicated"),Restored.PendingCartons()==0 && Restored.Get().Sold==17 && L.Restore(Restored.Get()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketGroundCartons, "MarketEmpire.Economy.MultipleGroundCartons", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketGroundCartons::RunTest(const FString&)
{
    using namespace Market;
    Ledger L;
    if(!TestTrue(TEXT("Two different cartons may be set down"),L.Order(Product::Cola)==Result::Ok &&
        L.Order(Product::Orange)==Result::Ok && L.Pickup()==Result::Ok && L.Drop()==Result::Ok &&
        L.Pickup()==Result::Ok && L.Drop()==Result::Ok && L.GroundCartons()==2)) return false;
    Ledger Restored;
    if(!TestTrue(TEXT("Reload conserves both distinct SKUs and quantities"),Restored.Restore(L.Get(),true))) return false;
    TestTrue(TEXT("Target the second carton first"),Restored.PickupDropped(1)==Result::Ok &&
        Restored.Get().CarriedProduct==Product::Orange && Restored.Get().Carried==12 &&
        Restored.Get().DroppedProduct==Product::Cola && Restored.GroundCartons()==1);
    TestTrue(TEXT("Put orange back and take cola first"),Restored.Drop()==Result::Ok && Restored.PickupDropped()==Result::Ok &&
        Restored.Get().CarriedProduct==Product::Cola && Restored.Get().Carried==12 &&
        Restored.Get().DroppedProduct==Product::Orange && Restored.GroundCartons()==1);
    TestTrue(TEXT("The resulting inventory still validates"),L.Restore(Restored.Get(),true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketTerminalOrder,"MarketEmpire.Economy.TerminalOrders",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketTerminalOrder::RunTest(const FString&)
{
    using namespace Market;
    Rules Rule; Rule.InitialCash=15800;
    Ledger L(Rule);
    TestTrue(TEXT("Three deliveries precede the batch"),L.Order(Product::Orange)==Result::Ok&&L.Order(Product::Cola)==Result::Ok&&L.Order(Product::Orange)==Result::Ok);
    BasketContents Lines{}; Lines[0]=6; Lines[1]=4;
    TestTrue(TEXT("Ten mixed cartons with three already waiting, exact funds"),L.OrderBatch(Lines,20)==Result::Ok&&L.PendingCartons()==13&&L.Get().Cash==0&&L.Get().DeliveryFeesPaid==200);
    TestTrue(TEXT("Existing queue order unchanged"),L.Get().PendingProduct==Product::Orange&&L.Get().PendingTail[0]==Product::Cola&&L.Get().PendingTail[1]==Product::Orange);
    TestTrue(TEXT("Second batch blocked with no partial debit"),L.OrderBatch(Lines,20)==Result::DeliveryWaiting&&L.PendingCartons()==13&&L.Get().Cash==0);
    Lines[1]=5;
    TestTrue(TEXT("Eleven cartons rejected"),L.OrderBatch(Lines,20)==Result::LimitReached);
    Lines[1]=4;
    TestTrue(TEXT("Paid batch retains accounting after restart"),Ledger(Rule).Restore(L.Get(),true));
    Rules Tight; Tight.InitialCash=12199; Ledger Poor(Tight);
    TestTrue(TEXT("One cent below total blocks entire batch"),Poor.OrderBatch(Lines,20)==Result::InsufficientFunds&&Poor.PendingCartons()==0&&Poor.Get().Cash==12199);
    Lines={}; Lines[Index(Product::EauSourcePack6)]=1;
    TestTrue(TEXT("Locked product cannot be ordered"),Poor.OrderBatch(Lines,20)==Result::LicenseLocked);
    TestTrue(TEXT("Low level cannot buy licence"),Poor.BuyExpansion()==Result::LicenseLocked);
    TestTrue(TEXT("Twelve sales reach store level 2"),Poor.Order()==Result::Ok&&Poor.Pickup()==Result::Ok&&Poor.Restock()==Result::Ok);
    for(int I=0;I<12;++I) TestTrue(TEXT("Sell unit"),Poor.Sell()==Result::Ok);
    TestTrue(TEXT("Licence debited once, immediate catalogue unlock"),Poor.BuyExpansion()==Result::Ok&&Poor.Unlocked(Product::EauSourcePack6)&&Poor.BuyExpansion()==Result::AlreadyUpgraded);
    TestTrue(TEXT("Licence plus delivery can be restored"),Poor.OrderBatch(Lines,20)==Result::Ok&&Ledger(Tight).Restore(Poor.Get(),true));
    return true;
}
#endif
