#include "CheckoutCounter.h"
#include "MarketCheckoutCounter.h"
#include "MarketCustomer.h"
#include "MarketGameMode.h"
#include "StoreCustomerCharacter.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ACheckoutCounter::ACheckoutCounter()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Poste")));
}

AMarketFixture* ACheckoutCounter::GetQueueFixture() const
{
    return Fixture.Get();
}

int32 ACheckoutCounter::GetQueueCount() const
{
    if(!Fixture.IsValid()) return LocalQueue.Num();
    const auto* Mode=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    return Mode?Mode->CheckoutQueueCount(*Fixture.Get()):0;
}

int32 ACheckoutCounter::GetCustomerQueueIndex(AActor* CustomerActor) const
{
    if(!Fixture.IsValid()) return LocalIndex(CustomerActor);
    const auto* Mode=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    return Mode?Mode->CheckoutQueueIndex(*Fixture.Get(),Cast<AMarketCustomer>(CustomerActor)):INDEX_NONE;
}

FVector ACheckoutCounter::DefaultQueueSlot(int32 Index)
{
    return FVector(-72.,-45.-double(Index)*90.,0.);
}

FVector ACheckoutCounter::GetQueueSlotWorldLocation(int32 Index) const
{
    if(Index<0) return FVector::ZeroVector;
    const FVector Offset=QueueSlots.IsValidIndex(Index)?QueueSlots[Index]:DefaultQueueSlot(Index);
    return GetActorTransform().TransformPosition(Offset);
}

void ACheckoutCounter::LeaveQueue(AActor* CustomerActor)
{
    if(!Fixture.IsValid()) {FinishLocalTicket(LocalIndex(CustomerActor),false);return;}
    if(auto* Mode=GetWorld()->GetAuthGameMode<AMarketGameMode>()) Mode->LeaveCheckoutQueue(*Fixture.Get(),Cast<AMarketCustomer>(CustomerActor));
}

int32 ACheckoutCounter::LocalIndex(const AActor* Customer) const
{
    return Customer?LocalQueue.IndexOfByPredicate([Customer](const FStoreCounterTicket& Ticket){return Ticket.Customer==Customer;}):INDEX_NONE;
}

bool ACheckoutCounter::JoinQueue(AActor* CustomerActor,const TArray<FCheckoutProductData>& Ticket,bool bPayByCard)
{
    if(Fixture.IsValid() || bClosingQueue || !GetWorld() || !IsValid(CustomerActor) || CustomerActor==this ||
        CustomerActor->GetWorld()!=GetWorld() || Ticket.IsEmpty() || LocalQueue.Num()>=int32(Market::CustomerQueue::Max)) return false;
    int64 Total=0;
    for(const auto& Line:Ticket)
    {
        if(Line.ProductID<0 || Line.FrozenPriceCents<=0) return false;
        Total+=Line.FrozenPriceCents;
        if(Total>MAX_int32) return false;
    }
    for(TActorIterator<ACheckoutCounter> It(GetWorld());It;++It)
        if(It->GetCustomerQueueIndex(CustomerActor)!=INDEX_NONE) return false;
    auto& Entry=LocalQueue.AddDefaulted_GetRef();
    Entry.Customer=CustomerActor; Entry.Lines=Ticket; Entry.TotalCents=int32(Total); Entry.bPayByCard=bPayByCard;
    CustomerActor->OnDestroyed.AddUniqueDynamic(this,&ACheckoutCounter::QueuedActorDestroyed);
    CustomerActor->OnEndPlay.AddUniqueDynamic(this,&ACheckoutCounter::QueuedActorEnded);
    return true;
}

AActor* ACheckoutCounter::GetNextCustomer(int32& FrozenTotalCents) const
{
    FrozenTotalCents=LocalQueue.IsEmpty()?0:LocalQueue[0].TotalCents;
    return LocalQueue.IsEmpty()?nullptr:LocalQueue[0].Customer.Get();
}

