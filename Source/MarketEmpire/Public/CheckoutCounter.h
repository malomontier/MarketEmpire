#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheckoutTypes.h"
#include "MarketCheckoutSession.h"
#include "CheckoutCounter.generated.h"

class AMarketFixture;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCounterCheckoutFinished,AActor*,CustomerActor,bool,bPurchased,int32,FrozenTotalCents);

USTRUCT()
struct FStoreCounterTicket
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<AActor> Customer;
    UPROPERTY() TArray<FCheckoutProductData> Lines;
    int32 TotalCents=0;
    bool bPayByCard=false;
};

UCLASS(BlueprintType, Blueprintable)
class MARKETEMPIRE_API ACheckoutCounter : public AActor
{
    GENERATED_BODY()
public:
    ACheckoutCounter();
    UFUNCTION(BlueprintPure, Category="Caisse|File")
    int32 GetQueueCount() const;

    UFUNCTION(BlueprintPure, Category="Caisse|File", meta=(ToolTip="Rang à partir de zéro, ou -1 si ce client ne fait pas partie de cette file."))
    int32 GetCustomerQueueIndex(AActor* CustomerActor) const;

    UFUNCTION(BlueprintPure, Category="Caisse|File")
    FVector GetQueueSlotWorldLocation(int32 Index) const;

    UFUNCTION(BlueprintCallable, Category="Caisse|File")
    void LeaveQueue(AActor* CustomerActor);

    UFUNCTION(BlueprintCallable, Category="Caisse|Autonome")
    bool JoinQueue(AActor* CustomerActor,const TArray<FCheckoutProductData>& Ticket,bool bPayByCard);

    UFUNCTION(BlueprintPure, Category="Caisse|Autonome")
    AActor* GetNextCustomer(int32& FrozenTotalCents) const;

    UFUNCTION(BlueprintCallable, Category="Caisse|Autonome")
    bool BeginCheckout(AActor* CustomerActor);

    UFUNCTION(BlueprintCallable, Category="Caisse|Autonome", meta=(ToolTip="Valide uniquement le total exact en centimes du ticket en cours."))
    bool ValidateCheckout(AActor* CustomerActor,int32 AmountCents);

    UPROPERTY(BlueprintAssignable, Category="Caisse|Autonome")
    FCounterCheckoutFinished OnCheckoutFinished;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Caisse|File", meta=(MakeEditWidget="true", ToolTip="Positions locales depuis la tête de file. Les rangs non renseignés utilisent un espacement de 90 cm."))
    TArray<FVector> QueueSlots;

    AMarketFixture* GetQueueFixture() const;
    static FVector DefaultQueueSlot(int32 Index);

protected:
    TWeakObjectPtr<AMarketFixture> Fixture;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TArray<FStoreCounterTicket> LocalQueue;
    FCheckoutSession LocalSession;
    bool bClosingQueue=false;
    int32 LocalIndex(const AActor* Customer) const;
    void FinishLocalTicket(int32 Index,bool bPurchased);
    UFUNCTION() void QueuedActorDestroyed(AActor* Actor);
    UFUNCTION() void QueuedActorEnded(AActor* Actor,EEndPlayReason::Type Reason);
};
