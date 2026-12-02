#pragma once
#include "MarketCustomer.h"
#include "MarketReserveWorker.generated.h"

class AMarketGameMode;
class AMarketFixture;

UCLASS()
class AMarketReserveWorker : public AMarketCustomer
{
    GENERATED_BODY()
public:
    AMarketReserveWorker();
    virtual void Tick(float DeltaSeconds) override;
    void Setup();
    void UpdateWork(AMarketGameMode& Mode,float DeltaSeconds);
    bool UsesFixture(const AMarketFixture& Furniture) const;
private:
    enum class ETask { Waiting, Collecting, Filling, Returning, Recycling, ComingInside };
    ETask Task=ETask::Waiting;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Carton;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Article;
    UPROPERTY() TObjectPtr<AMarketFixture> Destination;
    int32 TargetSlot=INDEX_NONE;
    int32 Bay=INDEX_NONE;
    float Countdown=0;
    bool bColdLease=false;
    float TransferElapsed=-1.f;
    FTransform TransferStart, TransferEnd;
    int32 TransferIndex=INDEX_NONE;
    Market::Product TransferProduct=Market::Product::Cereals;
    TArray<TWeakObjectPtr<AActor>> AutomaticDoors;
    FVector WalkGoal=FVector::ZeroVector;
    double NextRouteAttempt=0.;
    float DiscardElapsed=-1.f;
    FVector DiscardStart,DiscardOffset;
    bool WalkTo(const FVector& Goal);
    bool ClearWalk(const FVector& A,const FVector& B,bool bPlanning) const;
    bool TossAtBin(AMarketGameMode& Mode,float DeltaSeconds);
    void ShowCarton(Market::BoxCategory Category);
    void StartTransfer(Market::Product SKU,int32 Item,const FVector& Target);
    void AdvanceTransfer(AMarketGameMode& Mode,float DeltaSeconds);
    void ReleaseTarget();
    bool FindTarget(AMarketGameMode& Mode,Market::Product SKU);
};
