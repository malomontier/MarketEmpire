#include "MarketDroppedCarton.h"
#include "MarketCartonVisuals.h"
#include "MarketCartonLabel.h"
#include "MarketCartonDeposit.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"

namespace
{
const FVector GroundExtent(23,17,18.5);
constexpr double PickupFloorClearance=1.0;
constexpr double ContactSlop=2.5;
constexpr double CoastDrag=17.0;
}
ADroppedMarketCarton::ADroppedMarketCarton()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    Scene=CreateDefaultSubobject<USceneComponent>(TEXT("Scene"));
    SetRootComponent(Scene);
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(Scene);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetGenerateOverlapEvents(false);
    for(int32 I=0;I<UE_ARRAY_COUNT(MarketCartonVisuals::FlapMeshes);++I)
    {
        auto* Wing=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Rabat_%d"),I));
        Wing->SetupAttachment(Scene);
        Wing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wing->SetGenerateOverlapEvents(false);
        Flaps.Add(Wing);
    }
    PickupTarget=CreateDefaultSubobject<UBoxComponent>(TEXT("PickupTarget"));
    PickupTarget->SetupAttachment(Scene);
    PickupTarget->SetRelativeLocation(FVector(0,0,GroundExtent.Z));
    PickupTarget->SetBoxExtent(GroundExtent);
    PickupTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PickupTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    PickupTarget->SetCollisionObjectType(ECC_WorldDynamic);
    PickupTarget->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    PickupTarget->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    PickupTarget->SetGenerateOverlapEvents(false);
}

void ADroppedMarketCarton::BeginPlay()
{
    Super::BeginPlay();
    MarketCartonVisuals::Initialize(*Body,Flaps);
    MarketCartonVisuals::SetLid(*Body,Flaps,StartLid,true);
}

void ADroppedMarketCarton::AnimateThrow(const FTransform& Start,const FVector& FloorLocation,float Yaw,float OpenFraction)
{
    ThrowStart=Start;
    LandingLocation=FloorLocation;
    LandingYaw=Yaw;
    StartLid=FMath::Clamp(OpenFraction,0.f,1.f);
    Elapsed=0.f;
    GroundVelocity=FVector::ZeroVector;
    bOnFloor=false;
    PickupTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetActorTransform(ThrowStart);
    MarketCartonVisuals::SetLid(*Body,Flaps,StartLid,true);
    SetActorTickEnabled(true);
}

void ADroppedMarketCarton::AnimateDiscard(const FTransform& Start,const FVector& Target,float Yaw,UMarketCartonDeposit* Deposit)
{
    bDiscardOnLanding=true;
    DiscardDeposit=Deposit;
    if (Deposit)
    {
        const FTransform End(FRotator(0, Yaw, 0), Target);
        DepositLanding = End.GetRelativeTransform(Deposit->GetComponentTransform());
    }
    AnimateThrow(Start,Target,Yaw,0.f);
}

void ADroppedMarketCarton::PlaceOnFloor(const FVector& FloorLocation,float Yaw)
{
    bOnFloor=true;
    GroundVelocity=FVector::ZeroVector;
    LandingLocation=FloorLocation;
    LandingYaw=Yaw;
    SetActorTransform(FTransform(FRotator(0,Yaw,0),FloorLocation,FVector::OneVector));
    MarketCartonVisuals::SetLid(*Body,Flaps,0.f,true);
    PickupTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    SetActorTickEnabled(true);
}

