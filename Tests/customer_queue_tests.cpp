#include "MarketQueue.h"
#include "MarketLedger.h"
#include <algorithm>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <random>
#include <unordered_set>

int main()
{
    using namespace Market;
    int checks=0;
    auto check=[&](bool b){++checks;if(!b){std::cerr<<"Queue check "<<checks<<" failed\n";std::exit(1);}};
    CustomerQueue q;
    check(q.Count()==0&&q.Front()==0&&q.At(0)==0);
    check(!q.Reserve(0,12));check(!q.Reserve(1,0));check(q.Reserve(1,1));
    check(!q.Reserve(1,4));check(!q.Reserve(2,1));check(q.Reserve(2,3));check(q.Reserve(3,3));
    check(q.Reserve(4,6));check(q.Reserve(5,6));check(!q.Reserve(6,6));check(q.Remove(4));check(q.Remove(5));
    check(!q.Complete(2));check(q.Front()==1);check(q.Remove(2));
    check(q.Index(3)==1);check(q.Complete(1));check(q.Front()==3);check(q.Complete(3));check(!q.Complete(3));check(q.Count()==0);
    std::mt19937 rng(20261130);
    std::uint64_t id=1;
    for(int run=0;run<100;++run)
    {
        Ledger l;CustomerQueue flow;std::deque<CustomerQueue::Id> ref;
        for(int i=0;i<1000;++i)
        {
            switch(rng()%8)
            {
                case 0:l.Order();break;
                case 1:l.Pickup();break;
                case 2:l.Restock();break;
                case 3:l.Upgrade();break;
                case 4:case 5:
                {
                    const auto k=id++;
                    const bool expect=ref.size()<CustomerQueue::Max&&l.Get().Shelf>static_cast<Amount>(ref.size());
                    const bool got=flow.Reserve(k,l.Get().Shelf);check(got==expect);if(got)ref.push_back(k);break;
                }
                case 6:
                    if(!ref.empty())
                    {
                        const auto oldCash=l.Get().Cash;const auto first=ref.front();
                        check(flow.Front()==first);check(l.Sell()==Result::Ok);check(flow.Complete(first));ref.pop_front();
                        check(l.Get().Cash==oldCash+l.GetRules().UnitPrice);check(!flow.Complete(first));
                    }
                    else check(!flow.Complete(id));
                    break;
                case 7:
                    if(!ref.empty())
                    {
                        const auto index=rng()%ref.size();const auto k=ref[index];const auto before=l.Get();
                        check(flow.Remove(k));ref.erase(ref.begin()+static_cast<std::ptrdiff_t>(index));
                        check(l.Get().Cash==before.Cash&&l.Get().Shelf==before.Shelf);check(!flow.Remove(k));
                    }
                    break;
            }
            check(flow.Count()==ref.size());check(flow.Count()<=CustomerQueue::Max);check(static_cast<Amount>(flow.Count())<=l.Get().Shelf);
            check(flow.Front()==(ref.empty()?0:ref.front()));check(flow.At(flow.Count())==0);
            std::unordered_set<CustomerQueue::Id> seen;
            for(std::size_t k=0;k<ref.size();++k){check(flow.At(k)==ref[k]);check(flow.Index(ref[k])==static_cast<int>(k));check(seen.insert(flow.At(k)).second);}
            Ledger restored;check(restored.Restore(l.Get()));
        }
    }
    std::cout<<checks<<" checks passed (100000 deterministic mixed queue/economy transitions).\n";
}
