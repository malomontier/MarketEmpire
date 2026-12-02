#pragma once

#include "Components/BoxComponent.h"
#include "MarketCartonDeposit.generated.h"

UCLASS()
class UMarketCartonDeposit : public UBoxComponent
{
    GENERATED_BODY()

public:
    UMarketCartonDeposit();
    static void Install(AActor& Bin);
    bool FindLanding(const FVector& AimStart, const FVector& AimEnd, float CartonYaw, FVector& OutBase);
    bool ContainsCarton(const FTransform& CartonPose) const;
};
