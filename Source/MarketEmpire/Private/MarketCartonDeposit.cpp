#include "MarketCartonDeposit.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"

namespace
{
// Conservative bounds of the closed gameplay carton, whose pivot is on its base.
const FBox ClosedCarton(FVector(-24, -18, 0), FVector(24, 18, 38));
}

UMarketCartonDeposit::UMarketCartonDeposit()
{
    InitBoxExtent(FVector(43.5, 61.5, 45));
    SetRelativeLocation(FVector(0, 0, 75));
    SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    SetCollisionResponseToAllChannels(ECR_Ignore);
    SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
}

void UMarketCartonDeposit::Install(AActor& Bin)
{
    if (!Bin.GetRootComponent() || Bin.FindComponentByClass<UMarketCartonDeposit>()) return;
    auto* Deposit = NewObject<UMarketCartonDeposit>(&Bin);
    Deposit->SetupAttachment(Bin.GetRootComponent());
    Bin.AddInstanceComponent(Deposit);
    Deposit->RegisterComponent();
}

bool UMarketCartonDeposit::ContainsCarton(const FTransform& CartonPose) const
{
    const FBox Interior(-GetUnscaledBoxExtent(), GetUnscaledBoxExtent());
    const FTransform& Zone = GetComponentTransform();
    for (const double X : {ClosedCarton.Min.X, ClosedCarton.Max.X})
        for (const double Y : {ClosedCarton.Min.Y, ClosedCarton.Max.Y})
            for (const double Z : {ClosedCarton.Min.Z, ClosedCarton.Max.Z})
            {
                const FVector Corner = CartonPose.TransformPosition(FVector(X, Y, Z));
                if (!Interior.IsInsideOrOn(Zone.InverseTransformPosition(Corner))) return false;
            }
    return true;
}

bool UMarketCartonDeposit::FindLanding(const FVector& AimStart, const FVector& AimEnd, float CartonYaw, FVector& OutBase)
{
    FHitResult Hit;
    if (!LineTraceComponent(Hit, AimStart, AimEnd, FCollisionQueryParams::DefaultQueryParam)) return false;
    const FQuat Rotation = FRotator(0, CartonYaw, 0).Quaternion();
    const FVector Base = GetComponentLocation() - Rotation.RotateVector(ClosedCarton.GetCenter());
    if (!ContainsCarton(FTransform(Rotation, Base))) return false;
    OutBase = Base;
    return true;
}
