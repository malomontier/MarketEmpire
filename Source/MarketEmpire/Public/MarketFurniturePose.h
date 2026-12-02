#pragma once
#include "CoreMinimal.h"

struct FMarketFurniturePose
{
    FVector Location = FVector::ZeroVector;
    double Yaw = 0.;
    bool bPacked = false;

    static FVector HalfExtent(bool bForCarton)
    {
        return bForCarton ? FVector(40., 58., 33.) : FVector(51., 121., 110.);
    }

    bool IsValid() const
    {
        if (Location.ContainsNaN() || !FMath::IsFinite(Yaw) || FMath::Abs(Yaw) > 180.)
            return false;
        if(bPacked && Location.X>=-1160. && Location.X<=-700. && FMath::Abs(Location.Y)<=640.)
            return Location.Z>=-4. && Location.Z<=12.;
        return FMath::Abs(Location.Z)<=4. && FMath::Abs(Location.X)<=690. && FMath::Abs(Location.Y)<=490.;
    }
};
