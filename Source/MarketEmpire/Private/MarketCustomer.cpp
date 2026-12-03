#include "MarketCustomer.h"
#include "MarketNavigation.h"
#include "Engine/World.h"
#include "MarketVisuals.h"
#include "MarketProductData.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
UStaticMesh* BasketProductMesh(Market::Product SKU)
{
    const auto* Name=Market::Definition(SKU).Mesh;
    const auto Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}
}

USceneComponent* AMarketCustomer::Pivot(const TCHAR* Name,USceneComponent* Parent,const FVector& At)
{
    auto* P=CreateDefaultSubobject<USceneComponent>(Name);
    if(Parent) P->SetupAttachment(Parent);
    P->SetRelativeLocation(At);
    return P;
}
UStaticMeshComponent* AMarketCustomer::Part(const TCHAR* Name,USceneComponent* Parent,const TCHAR* Shape,const FVector& At,const FVector& Size)
{
    (void)Shape;
    auto* P=CreateDefaultSubobject<UStaticMeshComponent>(Name);
    P->SetupAttachment(Parent);
    P->SetRelativeLocation(At);
    P->SetRelativeScale3D(Size/100.0);
    P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    return P;
}
AMarketCustomer::AMarketCustomer()
{
    PrimaryActorTick.bCanEverTick=true;
    AutoPossessAI=EAutoPossessAI::Disabled;
    bUseControllerRotationYaw=false;
    bReplicates=false;
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetCapsuleComponent()->SetCanEverAffectNavigation(false);
    auto* Movement=GetCharacterMovement();
    Movement->DefaultLandMovementMode=MOVE_None;
    Movement->DisableMovement();
    Movement->SetAutoActivate(false);
    Movement->PrimaryComponentTick.bStartWithTickEnabled=false;
    Scene=Pivot(TEXT("Scene"),GetCapsuleComponent(),FVector::ZeroVector);
    BodyPivot=Pivot(TEXT("Body"),Scene,FVector::ZeroVector);
    Torso=Part(TEXT("Torso"),BodyPivot,TEXT("Sphere"),{0,0,125},{33,41,53});
    Hips=Part(TEXT("Hips"),BodyPivot,TEXT("Sphere"),{0,0,91},{29,34,25});
    Head=Part(TEXT("Head"),BodyPivot,TEXT("Sphere"),{0,0,166},{21,20,25});
    Neck=Part(TEXT("Neck"),BodyPivot,TEXT("Cylinder"),{0,0,150},{11,11,15});
    Hair=Part(TEXT("Hair"),BodyPivot,TEXT("Sphere"),{-2,0,173},{22,21,15});
    LeftLeg=Pivot(TEXT("LeftLeg"),BodyPivot,{0,-9,91});
    RightLeg=Pivot(TEXT("RightLeg"),BodyPivot,{0,9,91});
    Clothing.Add(Part(TEXT("LegL"),LeftLeg,TEXT("Cylinder"),{0,0,-40},{15,15,77}));
    Clothing.Add(Part(TEXT("LegR"),RightLeg,TEXT("Cylinder"),{0,0,-40},{15,15,77}));
    Shoes.Add(Part(TEXT("ShoeL"),LeftLeg,TEXT("Sphere"),{6,0,-85},{28,15,12}));
    Shoes.Add(Part(TEXT("ShoeR"),RightLeg,TEXT("Sphere"),{6,0,-85},{28,15,12}));
    LeftArm=Pivot(TEXT("LeftArm"),BodyPivot,{0,-24,145});
    RightArm=Pivot(TEXT("RightArm"),BodyPivot,{0,29,145});
    Clothing.Add(Part(TEXT("SleeveL"),LeftArm,TEXT("Cylinder"),{0,0,-17},{13,13,35}));
    Clothing.Add(Part(TEXT("SleeveR"),RightArm,TEXT("Cylinder"),{0,0,-17},{13,13,35}));
    Skin.Add(Part(TEXT("ForearmL"),LeftArm,TEXT("Cylinder"),{0,0,-43},{9,9,23}));
    Skin.Add(Part(TEXT("ForearmR"),RightArm,TEXT("Cylinder"),{0,0,-43},{9,9,23}));
    Skin.Add(Part(TEXT("HandL"),LeftArm,TEXT("Sphere"),{0,0,-57},{10,8,12}));
    Skin.Add(Part(TEXT("HandR"),RightArm,TEXT("Sphere"),{0,0,-57},{10,8,12}));
    auto* Nose=Part(TEXT("Nose"),BodyPivot,TEXT("Sphere"),{10,0,164},{5,5,7}); Skin.Add(Nose);
    Shoes.Add(Part(TEXT("EyeL"),BodyPivot,TEXT("Sphere"),{9,-4.8,168},{2,2,2}));
    Shoes.Add(Part(TEXT("EyeR"),BodyPivot,TEXT("Sphere"),{9,4.8,168},{2,2,2}));
    BasketGrip=Pivot(TEXT("BasketGrip"),RightArm,{0,0,-57});
    Basket=Part(TEXT("Basket"),BasketGrip,TEXT("Cube"),FVector::ZeroVector,FVector(100));
    PaperBag=Part(TEXT("PaperBag"),BasketGrip,TEXT("Cube"),{0,0,-22},FVector(100));
    PaperBag->SetVisibility(false);
    ShoppingArticle=Part(TEXT("ShoppingArticle"),Scene,TEXT("Cube"),FVector::ZeroVector,FVector(100));
    ShoppingArticle->SetVisibility(false);
    const TCHAR* ItemNames[]={TEXT("BasketItem"),TEXT("BasketItem2"),TEXT("BasketItem3"),TEXT("BasketItem4"),TEXT("BasketItem5"),TEXT("BasketItem6")};
    for(const TCHAR* ItemName:ItemNames)
    {
        auto* Item=Part(ItemName,BasketGrip,TEXT("Cube"),FVector::ZeroVector,FVector(100));
        Item->SetVisibility(false);
        BasketMeshes.Add(Item);
    }
}
void AMarketCustomer::Initialize(uint64 InId,float InSpeed,int32 InAppearance)
{
    Id=InId; Speed=FMath::Clamp(InSpeed,50.f,300.f);
    const TCHAR* Shirts[]={TEXT("Blue"),TEXT("Green"),TEXT("Orange"),TEXT("Cream"),TEXT("Burgundy")};
    const TCHAR* SkinColors[]={TEXT("SkinLight"),TEXT("SkinMedium"),TEXT("SkinDark")};
    const TCHAR* Shirt=Shirts[InAppearance%5]; const TCHAR* SkinColor=SkinColors[InAppearance%3];
    auto Apply=[](UStaticMeshComponent* P,const TCHAR* Shape,const TCHAR* Mat) { P->SetStaticMesh(MarketVisuals::Shape(Shape)); MarketVisuals::Paint(P,Mat); };
    Apply(Torso,TEXT("Sphere"),Shirt); Apply(Hips,TEXT("Sphere"),TEXT("Denim"));
    Apply(Head,TEXT("Sphere"),SkinColor); Apply(Neck,TEXT("Cylinder"),SkinColor); Apply(Hair,TEXT("Sphere"),TEXT("Hair"));
    for(int32 I=0;I<Clothing.Num();++I) Apply(Clothing[I],TEXT("Cylinder"),I<2?TEXT("Denim"):Shirt);
    for(int32 I=0;I<Skin.Num();++I) Apply(Skin[I],I<2?TEXT("Cylinder"):TEXT("Sphere"),SkinColor);
    for(const auto& P:Shoes) Apply(P,TEXT("Sphere"),TEXT("Black"));
    if(auto* Model=MarketVisuals::Model(TEXT("SM_Panier")))
    {
        Basket->SetStaticMesh(Model);
        // The GLB has two handle bars and an open 30 x 20 cm tray recessed 30 cm below its grip.
        const auto Bounds=Model->GetBounds();
        bBasketLongAcrossX=Bounds.BoxExtent.X>=Bounds.BoxExtent.Y;
        const FVector Center(bBasketLongAcrossX?7.1:0.,bBasketLongAcrossX?0.:7.1,-15.);
        Basket->SetRelativeTransform(MarketVisuals::Fit(Model,Center,30.f));
        BasketFloorCenter=Center+FVector(0,0,-13.4);
    }
    else
    {
        Basket->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
        MarketVisuals::Paint(Basket,TEXT("Green"));
        Basket->SetRelativeLocation(FVector(7.1,0.,-29.4));
        Basket->SetRelativeScale3D(FVector(.30,.20,.02));
        BasketFloorCenter=FVector(7.1,0.,-28.4);
    }
    SetBasketFilled(false);
    const float HeightFactor=.94f+static_cast<float>(InAppearance%5)*.025f;
    SetActorScale3D(FVector(HeightFactor));
}
void AMarketCustomer::SetBasketFilled(bool bFilled,bool bCola)
{
    SetBasketProducts(bFilled && !bCola ? 1 : 0,bFilled && bCola ? 1 : 0);
}
void AMarketCustomer::HideShoppingBasket()
{
    BasketGrip->SetVisibility(false,true);
}
void AMarketCustomer::UnloadAtCheckout()
{
    Basket->SetVisibility(false);
    for(auto& Item:BasketMeshes) Item->SetVisibility(false);
}
void AMarketCustomer::OfferCheckoutAt(const FVector& Target)
{
    PaymentTarget=Target;
}
void AMarketCustomer::TakeCheckoutBag()
{
    PaymentTarget.Reset();
    LeftArm->SetRelativeScale3D(FVector::OneVector);
    UnloadAtCheckout();
    auto* Bag=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/MarketEmpire/Checkout/SM_Sac_Courses_Papier.SM_Sac_Courses_Papier"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if(Bag)
    {
        PaperBag->SetStaticMesh(Bag);
        PaperBag->SetRelativeTransform(MarketVisuals::Fit(Bag,{0,0,-22},46.5f));
    }
    else
    {
        PaperBag->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
        MarketVisuals::Paint(PaperBag,TEXT("Kraft"));
        PaperBag->SetRelativeTransform(FTransform(FRotator::ZeroRotator,FVector(0,0,-18),FVector(.20,.32,.36)));
    }
    BagHandoff=.5f;
}

