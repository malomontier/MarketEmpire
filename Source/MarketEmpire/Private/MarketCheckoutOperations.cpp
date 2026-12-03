#include "MarketGameMode.h"
#include "MarketCharacter.h"
#include "MarketCustomer.h"
#include "StoreCustomerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
ECheckoutPayment ChoosePayment(const AMarketCustomer* Customer)
{
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("MarketCheckoutCardQA"))) return ECheckoutPayment::Card;
    if(FParse::Param(FCommandLine::Get(),TEXT("MarketCheckoutCashQA"))) return ECheckoutPayment::Cash;
#endif
    if(const auto* Shopper=Cast<AStoreCustomerCharacter>(Customer))
        return Shopper->WantsCardPayment()?ECheckoutPayment::Card:ECheckoutPayment::Cash;
    return FMath::RandBool()?ECheckoutPayment::Card:ECheckoutPayment::Cash;
}
}

AMarketFixture* AMarketGameMode::ShortestQueue(const AStoreCustomerCharacter* Shopper) const
{
    const auto* Controller=GetWorld()->GetFirstPlayerController();
    const auto* Player=Controller?Cast<AMarketCharacter>(Controller->GetPawn()):nullptr;
    AMarketFixture* Best=nullptr;
    int32 Shortest=MAX_int32;
    bool bBestStaffed=false;
    auto Consider=[&](AMarketFixture* Till)
    {
        if(!IsValid(Till) || Till->Station()!=EMarketStation::Checkout || Till->IsFurniturePacked() || Till->IsBeingPositioned()) return;
        if(Shopper && !Shopper->AllowsCounter(*Till)) return;
        const auto* Lane=CheckoutLanes.Find(Till);
        const int32 Count=Lane?int32(Lane->Queue.Count()):0;
        if(Count>=int32(Market::CustomerQueue::Max)) return;
        const bool bStaffed=IsCashierAssigned(*Till) || (Player && Player->IsOperatingCheckout(Till));
        if(Count<Shortest || (Count==Shortest && bStaffed && !bBestStaffed))
        {
            Best=Till;
            Shortest=Count;
            bBestStaffed=bStaffed;
        }
    };
    Consider(Checkout);
    for(auto& Fixture:Installed) Consider(Fixture.Get());
    return Best;
}

int32 AMarketGameMode::QueueCount() const
{
    int32 Count=0;
    for(const auto& Entry:CheckoutLanes) Count+=int32(Entry.Value.Queue.Count());
    return Count;
}

int32 AMarketGameMode::CheckoutPost(const AMarketFixture& Fixture) const
{
    if(&Fixture==Checkout) return 0;
    const int32 Index=Installed.IndexOfByKey(&Fixture);
    return Index==INDEX_NONE?INDEX_NONE:Index+1;
}

bool AMarketGameMode::IsCashierAssigned(const AMarketFixture& Fixture) const
{
    return PhysicalStock.CashierPosts.Contains(CheckoutPost(Fixture));
}

bool AMarketGameMode::CheckoutBusy(const AMarketFixture& Fixture) const
{
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Player=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
    const auto* Lane=CheckoutLanes.Find(&Fixture);
    return IsCashierAssigned(Fixture) || (Player && Player->IsOperatingCheckout(&Fixture)) ||
        (Lane && (Lane->Queue.Count()>0 || Lane->Session.State!=ECheckoutState::Idle));
}

const FCheckoutSession* AMarketGameMode::CheckoutSession(const AMarketFixture& Fixture) const
{
    const auto* Lane=CheckoutLanes.Find(&Fixture);
    return Lane && Lane->Session.State!=ECheckoutState::Idle?&Lane->Session:nullptr;
}

AMarketCustomer* AMarketGameMode::CheckoutCustomer(const AMarketFixture& Fixture) const
{
    const auto* Session=CheckoutSession(Fixture);
    return Session?FindCustomer(Session->CustomerId):nullptr;
}

bool AMarketGameMode::ScanCheckoutItem(const AMarketFixture& Fixture,int32 Index)
{
    auto* Lane=CheckoutLanes.Find(&Fixture);
    if(!bTransactionsAllowed || bSavePending || !Lane) return false;
    auto& Session=Lane->Session;
    const auto Method=Session.ScannedLines.Num()+1==Session.Items.Num()?ChoosePayment(FindCustomer(Session.CustomerId)):Session.PaymentMethod;
    if(!Session.Scan(Index,Method)) return false;
    if(Session.State==ECheckoutState::PaymentSelection)
        if(auto* Customer=FindCustomer(Session.CustomerId)) Customer->OfferCheckoutAt(Fixture.GetActorTransform().TransformPosition({-35,-26,114}));
    return true;
}