void ADroppedMarketCarton::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(bOnFloor)
    {
        UpdateGroundPush(DeltaSeconds);
        return;
    }
    constexpr float FlightDuration=.43f;
    constexpr float BounceDuration=.14f;
    Elapsed+=DeltaSeconds;
    if (const auto* Deposit = DiscardDeposit.Get())
    {
        const float T = FMath::Min(Elapsed / FlightDuration, 1.f);
        const FTransform End = DepositLanding * Deposit->GetComponentTransform();
        const FVector AboveRim = Deposit->GetComponentTransform().TransformPosition(
            FVector(0, 0, Deposit->GetUnscaledBoxExtent().Z + 40));
        const FVector Position = T < .6f ? FMath::Lerp(ThrowStart.GetLocation(), AboveRim, T / .6f)
            : FMath::Lerp(AboveRim, End.GetLocation(), (T - .6f) / .4f);
        const FTransform Pose(FQuat::Slerp(ThrowStart.GetRotation(), End.GetRotation(), T), Position,
            FMath::Lerp(ThrowStart.GetScale3D(), End.GetScale3D(), T));
        SetActorTransform(Pose);
        if (Deposit->ContainsCarton(Pose)) Destroy();
        return;
    }
    if(Elapsed>=FlightDuration+BounceDuration)
    {
        if(bDiscardOnLanding) Destroy();
        else PlaceOnFloor(LandingLocation,LandingYaw);
        return;
    }
    if(Elapsed<FlightDuration)
    {
        const float T=Elapsed/FlightDuration;
        const FVector Start=ThrowStart.GetLocation();
        const double Z=Start.Z+(LandingLocation.Z-Start.Z)*T*T+20.f*FMath::Sin(PI*T);
        FVector Position=FMath::Lerp(Start,LandingLocation,T);
        Position.Z=Z;
        const FQuat Final=FRotator(3,LandingYaw,0).Quaternion();
        const FQuat Spin(FVector::YAxisVector,FMath::DegreesToRadians(24.f*FMath::Sin(PI*T)));
        const FQuat Rotation=FQuat::Slerp(ThrowStart.GetRotation(),Final,T)*Spin;
        SetActorTransform(FTransform(Rotation,Position,FMath::Lerp(ThrowStart.GetScale3D(),FVector::OneVector,T)));
        MarketCartonVisuals::SetLid(*Body,Flaps,StartLid*FMath::Max(0.f,1.f-T*1.65f),true);
        return;
    }
    const float T=(Elapsed-FlightDuration)/BounceDuration;
    const FVector Position=LandingLocation+FVector(0,0,4.f*FMath::Sin(PI*T));
    SetActorLocationAndRotation(Position,FRotator(3.f*(1.f-T),LandingYaw,0));
    MarketCartonVisuals::SetLid(*Body,Flaps,0.f,true);
}
void ADroppedMarketCarton::SetContents(Market::Product SKU,int32 Count)
{
    RemainingContents=Count;
    MarketCartonLabel::Update(*this,GetRootComponent(),SKU,Count);
}

bool ADroppedMarketCarton::IsInteriorFloorPoint(const FVector& Point)
{
    return !Point.ContainsNaN() && FMath::Abs(Point.X)<=665 && FMath::Abs(Point.Y)<=460 && FMath::Abs(Point.Z)<=100;
}

