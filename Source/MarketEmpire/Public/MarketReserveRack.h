#pragma once
#include "CoreMinimal.h"
#include "MarketFixture.h"
#include "MarketLedger.h"
#include "MarketReserveRack.generated.h"

class UTextRenderComponent;
class UStaticMeshComponent;

UCLASS()
class MARKETEMPIRE_API AMarketReserveRack : public AMarketFixture
{
    GENERATED_BODY()
public:
    AMarketReserveRack();
    virtual void PostInitializeComponents() override;
    int32 BayAt(const FVector& ImpactPoint) const;
    FVector Approach(int32 Bay) const;
    void Display(const Market::ReserveStock& Stock,int32 StartBay=0);
private:
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Labels;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Boxes;
    TOptional<Market::ReserveStock> Displayed;
};