bool AMarketGameMode::AcceptCheckoutPayment(const AMarketFixture& Fixture)
{
    auto* Lane=CheckoutLanes.Find(&Fixture);
    return bTransactionsAllowed && !bSavePending && Lane && Lane->Session.AcceptPayment();
}

bool AMarketGameMode::SubmitCheckoutCard(const AMarketFixture& Fixture,int32 Cents)
{
    auto* Lane=CheckoutLanes.Find(&Fixture);
    if(!bTransactionsAllowed || bSavePending || !Lane || Lane->Session.State!=ECheckoutState::CardProcessing) return false;
    if(Cents!=Lane->Session.TotalCents) { Status=TEXT("Montant incorrect"); return false; }
    return SettleCheckout(Fixture,*Lane);
}

bool AMarketGameMode::ChangeCheckoutCash(const AMarketFixture& Fixture,int32 Value,bool bRemove)
{
    auto* Lane=CheckoutLanes.Find(&Fixture);
    return bTransactionsAllowed && !bSavePending && Lane && Lane->Session.ChangeCash(Value,bRemove);
}

bool AMarketGameMode::ConfirmCheckoutCash(const AMarketFixture& Fixture)
{
    auto* Lane=CheckoutLanes.Find(&Fixture);
    if(!bTransactionsAllowed || bSavePending || !Lane || Lane->Session.State!=ECheckoutState::CashChange) return false;
    if(Lane->Session.RequiredChangeCents!=Lane->Session.ComposedChangeCents)
    {
        Status=TEXT("Montant à rendre incorrect");
        return false;
    }
    return SettleCheckout(Fixture,*Lane);
}

bool AMarketGameMode::SettleCheckout(const AMarketFixture& Fixture,FCheckoutLane& Lane)
{
    auto& Session=Lane.Session;
    auto* Customer=FindCustomer(Session.CustomerId);
    const auto* Basket=Reservations.Find(Session.CustomerId);
    if(!Customer || !Basket || Basket->Till.Get()!=&Fixture || Lane.Queue.Front()!=Session.CustomerId ||
        Session.ScannedLines.Num()!=Basket->Count() || Basket->AcceptedTotal!=Session.TotalCents) return false;
    if(PayBasket(*Customer,*Basket)!=Market::Result::Ok) return false;
    Session.State=ECheckoutState::Completed;
    Lane.Seconds=1.2f;
    Status=TEXT("Paiement approuvé · +1 XP magasin");
    bCustomerReady=false;
    for(const auto& Entry:CheckoutLanes)
        if(Entry.Value.Session.State!=ECheckoutState::Idle && Entry.Value.Session.State!=ECheckoutState::Completed) bCustomerReady=true;
    SavePlayerAction();
    return true;
}

void AMarketGameMode::CheckoutAbandoned(AMarketCustomer* Customer,const TCHAR* Reason)
{
    if(!IsValid(Customer) || Customer->Stage==EMarketCustomerStage::Leaving) return;
    const int32 Delta=FCString::Strcmp(Reason,TEXT("Caisse pleine"))==0?-4:-5;
    BeginExit(Customer,false,Reason,Delta);
}

bool AMarketGameMode::HireCashier()
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending) return false;
    if(!Ledger.CashierUnlocked()) { Status=TEXT("Niveau 2 et cinq tickets encaissés requis."); return false; }
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Player=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
    auto Available=[&](AMarketFixture* Till)
    {
        return IsValid(Till) && Till->Station()==EMarketStation::Checkout && !Till->IsFurniturePacked() &&
            !Till->IsBeingPositioned() && !IsCashierAssigned(*Till) && !(Player && Player->IsOperatingCheckout(Till));
    };
    AMarketFixture* Till=Checkout;
    if(!Available(Till))
    {
        Till=nullptr;
        for(const auto& F:Installed) if(Available(F.Get())) { Till=F.Get(); break; }
    }
    if(!Till) { Status=TEXT("Installez une caisse libre pour affecter un employé."); return false; }
    const int32 Post=CheckoutPost(*Till);
    PhysicalStock.CashierPosts.Add(Post);
    if(!SaveSession()) { PhysicalStock.CashierPosts.Remove(Post); Status=TEXT("Recrutement annulé : sauvegarde impossible."); return false; }
    UpdateCashiers();
    Status=TEXT("Caissier recruté et en poste.");
    Refresh();
    return true;
}

