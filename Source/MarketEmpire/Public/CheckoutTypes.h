#pragma once

#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "CheckoutTypes.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct MARKETEMPIRE_API FCheckoutProductData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Produit")
    int32 ProductID = INDEX_NONE;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Produit")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Produit")
    TObjectPtr<UStaticMesh> ProductMesh = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Produit")
    int32 FrozenPriceCents = 0;

    bool TryFreezePrice(int64 PriceCents, FCheckoutProductData& Out) const;
    static bool TryCaptureCatalog(Market::Product SKU, int64 PriceCents, FCheckoutProductData& Out);
};
