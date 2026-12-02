#pragma once
#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace MarketNavigation
{
    void PrepareStore(UWorld& World);
    void LayoutChanged(AActor& Furniture);
    bool Route(AActor& Walker,const FVector& Goal,TArray<FVector>& OutPoints);
    bool RouteNearby(AActor& Walker,const FVector& Preferred,double Radius,TArray<FVector>& OutPoints);
    bool ClearStep(const AActor& Walker,const FVector& Start,const FVector& End);
}
