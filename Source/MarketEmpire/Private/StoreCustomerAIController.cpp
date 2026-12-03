#include "StoreCustomerAIController.h"
#include "StoreCustomerCharacter.h"

AStoreCustomerAIController::AStoreCustomerAIController()
{
    bSetControlRotationFromPawnOrientation=true;
    bAttachToPawn=true;
}
void AStoreCustomerAIController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(auto* Customer=Cast<AStoreCustomerCharacter>(GetPawn()))
    {
        Customer->AdvanceStoreMovement(DeltaSeconds);
        Customer->AdvanceAuthoredTrip(DeltaSeconds);
    }
}

void AStoreCustomerAIController::FollowStoreRoute(const TArray<FVector>& Waypoints,double ArrivalRadius)
{
    if(auto* Customer=Cast<AStoreCustomerCharacter>(GetPawn()))
        Customer->AMarketCustomer::SetPath(Waypoints,ArrivalRadius);
}