void ADroppedMarketCarton::UpdateGroundPush(float DeltaSeconds)
{
    if(DeltaSeconds<=0.f) return;
    auto* W=GetWorld();
    const auto* PC=W?W->GetFirstPlayerController():nullptr;
    const auto* Pawn=PC?Cast<ACharacter>(PC->GetPawn()):nullptr;
    if(!Pawn) return;

    const FVector Input=Pawn->GetLastMovementInputVector().GetSafeNormal2D();
    const auto* Capsule=Pawn->GetCapsuleComponent();
    const FVector Current=GetActorLocation();
    const FVector PawnAt=Pawn->GetActorLocation();
    const FQuat Rotation=GetActorQuat();
    const double HalfHeight=Capsule->GetScaledCapsuleHalfHeight();
    double Approach=0.0;
    if(!Input.IsNearlyZero() && PawnAt.Z-HalfHeight<=Current.Z+GroundExtent.Z*2.0 && PawnAt.Z+HalfHeight>=Current.Z)
    {
        const FVector LocalPawn=Rotation.UnrotateVector(PawnAt-Current);
        const FVector Closest(FMath::Clamp(LocalPawn.X,-GroundExtent.X,GroundExtent.X),
            FMath::Clamp(LocalPawn.Y,-GroundExtent.Y,GroundExtent.Y),LocalPawn.Z);
        const FVector ToBox=Closest-LocalPawn;
        const double Contact=Capsule->GetScaledCapsuleRadius()+ContactSlop;
        if(ToBox.SizeSquared2D()<=FMath::Square(Contact))
        {
            FVector IntoBox=Rotation.RotateVector(ToBox).GetSafeNormal2D();
            if(IntoBox.IsNearlyZero()) IntoBox=(Current-PawnAt).GetSafeNormal2D();
            if(IntoBox.IsNearlyZero()) IntoBox=Input;
            Approach=FVector::DotProduct(Input,IntoBox);
        }
    }

    const double Dt=FMath::Min(static_cast<double>(DeltaSeconds),.05);
    const double Load=FMath::Clamp(RemainingContents/12.0,0.0,1.0);
    const FVector Previous=GroundVelocity;
    const bool bPushing=Approach>=.35;
    const FVector Goal=bPushing?Input*(FMath::Lerp(115.0,76.0,Load)*Approach):FVector::ZeroVector;
    const double Rate=bPushing?FMath::Lerp(22.0,10.0,Load):CoastDrag;
    const double Retained=FMath::Exp(-Rate*Dt);
    FVector Velocity=Goal+(Previous-Goal)*Retained;
    const FVector Step=Goal*Dt+(Previous-Goal)*((1.0-Retained)/Rate);
    GroundVelocity=FVector::ZeroVector;
    if(Step.IsNearlyZero(.01)) return;
    if(!bPushing && Velocity.SizeSquared2D()<1.0) Velocity=FVector::ZeroVector;
    const FVector Next=Current+Step;
    if(!IsInteriorFloorPoint(Next)) return;

    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketGroundCartonPush),false,this);
    Query.AddIgnoredActor(Pawn);
    const FVector CenterOffset(0,0,GroundExtent.Z);
    const auto Shape=FCollisionShape::MakeBox(GroundExtent);
    double SafeTime=1.0;
    FHitResult Barrier;
    if(W->SweepSingleByChannel(Barrier,Current+CenterOffset,Next+CenterOffset,Rotation,ECC_Pawn,Shape,Query))
    {
        if(Barrier.bStartPenetrating) return;
        SafeTime=FMath::Max(0.0,static_cast<double>(Barrier.Time)-.25/Step.Size2D());
    }
    if(SafeTime<=0.0) return;

    FVector Target=Current+Step*SafeTime;
    auto FindFloor=[&](const FVector& Sample,FHitResult& Hit)
    {
        return W->LineTraceSingleByChannel(Hit,Sample+FVector(0,0,11),Sample-FVector(0,0,9),ECC_Visibility,Query)
            && Hit.ImpactNormal.Z>=.88 && FMath::Abs(Hit.ImpactPoint.Z+PickupFloorClearance-Current.Z)<=2.0;
    };
    FHitResult Floor;
    if(!FindFloor(Target,Floor)) return;
    Target.Z=Floor.ImpactPoint.Z+PickupFloorClearance;
    for(const double X : {-GroundExtent.X*.88,GroundExtent.X*.88})
    {
        for(const double Y : {-GroundExtent.Y*.88,GroundExtent.Y*.88})
        {
            FHitResult Edge;
            if(!FindFloor(Target+Rotation.RotateVector(FVector(X,Y,0)),Edge)
                || FMath::Abs(Edge.ImpactPoint.Z-Floor.ImpactPoint.Z)>1.5) return;
        }
    }
    if(W->OverlapBlockingTestByChannel(Target+CenterOffset,Rotation,ECC_Pawn,Shape,Query)) return;
    if(IsInteriorFloorPoint(Target) && SetActorLocation(Target,false,nullptr,ETeleportType::TeleportPhysics))
        GroundVelocity=SafeTime>=1.0?Velocity:FVector::ZeroVector;
}
