#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MarketLedger.h"
#include "MarketTuning.generated.h"

UCLASS(BlueprintType)
class MARKETEMPIRE_API UMarketTuning : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="0", ClampMax="1000000")) int32 InitialCashCents = 3000;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="1", ClampMax="24")) int32 PackSize = 12;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="1", ClampMax="1000000")) int32 PackCostCents = 1200;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="1", ClampMax="1000000")) int32 SalePriceCents = 180;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="1", ClampMax="24")) int32 BaseCapacity = 12;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="2", ClampMax="48")) int32 ExpandedCapacity = 24;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="1", ClampMax="1000000")) int32 UpgradeCostCents = 2500;
    UPROPERTY(EditAnywhere, Category="Economy", meta=(ClampMin="0", ClampMax="1000000")) int32 DeliveryFeePerCartonCents = 20;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="0.5", ClampMax="60")) float CustomerInterval = 2.5f;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="50", ClampMax="300")) float CustomerWalkSpeed = 175.f;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="0.25", ClampMax="10")) float CustomerBrowseSeconds = 1.25f;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="10", ClampMax="180")) float CustomerPatienceSeconds = 50.f;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="1", ClampMax="20")) int32 MaxCustomers = 12;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="100", ClampMax="1000")) float InteractionRange = 350.f;
    UPROPERTY(EditAnywhere, Category="Gameplay", meta=(ClampMin="100", ClampMax="900")) float WalkSpeed = 400.f;
    Market::Rules Rules() const
    {
        // The v0.0.2 default asset used one carton front-only (12/24).
        // Keep custom tuning as-is; extend the stock layout only for that published baseline.
        const bool bDefaultLegacyCapacity=BaseCapacity==12 && ExpandedCapacity==24;
        return { InitialCashCents, PackSize, PackCostCents, SalePriceCents,
            bDefaultLegacyCapacity?24:BaseCapacity, bDefaultLegacyCapacity?48:ExpandedCapacity, UpgradeCostCents };
    }
};
