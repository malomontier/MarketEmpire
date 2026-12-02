#include "MarketDroppedCarton.h"
#include "MarketCartonVisuals.h"
#include "MarketCartonLabel.h"
#include "MarketCartonDeposit.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

namespace
{
const FVector GroundExtent(23.,17.,18.5);
const FVector CenterOffset(0.,0.,GroundExtent.Z);
constexpr float ReleaseBlendSeconds=.18f;
}

ADroppedMarketCarton::ADroppedMarketCarton()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    Collision=CreateDefaultSubobject<UBoxComponent>(TEXT("PickupTarget"));
    SetRootComponent(Collision);
    Collision->InitBoxExtent(GroundExtent);
    Collision->SetCollisionProfileName(TEXT("PhysicsActor"));
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Collision->SetGenerateOverlapEvents(false);
    Collision->SetCanEverAffectNavigation(false);
    Collision->CanCharacterStepUpOn=ECB_No;
    Collision->BodyInstance.bUseCCD=true;
    // Ground saves store an upright carton and a yaw.
    Collision->BodyInstance.DOFMode=EDOFMode::SixDOF;
    Collision->BodyInstance.bLockXRotation=true;
    Collision->BodyInstance.bLockYRotation=true;
    Collision->SetLinearDamping(.55f);
    Collision->SetAngularDamping(3.f);
    Scene=CreateDefaultSubobject<USceneComponent>(TEXT("Scene"));
    Scene->SetupAttachment(Collision);
    Scene->SetRelativeLocation(-CenterOffset);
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
}

void ADroppedMarketCarton::BeginPlay()
{
    Super::BeginPlay();
    MarketCartonVisuals::Initialize(*Body,Flaps);
    MarketCartonVisuals::SetLid(*Body,Flaps,StartLid,true);
}

FVector ADroppedMarketCarton::GetCartonBase() const
{
    return GetActorTransform().TransformPosition(-CenterOffset);
}

void ADroppedMarketCarton::SetBasePose(const FTransform& Base)
{
    SetActorTransform(FTransform(Base.GetRotation(),Base.TransformPosition(CenterOffset),Base.GetScale3D()),
        false,nullptr,ETeleportType::TeleportPhysics);
}

void ADroppedMarketCarton::AnimateThrow(const FTransform& Start,const FVector& FloorLocation,float Yaw,float OpenFraction)
{
    StartLid=FMath::Clamp(OpenFraction,0.f,1.f);
    Elapsed=0.f;
    bOnFloor=false;
    bSaveOnRest=true;
    LastFloorLocation=FloorLocation;
    LastFloorYaw=Yaw;
    const FQuat Facing=FRotator(0,Yaw,0).Quaternion();
    const FVector End=FloorLocation+CenterOffset;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketCartonRelease),false,this);
    const auto Shape=FCollisionShape::MakeBox(GroundExtent);
    // The carried prop is allowed to clip walls. Start on the free side of the
    // obstacle if restoring its full-size collision box would embed it.
    FVector From=Start.TransformPosition(CenterOffset);
    const FVector ClearEnd=End+FVector(0,0,2.);
    FHitResult Barrier;
    if(GetWorld()->SweepSingleByChannel(Barrier,ClearEnd,From,Facing,ECC_PhysicsBody,Shape,Query))
        From=Barrier.bStartPenetrating?ClearEnd:Barrier.Location+Barrier.Normal*2.;
    SetActorLocationAndRotation(From,Facing,false,nullptr,ETeleportType::TeleportPhysics);
    ThrowStart=Start.GetRelativeTransform(GetActorTransform());
    Scene->SetRelativeTransform(ThrowStart);
    Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Collision->SetSimulatePhysics(true);
    Collision->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Collision->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
    const double UpSpeed=55.;
    const double Gravity=FMath::Max(1.,-double(GetWorld()->GetGravityZ()));
    const double Flight=(UpSpeed+FMath::Sqrt(UpSpeed*UpSpeed+2.*Gravity*FMath::Max(0.,From.Z-End.Z)))/Gravity;
    FVector Velocity=((End-From)/FMath::Max(.16,Flight)).GetClampedToMaxSize2D(210.);
    Velocity.Z=UpSpeed;
    Collision->AddImpulse(Velocity,NAME_None,true);
    MarketCartonVisuals::SetLid(*Body,Flaps,StartLid,true);
    SetActorTickEnabled(true);
}

void ADroppedMarketCarton::AnimateDiscard(const FTransform& Start,const FVector& Target,float Yaw,UMarketCartonDeposit* Deposit)
{
    if(!Deposit) return;
    bDiscarding=true;
    bOnFloor=false;
    Elapsed=0.f;
    ThrowStart=Start;
    DiscardDeposit=Deposit;
    DepositLanding=FTransform(FRotator(0,Yaw,0),Target).GetRelativeTransform(Deposit->GetComponentTransform());
    Collision->SetSimulatePhysics(false);
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Scene->SetRelativeTransform(FTransform(-CenterOffset));
    SetBasePose(Start);
    SetActorTickEnabled(true);
}

