#include "StoreCustomerCharacter.h"
#include "StoreCustomerAIController.h"
#include "StoreShelfRack.h"
#include "CheckoutCounter.h"
#include "MarketFixture.h"
#include "Components/InstancedStaticMeshComponent.h"

AStoreCustomerCharacter::AStoreCustomerCharacter()
{
    CarriedBagMesh=CarryBagComponent();
    AIControllerClass=AStoreCustomerAIController::StaticClass();
    AutoPossessAI=EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AStoreCustomerCharacter::InitializeShoppingTrip(const TArray<AStoreShelfRack*>& StoreShelves,
    const TArray<ACheckoutCounter*>& StoreCounters,const FVector& InStoreExitLocation,int32 MinItemsToBuy,int32 MaxItemsToBuy)
{
    if(bInitialized) return;
    bInitialized=true;
    for(auto* Shelf:StoreShelves) if(IsValid(Shelf) && Shelf->GetWorld()==GetWorld()) Shelves.AddUnique(Shelf);
    for(auto* Counter:StoreCounters) if(IsValid(Counter) && Counter->GetWorld()==GetWorld()) Counters.AddUnique(Counter);
    bUsesCounterList=!StoreCounters.IsEmpty();
    ExitPoint=InStoreExitLocation;
    const int32 Min=FMath::Clamp(MinItemsToBuy,1,6);
    TargetCount=FMath::RandRange(Min,FMath::Clamp(MaxItemsToBuy,Min,6));
    bWantsCard=CardPaymentProbability>=1.f || (CardPaymentProbability>0.f && FMath::FRand()<CardPaymentProbability);
    if(!bManagedByStore && !Id) Initialize(GetUniqueID(),175.f,GetUniqueID()%15);
    if(!GetController()) SpawnDefaultController();
}

void AStoreCustomerCharacter::SetPath(const TArray<FVector>& Points,double ArrivalRadius)
{
    if(auto* AI=Cast<AStoreCustomerAIController>(GetController())) AI->FollowStoreRoute(Points,ArrivalRadius);
    else Super::SetPath(Points,ArrivalRadius);
}
void AStoreCustomerCharacter::Tick(float DeltaSeconds)
{
    if(GetController<AStoreCustomerAIController>()) ACharacter::Tick(DeltaSeconds);
    else Super::Tick(DeltaSeconds);
}

bool AStoreCustomerCharacter::AllowsCounter(const AMarketFixture& Fixture) const
{
    return !bUsesCounterList || Counters.ContainsByPredicate([&Fixture](auto Counter)
    { return Counter.IsValid() && Counter->GetQueueFixture()==&Fixture; });
}

void AStoreCustomerCharacter::StartQueueWait()
{
    AIState=ECustomerAIState::MovingToCheckout;
    CurrentQueueWaitSeconds=0.f;
    WaitRemaining=FMath::Max(0.f,MaxQueuePatienceSeconds);
}
void AStoreCustomerCharacter::SetWaitingAtTill()
{
    if(AIState!=ECustomerAIState::AtCheckoutActive) AIState=ECustomerAIState::WaitingInQueue;
}
void AStoreCustomerCharacter::SetCheckoutActive()
{
    if(!bConcluded) AIState=ECustomerAIState::AtCheckoutActive;
}
bool AStoreCustomerCharacter::AdvanceQueueWait(float DeltaSeconds)
{
    if(AIState!=ECustomerAIState::WaitingInQueue) return true;
    CurrentQueueWaitSeconds+=FMath::Max(0.f,DeltaSeconds);
    WaitRemaining=FMath::Max(0.f,MaxQueuePatienceSeconds-CurrentQueueWaitSeconds);
    return CurrentQueueWaitSeconds<MaxQueuePatienceSeconds;
}
void AStoreCustomerCharacter::ConcludeVisit(bool bPurchased,const TCHAR* Reason,int32 ReputationDelta)
{
    if(bConcluded) return;
    bConcluded=true;
    AIState=ECustomerAIState::LeavingStore;
    if(!bPurchased) BasketItems.Reset();
    if(bPurchased) OnCustomerReputationEvent.Broadcast(2,FText::FromString(TEXT("Client satisfait")));
    else if(ReputationDelta && Reason) OnCustomerReputationEvent.Broadcast(ReputationDelta,FText::FromString(Reason));
}
void AStoreCustomerCharacter::NotifyLeftStore()
{
    if(bLeft) return;
    bLeft=true;
    OnCustomerLeftStore.Broadcast(this);
}

void AStoreCustomerCharacter::AdvanceAuthoredTrip(float DeltaSeconds)
{
    if(!bInitialized || bManagedByStore) return;
    if(bConcluded)
    {
        if(ReachedDestination() || IsRouteStalled()) { NotifyLeftStore(); Destroy(); }
        return;
    }
    switch(AIState)
    {
        case ECustomerAIState::MovingToShelf: ApproachShelf(); break;
        case ECustomerAIState::PickingProduct: AdvanceTake(DeltaSeconds); break;
        case ECustomerAIState::MovingToCheckout:
        case ECustomerAIState::WaitingInQueue:
        case ECustomerAIState::AtCheckoutActive: AdvanceInQueue(DeltaSeconds); break;
        case ECustomerAIState::LeavingStore: break;
    }
}

void AStoreCustomerCharacter::ApproachShelf()
{
    if(IsRouteStalled()) { FinishAuthoredTrip(false,TEXT("Produit introuvable"),-2); return; }
    auto* Rack=TargetRack.Get();
    if(!Rack || Rack->GetAvailableStock()<=0)
    {
        TArray<AStoreShelfRack*> Available;
        for(auto Candidate:Shelves) if(Candidate.IsValid() && Candidate->GetAvailableStock()>0) Available.Add(Candidate.Get());
        if(Available.IsEmpty())
        {
            if(BasketItems.IsEmpty()) FinishAuthoredTrip(false,TEXT("Rayons vides"),-2);
            else ApproachCounter();
            return;
        }
        Rack=Available[FMath::RandRange(0,Available.Num()-1)];
        TargetRack=Rack;
        Stage=EMarketCustomerStage::Picking;
        SetPath({Rack->GetCustomerStandLocation()});
    }
    const FVector Stand=Rack->GetCustomerStandLocation();
    if(FVector::DistSquared2D(GetActorLocation(),Stand)>4.)
    {
        if(ReachedDestination()) SetPath({Stand});
        return;
    }
    FTransform Source;
    const auto& Product=Rack->GetStockedProduct();
    if(!Rack->ProductISM->GetInstanceTransform(Rack->GetAvailableStock()-1,Source,true))
    {
        FinishAuthoredTrip(false,TEXT("Produit introuvable"),-2);
        return;
    }
    SetPath({});
    Face(Source.GetLocation());
    TArray<UStaticMesh*> Meshes;
    for(const auto& Item:BasketItems) Meshes.Add(Item.ProductMesh.Get());
    Meshes.Add(Product.ProductMesh.Get());
    if(!StartMeshPickup(Meshes,Source)) { FinishAuthoredTrip(false,TEXT("Produit introuvable"),-2); return; }
    ReachingForProduct=Product.ProductID;
    AIState=ECustomerAIState::PickingProduct;
}

void AStoreCustomerCharacter::AdvanceTake(float DeltaSeconds)
{
    bool bLifted=false;
    const bool bFinished=AdvanceShelfPickup(DeltaSeconds,bLifted);
    if(bLifted)
    {
        auto* Rack=TargetRack.Get();
        FCheckoutProductData Item;
        FGuid Ticket;
        if(!Rack || Rack->GetStockedProduct().ProductID!=ReachingForProduct || !Rack->TryReserveOneProduct(Item,Ticket))
        {
            FinishAuthoredTrip(false,TEXT("Produit introuvable"),-2);
            return;
        }
        ReservedItems.Add({Rack,Ticket});
        BasketItems.Add(MoveTemp(Item));
    }
    if(!bFinished) return;
    TargetRack.Reset();
    if(BasketItems.Num()>=TargetCount) ApproachCounter();
    else AIState=ECustomerAIState::MovingToShelf;
}

void AStoreCustomerCharacter::ApproachCounter()
{
    TArray<ACheckoutCounter*> Available;
    for(auto Counter:Counters) if(Counter.IsValid() && !Counter->GetQueueFixture()) Available.Add(Counter.Get());
    Available.StableSort([](const ACheckoutCounter& A,const ACheckoutCounter& B){return A.GetQueueCount()<B.GetQueueCount();});
    for(auto* Counter:Available)
    {
        if(!Counter->JoinQueue(this,BasketItems,WantsCardPayment())) continue;
        Counter->OnCheckoutFinished.AddDynamic(this,&AStoreCustomerCharacter::AuthoredCheckoutFinished);
        TargetCounter=Counter;
        Stage=EMarketCustomerStage::QueueTransit;
        StartQueueWait();
        return;
    }
    FinishAuthoredTrip(false,TEXT("Caisse pleine"),-4);
}

void AStoreCustomerCharacter::AdvanceInQueue(float DeltaSeconds)
{
    auto* Counter=TargetCounter.Get();
    const int32 Index=Counter?Counter->GetCustomerQueueIndex(this):INDEX_NONE;
    if(Index==INDEX_NONE) { FinishAuthoredTrip(false,TEXT("Caisse pleine"),-4); return; }
    if(IsRouteStalled())
    {
        Counter->LeaveQueue(this);
        if(!bConcluded) FinishAuthoredTrip(false,TEXT("Caisse pleine"),-4);
        return;
    }
    if(!AdvanceQueueWait(DeltaSeconds))
    {
        bPatienceExpired=true;
        Counter->LeaveQueue(this);
        if(!bConcluded) FinishAuthoredTrip(false,TEXT("Attente trop longue"),-5);
        return;
    }
    const FVector Target=Counter->GetQueueSlotWorldLocation(Index);
    if(!QueueTarget.IsSet() || !Target.Equals(QueueTarget.GetValue(),1.))
    {
        QueueTarget=Target;
        SetPath({Target});
        if(AIState!=ECustomerAIState::AtCheckoutActive) AIState=ECustomerAIState::MovingToCheckout;
        Stage=EMarketCustomerStage::QueueTransit;
    }
    if(FVector::DistSquared2D(GetActorLocation(),Target)<=4.)
    {
        if(!ReachedDestination()) SetPath({});
        Stage=EMarketCustomerStage::QueueWaiting;
        SetWaitingAtTill();
        Face(Counter->GetActorLocation());
    }
}

void AStoreCustomerCharacter::AuthoredCheckoutFinished(AActor* CustomerActor,bool bPurchased,int32 FrozenTotalCents)
{
    if(CustomerActor!=this || bConcluded) return;
    FinishAuthoredTrip(bPurchased,bPatienceExpired?TEXT("Attente trop longue"):TEXT("Caisse pleine"),bPatienceExpired?-5:-4);
}

void AStoreCustomerCharacter::SettleReservedItems(bool bPurchased)
{
    for(const auto& Item:ReservedItems)
    {
        if(auto* Rack=Item.Rack.Get())
        {
            if(bPurchased) Rack->CommitReservedProduct(Item.Ticket);
            else Rack->ReturnReservedProduct(Item.Ticket);
        }
    }
    ReservedItems.Reset();
}

void AStoreCustomerCharacter::FinishAuthoredTrip(bool bPurchased,const TCHAR* Reason,int32 ReputationDelta)
{
    if(bConcluded) return;
    if(auto* Counter=TargetCounter.Get()) Counter->OnCheckoutFinished.RemoveDynamic(this,&AStoreCustomerCharacter::AuthoredCheckoutFinished);
    TargetCounter.Reset();
    SettleReservedItems(bPurchased);
    if(bPurchased) TakeCheckoutBag();
    else SetBasketProducts(0,0);
    Stage=EMarketCustomerStage::Leaving;
    SetPath({ExitPoint},2.);
    ConcludeVisit(bPurchased,Reason,ReputationDelta);
}

void AStoreCustomerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if(auto* Counter=TargetCounter.Get())
    {
        Counter->OnCheckoutFinished.RemoveDynamic(this,&AStoreCustomerCharacter::AuthoredCheckoutFinished);
        Counter->LeaveQueue(this);
    }
    SettleReservedItems(false);
    Super::EndPlay(EndPlayReason);
}
