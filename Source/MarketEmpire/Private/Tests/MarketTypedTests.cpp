#include "MarketLedger.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketTypedBaskets,"MarketEmpire.Economy.TypedCartonAndBasket",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketTypedBaskets::RunTest(const FString&)
{
    Market::Rules T; T.BaseCapacity=24; T.ExpandedCapacity=48;
    Market::Ledger L(T);
    using Market::Product;
    using Market::Result;
    TestTrue(TEXT("Cereal carton"),L.Order(Product::Cereals)==Result::Ok && L.Pickup()==Result::Ok);
    TestTrue(TEXT("First parcel no mixed products"),L.Get().CarriedProduct==Product::Cereals);
    TestTrue(TEXT("Drop after one"),L.RestockOne()==Result::Ok && L.Drop()==Result::Ok);
    TestEqual(TEXT("Ground contains exactly 11"),L.Get().Dropped,Market::Amount(11));
    TestTrue(TEXT("Pickup only once"),L.PickupDropped()==Result::Ok && L.PickupDropped()==Result::HandsFull);
    TestTrue(TEXT("Place remaining cereal"),L.Restock()==Result::Ok);
    TestTrue(TEXT("Cola carton"),L.Order(Product::Cola)==Result::Ok && L.Pickup()==Result::Ok);
    TestTrue(TEXT("Cola identity persists on ground"),L.Drop()==Result::Ok && L.Get().DroppedProduct==Product::Cola);
    Market::Ledger Resumed(T);
    TestTrue(TEXT("Resume recorded SKU"),Resumed.Restore(L.Get()) && Resumed.PickupDropped()==Result::Ok && Resumed.Get().CarriedProduct==Product::Cola);
    TestTrue(TEXT("Both cartons fit on shelf"),Resumed.Restock()==Result::Ok && Resumed.Get().Shelf==24 && Resumed.Get().ColaShelf==12);
    const auto Before=Resumed.Get();
    TestTrue(TEXT("Insufficient mixed basket is atomic"),Resumed.SellBasket(13,2)==Result::NoStock && Resumed.Get().Shelf==Before.Shelf && Resumed.Get().Cash==Before.Cash);
    TestTrue(TEXT("One payment for three items"),Resumed.SellBasket(2,1)==Result::Ok
        && Resumed.Get().Cash==Before.Cash+3*T.UnitPrice && Resumed.Get().Sold==3 && Resumed.Get().ColaSold==1);
    auto Forged=Resumed.Get(); ++Forged.ColaShelf;
    TestFalse(TEXT("Reject a phantom SKU conversion"),Resumed.Restore(Forged));
    TestTrue(TEXT("Final state verifiable"),L.Restore(Resumed.Get()));
    return true;
}
#endif
