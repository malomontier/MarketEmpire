#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MarketDoor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UBoxComponent;

UCLASS()
class MARKETEMPIRE_API AMarketDoor : public AActor
{
    GENERATED_BODY()
public:
    AMarketDoor();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<USceneComponent> Scene;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Panels;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Glass;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Frames;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Solids;
    float OpenAlpha=0.f;
    void Assemble();
    void PositionPanels();
    bool SomeoneNear() const;
};