bool ACheckoutCounter::BeginCheckout(AActor* CustomerActor)
{
    if(!IsValid(CustomerActor) || LocalQueue.IsEmpty() || LocalQueue[0].Customer!=CustomerActor ||
        LocalSession.State!=ECheckoutState::Idle || FVector::DistSquared2D(CustomerActor->GetActorLocation(),GetQueueSlotWorldLocation(0))>FMath::Square(90.))
        return false;
    const auto& Ticket=LocalQueue[0];
    FCheckoutSession Session;
    Session.State=ECheckoutState::Scanning;
    Session.CustomerId=uint64(CustomerActor->GetUniqueID())+1;
    for(const auto& Product:Ticket.Lines)
    {
        auto& Line=Session.Items.AddDefaulted_GetRef();
        Line.PriceCents=Product.FrozenPriceCents;
    }
    const auto Method=Ticket.bPayByCard?ECheckoutPayment::Card:ECheckoutPayment::Cash;
    for(int32 I=0;I<Session.Items.Num();++I) if(!Session.Scan(I,Method)) return false;
    if(!Session.AcceptPayment() || Session.TotalCents!=Ticket.TotalCents) return false;
    LocalSession=MoveTemp(Session);
    if(auto* Shopper=Cast<AStoreCustomerCharacter>(CustomerActor)) Shopper->SetCheckoutActive();
    return true;
}

bool ACheckoutCounter::ValidateCheckout(AActor* CustomerActor,int32 AmountCents)
{
    if(!IsValid(CustomerActor) || LocalQueue.IsEmpty() || LocalQueue[0].Customer!=CustomerActor ||
        LocalSession.TotalCents!=AmountCents || (LocalSession.State!=ECheckoutState::CashChange &&
        LocalSession.State!=ECheckoutState::CardProcessing)) return false;
    if(LocalSession.State==ECheckoutState::CashChange)
    {
        for(const int32 Coin:FCheckoutSession::Denominations)
            while(LocalSession.RequiredChangeCents-LocalSession.ComposedChangeCents>=Coin)
                if(!LocalSession.ChangeCash(Coin,false)) return false;
        if(LocalSession.ComposedChangeCents!=LocalSession.RequiredChangeCents) return false;
    }
    LocalSession.State=ECheckoutState::Completed;
    FinishLocalTicket(0,true);
    return true;
}

void ACheckoutCounter::FinishLocalTicket(int32 Index,bool bPurchased)
{
    if(!LocalQueue.IsValidIndex(Index)) return;
    auto* Customer=LocalQueue[Index].Customer.Get();
    const int32 Total=LocalQueue[Index].TotalCents;
    LocalQueue.RemoveAt(Index);
    if(!Index) LocalSession={};
    if(Customer)
    {
        Customer->OnDestroyed.RemoveDynamic(this,&ACheckoutCounter::QueuedActorDestroyed);
        Customer->OnEndPlay.RemoveDynamic(this,&ACheckoutCounter::QueuedActorEnded);
        OnCheckoutFinished.Broadcast(Customer,bPurchased,Total);
    }
}

void ACheckoutCounter::QueuedActorDestroyed(AActor* Actor)
{
    FinishLocalTicket(LocalIndex(Actor),false);
}
void ACheckoutCounter::QueuedActorEnded(AActor* Actor,EEndPlayReason::Type Reason)
{
    FinishLocalTicket(LocalIndex(Actor),false);
}
void ACheckoutCounter::EndPlay(const EEndPlayReason::Type Reason)
{
    bClosingQueue=true;
    while(!LocalQueue.IsEmpty()) FinishLocalTicket(0,false);
    Super::EndPlay(Reason);
}

int32 AMarketGameMode::CheckoutQueueCount(const AMarketFixture& Fixture) const
{
    const auto* Lane=CheckoutLanes.Find(&Fixture);
    return Lane?int32(Lane->Queue.Count()):0;
}

int32 AMarketGameMode::CheckoutQueueIndex(const AMarketFixture& Fixture,const AMarketCustomer* Customer) const
{
    if(!IsValid(Customer) || FindCustomer(Customer->Id)!=Customer) return INDEX_NONE;
    const auto* Lane=CheckoutLanes.Find(&Fixture);
    return Lane?Lane->Queue.Index(Customer->Id):INDEX_NONE;
}

void AMarketGameMode::LeaveCheckoutQueue(const AMarketFixture& Fixture,AMarketCustomer* Customer)
{
    if(CheckoutQueueIndex(Fixture,Customer)!=INDEX_NONE && TillFor(Customer->Id)==&Fixture)
        CheckoutAbandoned(Customer,TEXT("File quittée"));
}

FVector AMarketGameMode::QueuePointFor(uint64 CustomerId) const
{
    const auto* Till=TillFor(CustomerId);
    const auto* Lane=CheckoutLanes.Find(Till);
    const int32 Index=Lane?Lane->Queue.Index(CustomerId):INDEX_NONE;
    if(!Till || Index==INDEX_NONE) return FVector::ZeroVector;
    if(const auto* Counter=Till->CheckoutCounter()) return Counter->GetQueueSlotWorldLocation(Index);
    return Till->GetActorTransform().TransformPosition(ACheckoutCounter::DefaultQueueSlot(Index));
}
