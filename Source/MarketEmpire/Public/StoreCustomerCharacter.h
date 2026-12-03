#pragma once
#include "MarketCustomer.h"
#include "CheckoutTypes.h"
#include "StoreCustomerCharacter.generated.h"

class ACheckoutCounter;
class AMarketFixture;
class AStoreShelfRack;
class AStoreCustomerCharacter;

UENUM(BlueprintType)
enum class ECustomerAIState : uint8
{
    MovingToShelf, PickingProduct, MovingToCheckout, WaitingInQueue, AtCheckoutActive, LeavingStore
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCustomerReputationEvent,int32,Delta,const FText&,Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCustomerLeftStore,AStoreCustomerCharacter*,Customer);

UCLASS(Blueprintable)
class MARKETEMPIRE_API AStoreCustomerCharacter : public AMarketCustomer
{
    GENERATED_BODY()
public:
    AStoreCustomerCharacter();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Client") TObjectPtr<UStaticMeshComponent> CarriedBagMesh;
    UPROPERTY(VisibleInstanceOnly,BlueprintReadOnly,Category="Client") ECustomerAIState AIState=ECustomerAIState::MovingToShelf;
    UPROPERTY(VisibleInstanceOnly,BlueprintReadOnly,Category="Client") TArray<FCheckoutProductData> BasketItems;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Client",meta=(ClampMin="0")) float MaxQueuePatienceSeconds=45.f;
    UPROPERTY(VisibleInstanceOnly,BlueprintReadOnly,Category="Client") float CurrentQueueWaitSeconds=0.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Client",meta=(ClampMin="0",ClampMax="1")) float CardPaymentProbability=.5f;
    UPROPERTY(BlueprintAssignable,Category="Client") FOnCustomerReputationEvent OnCustomerReputationEvent;
    UPROPERTY(BlueprintAssignable,Category="Client") FOnCustomerLeftStore OnCustomerLeftStore;

    UFUNCTION(BlueprintCallable,Category="Client")
    void InitializeShoppingTrip(const TArray<AStoreShelfRack*>& StoreShelves,const TArray<ACheckoutCounter*>& StoreCounters,
        const FVector& InStoreExitLocation,int32 MinItemsToBuy=1,int32 MaxItemsToBuy=6);
    virtual void SetPath(const TArray<FVector>& Points,double ArrivalRadius=0.) override;
    void UseStoreInventory() { bManagedByStore=true; }
    bool WantsCardPayment() const { return bWantsCard; }
    void SetCheckoutActive();
    bool AllowsCounter(const AMarketFixture& Fixture) const;
    int32 PlannedItems() const { return TargetCount; }
    FVector ExitLocation() const { return ExitPoint; }
    void StartQueueWait();
    void SetWaitingAtTill();
    bool AdvanceQueueWait(float DeltaSeconds);
    void ConcludeVisit(bool bPurchased,const TCHAR* Reason,int32 ReputationDelta);
    void NotifyLeftStore();
private:
    friend class AStoreCustomerAIController;
    struct FPickReservation
    {
        TWeakObjectPtr<AStoreShelfRack> Rack;
        FGuid Ticket;
    };
    TArray<FPickReservation> ReservedItems;
    TWeakObjectPtr<AStoreShelfRack> TargetRack;
    TWeakObjectPtr<ACheckoutCounter> TargetCounter;
    TOptional<FVector> QueueTarget;
    int32 ReachingForProduct=INDEX_NONE;
    bool bManagedByStore=false, bPatienceExpired=false;
    void AdvanceAuthoredTrip(float DeltaSeconds);
    void ApproachShelf();
    void AdvanceTake(float DeltaSeconds);
    void ApproachCounter();
    void AdvanceInQueue(float DeltaSeconds);
    void FinishAuthoredTrip(bool bPurchased,const TCHAR* Reason,int32 ReputationDelta);
    void SettleReservedItems(bool bPurchased);
    UFUNCTION() void AuthoredCheckoutFinished(AActor* CustomerActor,bool bPurchased,int32 FrozenTotalCents);
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    UPROPERTY() TArray<TWeakObjectPtr<AStoreShelfRack>> Shelves;
    UPROPERTY() TArray<TWeakObjectPtr<ACheckoutCounter>> Counters;
    bool bUsesCounterList=false, bInitialized=false, bConcluded=false, bLeft=false, bWantsCard=false;
    int32 TargetCount=1;
    FVector ExitPoint=FVector(-1010,-65,0);
};
