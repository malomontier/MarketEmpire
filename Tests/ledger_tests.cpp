#include "MarketLedger.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace Market;
int main()
{
    Ledger L;
    int checks=0;
    auto check=[&](bool B){ ++checks; if(!B) {std::cerr<<"Check "<<checks<<" failed\n"; std::exit(1);} };
    check(L.Get().Cash==3000);
    check(L.Pickup()==Result::NoDelivery);
    check(L.Sell()==Result::NoStock);
    check(L.Restock()==Result::EmptyHands);
    check(L.Order()==Result::Ok);
    Ledger deliveries=L;
    check(deliveries.Order(Product::Cola)==Result::Ok && deliveries.PendingCartons()==2);
    check(deliveries.Pickup()==Result::Ok && deliveries.Get().CarriedProduct==Product::Cereals
        && deliveries.Get().PendingProduct==Product::Cola && deliveries.PendingCartons()==1);
    check(L.Pickup()==Result::Ok);
    check(L.Restock()==Result::Ok);
    check(L.Upgrade()==Result::InsufficientFunds);
    for(int i=0;i<12;++i) check(L.Sell()==Result::Ok);
    check(L.Get().Cash==3960);
    check(L.Upgrade()==Result::Ok);
    check(L.Get().Cash==1460);
    check(L.Capacity()==24);
    check(L.Upgrade()==Result::AlreadyUpgraded);
    check(L.Order()==Result::Ok);
    check(L.Pickup()==Result::Ok);
    check(L.Restock()==Result::Ok);
    check(L.Order()==Result::InsufficientFunds);
    Ledger Copy; check(Copy.Restore(L.Get()));
    State S=L.Get(); ++S.Cash; check(!Copy.Restore(S));
    S=L.Get(); S.Shelf=-1; check(!Copy.Restore(S));
    S=L.Get(); ++S.Pending; check(!Copy.Restore(S));
    S=L.Get(); S.Orders=Limit+1; check(!Copy.Restore(S));
    S=L.Get(); S.Sold=Limit+1; check(!Copy.Restore(S));
    Rules R; R.PackSize=0; Ledger Bad(R); check(Bad.Order()==Result::InvalidRules);
    R=Rules{}; R.InitialCash=Limit; R.BaseCapacity=8; R.ExpandedCapacity=16; Ledger Partial(R);
    check(Partial.Order()==Result::Ok); check(Partial.Pickup()==Result::Ok); check(Partial.Restock()==Result::Ok);
    check(Partial.Get().Shelf==8 && Partial.Get().Carried==4); check(Partial.Restock()==Result::ShelfFull);
    check(Partial.Order()==Result::Ok); check(Partial.Pickup()==Result::HandsFull);
    check(Partial.Sell()==Result::Ok); check(Partial.Restock()==Result::Ok); check(Partial.Get().Carried==3);
    Ledger Single(R);
    check(Single.RestockOne()==Result::EmptyHands);
    check(Single.Order()==Result::Ok && Single.Pickup()==Result::Ok);
    for(int i=1;i<=8;++i)
    {
        check(Single.RestockOne()==Result::Ok);
        check(Single.Get().Shelf==i && Single.Get().Carried==12-i);
        Ledger Checkpoint(R); check(Checkpoint.Restore(Single.Get()) && Checkpoint.Get().Shelf==i);
    }
    const State Full=Single.Get();
    check(Single.RestockOne()==Result::ShelfFull);
    check(Single.Get().Carried==Full.Carried && Single.Get().Shelf==Full.Shelf && Single.Get().Cash==Full.Cash);
    Ledger RestoredPartial(R);
    check(RestoredPartial.Restore(Single.Get()));
    check(RestoredPartial.Sell()==Result::Ok && RestoredPartial.RestockOne()==Result::Ok);
    check(RestoredPartial.Get().Shelf==8 && RestoredPartial.Get().Carried==3);
    std::mt19937 Random(20261130);
    for (int run=0;run<100;++run)
    {
        Ledger RandomLedger;
        for(int i=0;i<1000;++i)
        {
            switch(Random()%6) {case 0: RandomLedger.Order(); break; case 1: RandomLedger.Pickup(); break; case 2: RandomLedger.Restock(); break; case 3: RandomLedger.Sell(); break; case 4: RandomLedger.RestockOne(); break; default: RandomLedger.Upgrade();}
            Ledger Restored; check(Restored.Restore(RandomLedger.Get()));
        }
    }
    std::cout<<checks<<" checks passed (100000 deterministic randomized transitions).\n";
}
