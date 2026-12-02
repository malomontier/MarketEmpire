#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "GameFramework/Actor.h"
#include "MarketDroppedCarton.generated.h"

class UBoxComponent;
class UMarketCartonDeposit;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class MARKETEMPIRE_API ADroppedMarketCarton : public AActor
{
    GENERATED_BODY()
public:
    ADroppedMarketCarton();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void AnimateThrow(const FTransform& Start,const FVector& FloorLocation,float Yaw,float LidAlpha);
    void AnimateDiscard(const FTransform& Start,const FVector& Target,float Yaw,UMarketCartonDeposit* Deposit);
    void PlaceOnFloor(const FVector& FloorLocation,float Yaw);
    void SetContents(Market::Product SKU,int32 Count);
    static bool IsInteriorFloorPoint(const FVector& Point);
    bool IsReadyToPickUp() const { return bOnFloor; }
private:
    UPROPERTY() TObjectPtr<USceneComponent> Scene;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flaps;
    UPROPERTY() TObjectPtr<UBoxComponent> PickupTarget;
    FTransform ThrowStart;
    FVector LandingLocation=FVector::ZeroVector;
    float LandingYaw=0.f;
    float StartLid=0.f;
    float Elapsed=0.f;
    FVector GroundVelocity=FVector::ZeroVector;
    int32 RemainingContents=0;
    bool bOnFloor=false;
    bool bDiscardOnLanding=false;
    TWeakObjectPtr<UMarketCartonDeposit> DiscardDeposit;
    FTransform DepositLanding;
    void UpdateGroundPush(float DeltaSeconds);
};
