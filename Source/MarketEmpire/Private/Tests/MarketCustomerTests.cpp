#include "MarketQueue.h"
#include "MarketLedger.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCustomerQueue,"MarketEmpire.Customers.Queue",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketCustomerQueue::RunTest(const FString& Parameters)
{
    Market::Ledger Ledger;Market::CustomerQueue Queue;
    using Market::Result;
    TestFalse(TEXT("No reservation without stock"),Queue.Reserve(1,Ledger.Get().Shelf));
    TestTrue(TEXT("Order"),Ledger.Order()==Result::Ok);TestTrue(TEXT("Pickup"),Ledger.Pickup()==Result::Ok);TestTrue(TEXT("Restock"),Ledger.Restock()==Result::Ok);
    TestTrue(TEXT("First customer"),Queue.Reserve(1,Ledger.Get().Shelf));TestTrue(TEXT("Second customer"),Queue.Reserve(2,Ledger.Get().Shelf));TestTrue(TEXT("Third customer"),Queue.Reserve(3,Ledger.Get().Shelf));
    TestTrue(TEXT("Fourth customer"),Queue.Reserve(4,Ledger.Get().Shelf));
    TestTrue(TEXT("Fifth customer"),Queue.Reserve(5,Ledger.Get().Shelf));
    TestFalse(TEXT("Queue capacity"),Queue.Reserve(6,Ledger.Get().Shelf));TestFalse(TEXT("FIFO guard"),Queue.Complete(2));
    TestTrue(TEXT("Payment"),Ledger.Sell()==Result::Ok);TestTrue(TEXT("Complete first"),Queue.Complete(1));TestEqual(TEXT("Second is front"),static_cast<uint64>(Queue.Front()),uint64(2));
    const auto Before=Ledger.Get();TestTrue(TEXT("Unpaid customer leaves"),Queue.Remove(2));TestEqual(TEXT("No money on unpaid exit"),static_cast<int64>(Ledger.Get().Cash),static_cast<int64>(Before.Cash));TestEqual(TEXT("Stock retained"),static_cast<int64>(Ledger.Get().Shelf),static_cast<int64>(Before.Shelf));
    TestFalse(TEXT("No duplicate payment"),Queue.Complete(1));TestEqual(TEXT("Third is front"),static_cast<uint64>(Queue.Front()),uint64(3));
    return true;
}
#endif