void AMarketCustomer::SetBasketProducts(int32 Cereal,int32 Cola)
{
    TArray<Market::Product> Contents;
    for(int32 I=0;I<FMath::Clamp(Cereal,0,BasketMeshes.Num());++I) Contents.Add(Market::Product::Cereals);
    const int32 ColaCount=FMath::Clamp(Cola,0,BasketMeshes.Num()-Contents.Num());
    for(int32 I=0;I<ColaCount;++I) Contents.Add(Market::Product::Cola);
    SetBasketProducts(Contents);
}
void AMarketCustomer::SetBasketProducts(const TArray<Market::Product>& Contents)
{
    TArray<UStaticMesh*> Meshes;
    for(auto SKU:Contents) Meshes.Add(BasketProductMesh(SKU));
    SetBasketMeshes(Meshes);
}
void AMarketCustomer::SetBasketMeshes(const TArray<UStaticMesh*>& Meshes)
{
    PaymentTarget.Reset();
    ResetShelfPickup();
    const int32 Count=FMath::Min(Meshes.Num(),BasketMeshes.Num());
    const FVector Long=bBasketLongAcrossX?FVector::XAxisVector:FVector::YAxisVector;
    const FVector Across=bBasketLongAcrossX?FVector::YAxisVector:-FVector::XAxisVector;
    const double TrayYaw=bBasketLongAcrossX?0.:90.;
    for(int32 I=0;I<BasketMeshes.Num();++I)
    {
        auto* Item=BasketMeshes[I].Get();
        auto* Product=I<Count?Meshes[I]:nullptr;
        Item->SetVisibility(I<Count && Product);
        if(I>=Count || !Product) continue;
        const double Along=Count>3?(I%3-1)*8.:(Count==1 || I==2 ? 0. : (I==0 ? -7. : 7.));
        const double Lateral=Count>3?(I<3?-4.5:4.5):(Count<3 ? 0. : (I==2 ? 4.7 : -4.4));
        const float Height=static_cast<float>(Product->GetBounds().BoxExtent.Z*2.);
        const float YawDelta=I==0?-5.f:I==1?7.f:-2.f;
        const FVector Center=BasketFloorCenter+Long*Along+Across*Lateral+FVector(0,0,Height*.5);
        Item->SetStaticMesh(Product);
        Item->SetRelativeTransform(MarketVisuals::Fit(Product,Center,Height,FRotator(0,TrayYaw+YawDelta,0)));
    }
}
void AMarketCustomer::ResetShelfPickup()
{
    PickupElapsed=-1.f;
    BasketPlanCount=0;
    BasketPicked=0;
    ShoppingArticle->SetVisibility(false);
    LeftArm->SetRelativeScale3D(FVector::OneVector);
}
bool AMarketCustomer::StartMeshPickup(const TArray<UStaticMesh*>& Meshes,const FTransform& Source)
{
    if(Meshes.IsEmpty() || Meshes.Num()>BasketMeshes.Num() || !Meshes.Last()) return false;
    SetBasketMeshes(Meshes);
    BasketPlanCount=Meshes.Num();
    BasketPicked=Meshes.Num()-1;
    BasketMeshes[BasketPicked]->SetVisibility(false);
    if(!StartShelfPickup(Source.TransformPosition(Meshes.Last()->GetBounds().Origin),Source.Rotator())) return false;
    PickupSource=Source;
    ShoppingArticle->SetWorldTransform(Source);
    return true;
}
void AMarketCustomer::PrepareBasketPickup(const TArray<Market::Product>& Contents)
{
    SetBasketProducts(Contents);
    for(const auto& Item:BasketMeshes)
    {
        if(Item->IsVisible()) ++BasketPlanCount;
        Item->SetVisibility(false);
    }
}
bool AMarketCustomer::StartShelfPickup(const FVector& Center,const FRotator& Rotation)
{
    if(PickupElapsed>=0.f || BasketPicked>=BasketPlanCount || !BasketMeshes.IsValidIndex(BasketPicked)) return false;
    UStaticMesh* Product=BasketMeshes[BasketPicked]->GetStaticMesh();
    if(!Product) return false;
    const float Height=static_cast<float>(Product->GetBounds().BoxExtent.Z*2.);
    PickupSource=MarketVisuals::Fit(Product,Center,Height,Rotation);
    ShoppingArticle->SetStaticMesh(Product);
    ShoppingArticle->SetWorldTransform(PickupSource);
    PickupElapsed=0.f;
    return true;
}
void AMarketCustomer::ReachLeftHand(const FVector& WorldTarget)
{
    const FTransform Parent=BodyPivot->GetComponentTransform();
    const FVector Offset=Parent.InverseTransformPosition(WorldTarget)-LeftArm->GetRelativeLocation();
    if(Offset.IsNearlyZero()) return;
    LeftArm->SetRelativeRotation(FQuat::FindBetweenNormals(-FVector::UpVector,Offset.GetSafeNormal()));
    LeftArm->SetRelativeScale3D(FVector(1.,1.,FMath::Clamp(Offset.Size()/57.,.80,1.30)));
}
bool AMarketCustomer::AdvanceShelfPickup(float DeltaSeconds,bool& bLifted)
{
    bLifted=false;
    if(PickupElapsed<0.f || !BasketMeshes.IsValidIndex(BasketPicked)) return false;
    constexpr float ReachDuration=.30f, TransferDuration=.58f, SettleDuration=.14f;
    const float Previous=PickupElapsed;
    PickupElapsed+=FMath::Max(0.f,DeltaSeconds);
    const FVector IdleHand=BodyPivot->GetComponentTransform().TransformPosition(LeftArm->GetRelativeLocation()-FVector(0,0,57));
    UStaticMeshComponent* Final=BasketMeshes[BasketPicked].Get();
    const FTransform Destination=Final->GetComponentTransform();
    const UStaticMesh* ProductMesh=Final->GetStaticMesh();
    const FVector LocalGrip=ProductMesh?ProductMesh->GetBounds().Origin+FVector(0,0,ProductMesh->GetBounds().BoxExtent.Z*.40):FVector::ZeroVector;
    const auto Smooth=[](float T){return T*T*(3.f-2.f*T);};
    if(PickupElapsed<ReachDuration)
    {
        ReachLeftHand(FMath::Lerp(IdleHand,PickupSource.TransformPosition(LocalGrip),Smooth(PickupElapsed/ReachDuration)));
        return false;
    }
    bLifted=Previous<ReachDuration;
    const float T=FMath::Clamp((PickupElapsed-ReachDuration)/TransferDuration,0.f,1.f);
    if(T<1.f)
    {
        const float Ease=Smooth(T);
        const FVector At=FMath::Lerp(PickupSource.GetLocation(),Destination.GetLocation(),Ease)+FVector(0,0,23.f*4.f*T*(1.f-T));
        const FTransform Current(FQuat::Slerp(PickupSource.GetRotation(),Destination.GetRotation(),Ease),
            At,FMath::Lerp(PickupSource.GetScale3D(),Destination.GetScale3D(),Ease));
        ShoppingArticle->SetWorldTransform(Current);
        ShoppingArticle->SetVisibility(true);
        ReachLeftHand(Current.TransformPosition(LocalGrip));
        return false;
    }
    ShoppingArticle->SetVisibility(false);
    Final->SetVisibility(true);
    const float Return=FMath::Clamp((PickupElapsed-ReachDuration-TransferDuration)/SettleDuration,0.f,1.f);
    ReachLeftHand(FMath::Lerp(Destination.TransformPosition(LocalGrip),IdleHand,Smooth(Return)));
    if(Return<1.f) return false;
    ++BasketPicked;
    PickupElapsed=-1.f;
    LeftArm->SetRelativeScale3D(FVector::OneVector);
    return true;
}
void AMarketCustomer::SetPath(const TArray<FVector>& Points,double ArrivalRadius)
{
    Waypoints=Points;
    WaypointIndex=0;
    FinalArrivalRadius=ArrivalRadius;
    LastRouteProgress=GetWorld()->GetTimeSeconds();
    InvalidateRoute();
}
bool AMarketCustomer::IsRouteStalled() const
{
    return !ReachedDestination() && GetWorld()->GetTimeSeconds()-LastRouteProgress>=12.;
}
void AMarketCustomer::InvalidateRoute()
{
    Path.Reset();
    PathIndex=0;
    NextRouteAttempt=0.;
}
void AMarketCustomer::Face(const FVector& Position)
{
    FVector Direction=Position-GetActorLocation(); Direction.Z=0;
    if(!Direction.IsNearlyZero()) SetActorRotation(Direction.Rotation());
}
void AMarketCustomer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AdvanceStoreMovement(DeltaSeconds);
}
void AMarketCustomer::AdvanceStoreMovement(float DeltaSeconds)
{
    if(BagHandoff>=0.f)
    {
        BagHandoff-=DeltaSeconds;
        if(BagHandoff<=0.f) { PaperBag->SetVisibility(true); BagHandoff=-1.f; }
    }
    bool bWalking=false;
    const double Now=GetWorld()->GetTimeSeconds();
    if(!ReachedDestination() && !Path.IsValidIndex(PathIndex) && Now>=NextRouteAttempt)
    {
        PathIndex=0;
        for(int32 I=WaypointIndex;I<Waypoints.Num();++I)
        {
            const bool Flexible=I==Waypoints.Num()-1 && FinalArrivalRadius>0.;
            const bool Found=Flexible?MarketNavigation::RouteNearby(*this,Waypoints[I],FinalArrivalRadius,Path):
                MarketNavigation::Route(*this,Waypoints[I],Path);
            if(!Found) continue;
            WaypointIndex=I;
            break;
        }
        NextRouteAttempt=Now+.35;
    }
    float DistanceLeft=BagHandoff>0.f?0.f:Speed*FMath::Max(0.f,DeltaSeconds);
    while(Path.IsValidIndex(PathIndex) && DistanceLeft>0.f)
    {
        const FVector Here=GetActorLocation(); const FVector Target=Path[PathIndex];
        const FVector Delta=Target-Here; const float Distance=Delta.Size();
        if(Distance<1.f) { SetActorLocation(Target); ++PathIndex; continue; }
        const float Step=FMath::Min(Distance,DistanceLeft);
        const FRotator Desired=Delta.Rotation();
        SetActorRotation(FMath::RInterpTo(GetActorRotation(),FRotator(0,Desired.Yaw,0),DeltaSeconds,10.f));
        const FVector Next=Here+Delta*(Step/Distance);
        if(!MarketNavigation::ClearStep(*this,Here,Next))
        {
            InvalidateRoute();
            NextRouteAttempt=Now+.25;
            break;
        }
        SetActorLocation(Next,false);
        DistanceLeft-=Step; bWalking=true;
        if(Step>=Distance) ++PathIndex;
    }
    if(bWalking) LastRouteProgress=Now;
    const FVector Here=GetActorLocation();
    const bool bWithinArrivalArea=FinalArrivalRadius>0. && WaypointIndex==Waypoints.Num()-1 &&
        FVector::DistSquared(Here,Waypoints[WaypointIndex])<=FMath::Square(FinalArrivalRadius) &&
        MarketNavigation::ClearStep(*this,Here,Here+FVector(0,0,.1));
    if(bWithinArrivalArea || (!Path.IsEmpty() && PathIndex==Path.Num()))
    {
        ++WaypointIndex;
        InvalidateRoute();
    }
    if(bWalking) Phase+=DeltaSeconds*9.f;
    const float Swing=bWalking?FMath::Sin(Phase)*24.f:0.f;
    LeftLeg->SetRelativeRotation(FRotator(Swing,0,0)); RightLeg->SetRelativeRotation(FRotator(-Swing,0,0));
    if(PaymentTarget.IsSet()) ReachLeftHand(*PaymentTarget);
    else if(PickupElapsed<0.f) LeftArm->SetRelativeRotation(FRotator(-Swing*.65f,0,0));
    RightArm->SetRelativeRotation(FRotator(3.f,0,0));
    BodyPivot->SetRelativeLocation(FVector(0,0,bWalking?FMath::Abs(FMath::Sin(Phase))*1.8f:0.f));
}
