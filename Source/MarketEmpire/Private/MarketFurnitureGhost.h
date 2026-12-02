#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MarketFurnitureGhost.generated.h"
class AMarketFixture;
class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS(NotBlueprintable, Transient)
class AMarketFurnitureGhost : public AActor
{
    GENERATED_BODY()
public:
    AMarketFurnitureGhost();
    bool Build(const AMarketFixture& Furniture);
    void SetValidTint(bool bValid);
private:
    UPROPERTY() TObjectPtr<UMaterialInterface> GhostMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Tint;
    TOptional<bool> LastValid;
};
