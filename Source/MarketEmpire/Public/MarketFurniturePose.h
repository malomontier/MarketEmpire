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
        if (Location.ContainsNaN() || !FMath::IsFinite(Yaw) || FMath::Abs(Yaw) > 180. || FMath::Abs(Location.Z) > 4.)
            return false;
        const FVector Half = HalfExtent(bPacked);
        const FRotator Rotation(0., Yaw, 0.);
        const FVector Footprint = Rotation.RotateVector(FVector(Half.X, 0., 0.)).GetAbs()
            + Rotation.RotateVector(FVector(0., Half.Y, 0.)).GetAbs();
        return FMath::Abs(Location.X) + Footprint.X <= 690. && FMath::Abs(Location.Y) + Footprint.Y <= 490.;
    }
};