void AMarketGameMode::UpdateCashiers()
{
    for(int32 Post:PhysicalStock.CashierPosts)
    {
        AMarketFixture* Till=Post==0?Checkout.Get():Installed.IsValidIndex(Post-1)?Installed[Post-1].Get():nullptr;
        if(!IsValid(Till)) continue;
        auto& Lane=CheckoutLanes.FindOrAdd(Till);
        if(Lane.Cashier.IsValid()) continue;
        const FVector Position=Till->GetActorTransform().TransformPosition({75,9,0});
        auto* Worker=GetWorld()->SpawnActor<AMarketCustomer>(Position,Till->GetActorRotation()+FRotator(0,180,0));
        if(Worker)
        {
            Worker->Initialize(0,150.f,1);
            Worker->UnloadAtCheckout();
            Lane.Cashier=Worker;
        }
    }
}

void AMarketGameMode::UpdateCheckouts(float DeltaSeconds)
{
    UpdateCashiers();
    const bool bPreviouslyReady=bCustomerReady;
    bCustomerReady=false;
    for(auto It=CheckoutLanes.CreateIterator();It;++It)
    {
        const auto* Till=It.Key().Get();
        auto& Lane=It.Value();
        if(!Till) { if(auto* Worker=Lane.Cashier.Get()) Worker->Destroy(); It.RemoveCurrent(); continue; }
        auto& Session=Lane.Session;
        Lane.Seconds-=DeltaSeconds;
        if(Session.State==ECheckoutState::Completed && Lane.Seconds<=0.f) Session={};
        if(Session.State==ECheckoutState::Idle)
        {
            auto* Customer=FindCustomer(Lane.Queue.Front());
            if(!Customer || Customer->Stage!=EMarketCustomerStage::QueueWaiting || !Customer->ReachedDestination() ||
                FVector::DistSquared2D(Customer->GetActorLocation(),QueuePointFor(Customer->Id))>4.) continue;
            const auto* Basket=Reservations.Find(Customer->Id);
            if(!Basket || Basket->Lines.Num()!=Basket->Count() || Basket->Lines.IsEmpty()) continue;
            Session.CustomerId=Customer->Id;
            Session.Items=Basket->Lines;
            Session.State=ECheckoutState::CustomerArriving;
            Customer->UnloadAtCheckout();
            Lane.Seconds=.25f;
        }
        else if(Session.State==ECheckoutState::CustomerArriving && Lane.Seconds<=0.f)
        {
            Session.State=ECheckoutState::Scanning;
            Lane.Seconds=1.4f;
        }
        else if(Lane.Cashier.IsValid() && !bSavePending && Lane.Seconds<=0.f)
        {
            switch(Session.State)
            {
                case ECheckoutState::Scanning:
                {
                    int32 Index=Session.Items.IndexOfByPredicate([](const FCheckoutLine& Item){return !Item.bScanned;});
                    ScanCheckoutItem(*Till,Index);
                    break;
                }
                case ECheckoutState::PaymentSelection: AcceptCheckoutPayment(*Till); break;
                case ECheckoutState::CardProcessing: SubmitCheckoutCard(*Till,Session.TotalCents); break;
                case ECheckoutState::CashChange:
                {
                    if(Session.ComposedChangeCents==Session.RequiredChangeCents) ConfirmCheckoutCash(*Till);
                    else if(Session.ComposedChangeCents>Session.RequiredChangeCents)
                    {
                        const int32 Slot=Session.ChangeCounts.IndexOfByPredicate([](int32 Count){return Count>0;});
                        if(Slot!=INDEX_NONE) ChangeCheckoutCash(*Till,FCheckoutSession::Denominations[Slot],true);
                    }
                    else
                    {
                        for(int32 Value:FCheckoutSession::Denominations)
                            if(Value<=Session.RequiredChangeCents-Session.ComposedChangeCents) { ChangeCheckoutCash(*Till,Value,false); break; }
                    }
                    break;
                }
                default: break;
            }
            if(Session.State!=ECheckoutState::Completed) Lane.Seconds=Session.State==ECheckoutState::CashChange?.25f:1.4f;
        }
        if(Session.State!=ECheckoutState::Idle && Session.State!=ECheckoutState::Completed) bCustomerReady=true;
    }
    if(bPreviouslyReady!=bCustomerReady) Refresh();
}
