#include "MarketFurnitureLabel.h"
#include "MarketFurnitureSpec.h"
#include "MarketVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Actor.h"

namespace MarketFurnitureLabel
{
namespace
{
constexpr double Width=84., Height=26., TextCenter=11.;

template<typename T>
T* LabelLayer(UTextRenderComponent& Label,FName Name,const TCHAR* Material)
{
    auto* Owner=Label.GetOwner();
    if(auto* Existing=FindObjectFast<T>(Owner,Name)) return Existing;
    auto* Layer=NewObject<T>(Owner,Name,RF_Transient);
    Owner->AddInstanceComponent(Layer);
    Layer->SetupAttachment(&Label);
    Layer->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
    MarketVisuals::Paint(Layer,Material);
    Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Layer->SetCanEverAffectNavigation(false);
    Layer->SetCastShadow(false);
    Layer->ComponentTags.Add(TEXT("FurnitureParcelLabel"));
    Layer->RegisterComponent();
    return Layer;
}

void DrawIcon(UInstancedStaticMeshComponent& Ink,Market::Furniture Kind)
{
    Ink.ClearInstances();
    const auto Line=[&](double X1,double Y1,double X2,double Y2)
    {
        const FVector A(-.10,TextCenter+27.-X1, -Y1), B(-.10,TextCenter+27.-X2,-Y2);
        const auto Direction=B-A;
        const auto Pose=FTransform(FQuat::FindBetweenNormals(FVector::YAxisVector,Direction.GetSafeNormal()),
            (A+B)*.5,FVector(.05,Direction.Size()+.75,1.3)*.01);
        Ink.AddInstance(Pose);
    };
    const auto Frame=[&](double L,double T,double R,double B)
    {
        Line(L,T,R,T); Line(R,T,R,B); Line(R,B,L,B); Line(L,B,L,T);
    };
    switch(Kind)
    {
        case Market::Furniture::Shelf:
            Line(-8,-9,-8,9); Line(8,-9,8,9);
            for(double Y:{-6.,0.,6.}) Line(-8,Y,8,Y);
            break;
        case Market::Furniture::Fridge:
            Frame(-6,-9,6,9); Line(-6,-3,6,-3); Line(-3,-.5,-3,4);
            break;
        case Market::Furniture::Freezer:
            Line(0,-9,0,9); Line(-8,-4.5,8,4.5); Line(-8,4.5,8,-4.5);
            Line(-3,-7,0,-4); Line(0,-4,3,-7); Line(-3,7,0,4); Line(0,4,3,7);
            break;
        case Market::Furniture::Checkout:
            Frame(-9,0,9,3); Frame(-7,3,7,8); Frame(0,-9,8,-4); Line(4,-4,4,0);
            break;
        case Market::Furniture::ReserveRack:
            Line(-9,-9,-9,9); Line(9,-9,9,9); Line(-9,1,9,1); Line(-9,7,9,7);
            Frame(-6,-4,-1,1); Frame(1,-6,6,1);
            break;
    }
}
}

void Print(UTextRenderComponent& Label,const UStaticMeshComponent& Carton,Market::Furniture Kind)
{
    if(!Carton.GetStaticMesh()) return;
    const auto Bounds=Carton.GetStaticMesh()->GetBounds();
    const auto& BoxPose=Carton.GetRelativeTransform();
    const auto Half=Bounds.BoxExtent*BoxPose.GetScale3D().GetAbs();
    const double Scale=FMath::Min(1.6*Half.Y/Width,.88*Half.Z/Height);
    const auto Face=BoxPose.TransformPosition(Bounds.Origin-FVector(Bounds.BoxExtent.X,0.,0.));
    const auto Facing=BoxPose.GetRotation()*FRotator(0.,180.,0.).Quaternion();
    Label.SetRelativeTransform(FTransform(Facing,Face+Facing.RotateVector(FVector(.55,-TextCenter,0.)*Scale),FVector(Scale)));
    Label.SetTextRenderColor(FColor(21,27,32));
    Label.SetCastShadow(false);
    FString Name=Market::FurnitureDefinition(Kind).Name;
    Label.SetWorldSize(8.f);
    Label.SetText(FText::FromString(Name));
    int32 Space=INDEX_NONE;
    if(Label.GetTextLocalSize().Y>52. && Name.FindChar(TCHAR(' '),Space))
    {
        Name.RemoveAt(Space,1);
        Name.InsertAt(Space,TEXT("<br>"));
        Label.SetText(FText::FromString(Name));
    }
    const auto TextSize=Label.GetTextLocalSize();
    const double Fit=FMath::Min3(1.,52./FMath::Max(1.,TextSize.Y),21./FMath::Max(1.,TextSize.Z));
    Label.SetWorldSize(float(8.*Fit));
    auto* Paper=LabelLayer<UStaticMeshComponent>(Label,TEXT("EtiquetteMobilierPapier"),TEXT("Paper"));
    Paper->SetRelativeLocation(FVector(-.28,TextCenter,0.));
    Paper->SetRelativeScale3D(FVector(.13,Width,Height)*.01);
    auto* Ink=LabelLayer<UInstancedStaticMeshComponent>(Label,TEXT("EtiquetteMobilierPicto"),TEXT("Blue"));
    DrawIcon(*Ink,Kind);
}
}
