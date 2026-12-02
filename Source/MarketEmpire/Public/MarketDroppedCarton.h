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
    static bool IsPlayableFloorPoint(const FVector& Point);
    FVector GetCartonBase() const;
    bool IsReadyToPickUp() const { return bOnFloor; }
    FSimpleMulticastDelegate OnSettled;
private:
    UPROPERTY() TObjectPtr<UBoxComponent> Collision;
    UPROPERTY() TObjectPtr<USceneComponent> Scene;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flaps;
    TWeakObjectPtr<UMarketCartonDeposit> DiscardDeposit;
    FTransform ThrowStart;
    FTransform DepositLanding;
    FVector LastFloorLocation=FVector::ZeroVector;
    float LastFloorYaw=0.f;
    float StartLid=0.f;
    float Elapsed=0.f;
    bool bOnFloor=false;
    bool bDiscarding=false;
    bool bSaveOnRest=false;
    void SetBasePose(const FTransform& Base);
    void UpdateDiscard();
};
