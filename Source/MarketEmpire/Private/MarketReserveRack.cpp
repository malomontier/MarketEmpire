#include "MarketReserveRack.h"
#include "MarketCartonVisuals.h"
#include "MarketProductData.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"

namespace
{
constexpr double BayWidth=54.;
constexpr double RackHalfWidth=BayWidth*Market::ReserveBays*.5;
double BayCenter(int32 Bay) { return BayWidth*(Bay+.5)-RackHalfWidth; }
}
AMarketReserveRack::AMarketReserveRack()
{
    auto* Scene=CreateDefaultSubobject<USceneComponent>(TEXT("PiedReserve"));
    SetRootComponent(Scene);
    auto* Volume=CreateDefaultSubobject<UBoxComponent>(TEXT("VolumeReserve"));
    Volume->SetupAttachment(Scene);
    Volume->SetBoxExtent(FVector(26,RackHalfWidth,74));
    Volume->SetRelativeLocation(FVector(0,0,74));
    Volume->SetCollisionProfileName(TEXT("BlockAll"));
}
void AMarketReserveRack::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    auto* Cube=MarketVisuals::Shape(TEXT("Cube"));
    auto* Carton=MarketCartonVisuals::ClosedAsset();
    auto MeshPart=[&](UStaticMesh* Mesh)
    {
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetStaticMesh(Mesh);
        Part->RegisterComponent();
        return Part;
    };
    auto Beam=[&](FVector At,FVector Size,const TCHAR* Material)
    {
        auto* Part=MeshPart(Cube);
        Part->SetRelativeLocation(At);
        Part->SetRelativeScale3D(Size/100.);
        MarketVisuals::Paint(Part,Material);
    };
    auto Label=[&](FVector At,float FontSize)
    {
        auto* Text=NewObject<UTextRenderComponent>(this);
        Text->SetupAttachment(GetRootComponent());
        Text->SetRelativeLocation(At);
        Text->SetRelativeRotation(FRotator(0,180,0));
        Text->SetWorldSize(FontSize);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->RegisterComponent();
        return Text;
    };
    for(double X:{-23.,23.}) for(double Y:{-RackHalfWidth,RackHalfWidth})
        Beam({X,Y,74},{4,4,148},TEXT("Steel"));
    Beam({0,0,40},{50,2*RackHalfWidth,4},TEXT("Steel"));
    Beam({-24.8,0,36},{2.5,2*RackHalfWidth,9},TEXT("Black"));
    Beam({21,0,142},{5,2*RackHalfWidth,14},TEXT("Green"));
    Label({18.2,0,142},8)->SetText(FText::FromString(TEXT("RÉSERVE  ·  CARTONS")));
    for(int Bay=0;Bay<Market::ReserveBays;++Bay)
    {
        Labels.Add(Label({-26.3,BayCenter(Bay),36},3.5f));
        for(int I=0;I<Market::MaxRackStack;++I)
        {
            auto* Box=MeshPart(Carton?Carton:Cube);
            if(!Carton) MarketVisuals::Paint(Box,TEXT("Kraft"));
            Box->SetVisibility(false);
            Boxes.Add(Box);
        }
    }
}
int32 AMarketReserveRack::BayAt(const FVector& ImpactPoint) const
{
    const FVector Local=GetActorTransform().InverseTransformPosition(ImpactPoint);
    return FMath::Clamp(FMath::FloorToInt((Local.Y+RackHalfWidth)/BayWidth),0,Market::ReserveBays-1);
}
FVector AMarketReserveRack::Approach(int32 Bay) const
{
    return GetActorTransform().TransformPosition({-82.,BayCenter(Bay),0.});
}
void AMarketReserveRack::Display(const Market::ReserveStock& Stock)
{
    if(Labels.Num()!=Market::ReserveBays) return;
    if(Displayed.IsSet() && Displayed.GetValue()==Stock) return;
    Displayed=Stock;
    for(int Bay=0;Bay<Market::ReserveBays;++Bay)
    {
        const auto& Stack=Stock.Bays[Bay];
        const bool Leased=Stock.EmployeeBay==Bay;
        const bool Assigned=Stack.Size || Leased;
        Labels[Bay]->SetText(FText::FromString(Assigned?
            FString::Printf(TEXT("%s × %d"),Market::Definition(Stack.SKU).Name,Stack.Size):
            FString::Printf(TEXT("Libre %d"),Bay+1)));
        const double Height=80./Market::RackCapacity(Stack.Box);
        for(int I=0;I<Market::MaxRackStack;++I)
        {
            auto* Box=Boxes[Bay*Market::MaxRackStack+I].Get();
            Box->SetVisibility(I<Stack.Size);
            if(I>=Stack.Size) continue;
            const auto Bounds=Box->GetStaticMesh()->GetBounds();
            const FVector Size(39.,FMath::Min(46.,Height*1.25),FMath::Min(43.,Height-1.));
            const FVector Scale=Size/(Bounds.BoxExtent*2.);
            Box->SetRelativeScale3D(Scale);
            Box->SetRelativeLocation(FVector(0,BayCenter(Bay),42.+Size.Z*(I+.5))-Bounds.Origin*Scale);
        }
    }
}