void ADroppedMarketCarton::UpdateDiscard()
{
    auto* Deposit=DiscardDeposit.Get();
    if(!Deposit) { Destroy(); return; }
    const float T=FMath::Min(Elapsed/.43f,1.f);
    const FTransform End=DepositLanding*Deposit->GetComponentTransform();
    const FVector AboveRim=Deposit->GetComponentTransform().TransformPosition(FVector(0,0,Deposit->GetUnscaledBoxExtent().Z+40));
    const FVector Position=T<.6f?FMath::Lerp(ThrowStart.GetLocation(),AboveRim,T/.6f):FMath::Lerp(AboveRim,End.GetLocation(),(T-.6f)/.4f);
    const FTransform Pose(FQuat::Slerp(ThrowStart.GetRotation(),End.GetRotation(),T),Position,
        FMath::Lerp(ThrowStart.GetScale3D(),End.GetScale3D(),T));
    SetBasePose(Pose);
    if(Deposit->ContainsCarton(Pose)) Destroy();
}

void ADroppedMarketCarton::PlaceOnFloor(const FVector& FloorLocation,float Yaw)
{
    bOnFloor=true;
    bSaveOnRest=false;
    Elapsed=1.f;
    StartLid=0.f;
    LastFloorLocation=FloorLocation;
    LastFloorYaw=Yaw;
    Scene->SetRelativeTransform(FTransform(-CenterOffset));
    SetBasePose(FTransform(FRotator(0,Yaw,0),FloorLocation));
    Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Collision->SetSimulatePhysics(true);
    Collision->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Collision->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
    Collision->PutRigidBodyToSleep();
    MarketCartonVisuals::SetLid(*Body,Flaps,0.f,true);
    SetActorTickEnabled(true);
}

bool ADroppedMarketCarton::IsPlayableFloorPoint(const FVector& Point)
{
    if(Point.ContainsNaN() || FMath::Abs(Point.Z)>100.) return false;
    return (FMath::Abs(Point.X)<=665. && FMath::Abs(Point.Y)<=460.) ||
        (Point.X>=-1160. && Point.X< -665. && FMath::Abs(Point.Y)<=650.);
}

void ADroppedMarketCarton::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Elapsed+=DeltaSeconds;
    if(bDiscarding) { UpdateDiscard(); return; }
    if(Elapsed-DeltaSeconds<ReleaseBlendSeconds)
    {
        FTransform Pose;
        Pose.Blend(ThrowStart,FTransform(-CenterOffset),FMath::Clamp(Elapsed/ReleaseBlendSeconds,0.f,1.f));
        Scene->SetRelativeTransform(Pose);
    }
    if(StartLid>0.f)
    {
        StartLid=FMath::Max(0.f,StartLid-DeltaSeconds*3.f);
        MarketCartonVisuals::SetLid(*Body,Flaps,StartLid,true);
    }
    const FVector Base=GetCartonBase();
    if(Base.ContainsNaN() || Base.Z < -105. || (Elapsed>.12f && !IsPlayableFloorPoint(FVector(Base.X,Base.Y,0.))))
    {
        PlaceOnFloor(LastFloorLocation,LastFloorYaw);
        OnSettled.Broadcast();
        return;
    }
    if(!bOnFloor)
    {
        FHitResult Support;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketCartonSupport),false,this);
        if(Elapsed>.12f && Collision->GetPhysicsLinearVelocity().Z<20. && IsPlayableFloorPoint(Base) &&
            GetWorld()->LineTraceSingleByChannel(Support,Base+FVector(0,0,2),Base-FVector(0,0,3),ECC_Visibility,Query) && Support.ImpactNormal.Z>.7)
        {
            bOnFloor=true;
            Collision->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        }
        else if(Elapsed>3.f)
        {
            PlaceOnFloor(LastFloorLocation,LastFloorYaw);
            OnSettled.Broadcast();
        }
        return;
    }
    if(Collision->RigidBodyIsAwake())
    {
        const FVector Velocity=Collision->GetPhysicsLinearVelocity();
        if(Velocity.SizeSquared2D()>FMath::Square(200.))
            Collision->SetPhysicsLinearVelocity(Velocity.GetClampedToMaxSize2D(200.));
        if(!Base.Equals(LastFloorLocation,1.) || !FMath::IsNearlyZero(FMath::FindDeltaAngleDegrees(LastFloorYaw,float(GetActorRotation().Yaw)),1.f))
            bSaveOnRest=true;
        return;
    }
    if(bSaveOnRest)
    {
        if(IsPlayableFloorPoint(Base)) { LastFloorLocation=Base; LastFloorYaw=GetActorRotation().Yaw; }
        else PlaceOnFloor(LastFloorLocation,LastFloorYaw);
        bSaveOnRest=false;
        OnSettled.Broadcast();
    }
}

void ADroppedMarketCarton::SetContents(Market::Product SKU,int32 Count)
{
    Collision->SetMassOverrideInKg(NAME_None,.8f+.55f*Count,true);
    MarketCartonLabel::Update(*this,Scene,SKU,Count);
}
