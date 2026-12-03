#pragma once
#include "AIController.h"
#include "StoreCustomerAIController.generated.h"

UCLASS(Blueprintable)
class MARKETEMPIRE_API AStoreCustomerAIController : public AAIController
{
    GENERATED_BODY()
public:
    AStoreCustomerAIController();
    virtual void Tick(float DeltaSeconds) override;
    void FollowStoreRoute(const TArray<FVector>& Waypoints,double ArrivalRadius);
};
