#pragma once

#include "CheckoutTypes.h"
#include "GameFramework/Actor.h"
#include "StoreShelfRack.generated.h"

class UInstancedStaticMeshComponent;
class USceneComponent;
class UStaticMeshComponent;

USTRUCT()
struct FStoreShelfReservation
{
    GENERATED_BODY()

    UPROPERTY() int32 GridIndex = INDEX_NONE;
    UPROPERTY() FTransform LocalPose;
};

UCLASS(Blueprintable)
class MARKETEMPIRE_API AStoreShelfRack : public AActor
{
    GENERATED_BODY()

public:
    AStoreShelfRack();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rayon")
    TObjectPtr<UStaticMeshComponent> RackBaseMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rayon")
    TObjectPtr<UInstancedStaticMeshComponent> ProductISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rayon")
    TObjectPtr<USceneComponent> CustomerStandPoint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rayon")
    FCheckoutProductData AssignedProduct;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rayon", meta=(ClampMin="1"))
    int32 CurrentPlayerPriceCents = 135;

    UFUNCTION(BlueprintCallable, Category="Rayon")
    void PopulateShelfGrid(const TArray<float>& ShelfHeightsZ, FVector2D MinXY, FVector2D MaxXY,
                          FVector2D ItemSpacingXY, int32 MaxItemsToSpawn);

    UFUNCTION(BlueprintPure, Category="Rayon")
    int32 GetAvailableStock() const;

    UFUNCTION(BlueprintPure, Category="Rayon")
    FCheckoutProductData GetStockedProduct() const { return StockedProduct; }

    UFUNCTION(BlueprintCallable, Category="Rayon")
    bool TryTakeOneProduct(FCheckoutProductData& OutFrozenProduct);

    UFUNCTION(BlueprintCallable, Category="Rayon")
    bool TryReserveOneProduct(FCheckoutProductData& OutFrozenProduct, FGuid& OutTicket);

    UFUNCTION(BlueprintCallable, Category="Rayon")
    bool ReturnReservedProduct(FGuid Ticket);

    UFUNCTION(BlueprintCallable, Category="Rayon")
    bool CommitReservedProduct(FGuid Ticket);

    UFUNCTION(BlueprintPure, Category="Rayon")
    FVector GetCustomerStandLocation() const;

private:
    UPROPERTY()
    FCheckoutProductData StockedProduct;

    UPROPERTY()
    TArray<int32> StockIndices;

    UPROPERTY()
    TMap<FGuid, FStoreShelfReservation> Reservations;
};
