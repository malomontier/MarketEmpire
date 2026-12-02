#pragma once
#include "MarketVisuals.h"
#include "MarketProductData.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Actor.h"

namespace MarketCartonLabel
{
inline void Update(AActor& Owner,USceneComponent* Parent,Market::Product SKU,int32 Count,const FVector& Offset=FVector::ZeroVector)
{
    if(!Parent) return;
    const auto Ink=FColor(31,35,38);
    const bool bCold=Market::Definition(SKU).StorageType==Market::Storage::Fridge;
    const auto Accent=SKU==Market::Product::EauSource?FColor(32,87,145):
        SKU==Market::Product::ThePeche?FColor(164,81,35):SKU==Market::Product::EauMinerale?FColor(23,75,54):
        SKU==Market::Product::Orange?FColor(179,67,13):SKU==Market::Product::CitronVert?FColor(28,114,42):
        bCold?FColor(150,29,39):FColor(24,56,86);
    const TCHAR* ShortName=SKU==Market::Product::EauMineralePack6?TEXT("PACK MINERAL x6"):SKU==Market::Product::EauSourcePack6?TEXT("PACK EAU x6"):SKU==Market::Product::Cola?TEXT("COLA"):SKU==Market::Product::Orange?TEXT("ORANGE"):
        SKU==Market::Product::CitronVert?TEXT("CITRON VERT"):SKU==Market::Product::EauSource?TEXT("EAU SOURCE"):
        SKU==Market::Product::ThePeche?TEXT("TH\u00C9 P\u00CACHE"):SKU==Market::Product::EauMinerale?TEXT("EAU MIN\u00C9RALE"):TEXT("C\u00C9R\u00C9ALES");
    const TCHAR* Lot=SKU==Market::Product::EauMineralePack6?TEXT("MIN-6X50"):SKU==Market::Product::EauSourcePack6?TEXT("SRC-6X50"):SKU==Market::Product::EauSource?TEXT("SRC-050"):SKU==Market::Product::ThePeche?TEXT("THP-050"):
        SKU==Market::Product::EauMinerale?TEXT("MIN-050"):SKU==Market::Product::Orange?TEXT("ORG-050"):SKU==Market::Product::CitronVert?TEXT("LME-050"):
        bCold?TEXT("COL-050"):TEXT("CER-001");

    for(int32 Side:{-1,0,1})
    {
        const bool bFront=Side==0;
        const FRotator Rotation(0,bFront?180.:Side*90.,0);
        const FVector Center=Offset+(bFront?FVector(-22.8,0,23.):FVector(-4.5,Side*17.05,23.));
        const auto Point=[&](double Across,double Height,double Depth)
        {
            return Center+Rotation.RotateVector(FVector(Depth,Across,Height));
        };
        const auto Name=[&](const TCHAR* Role)
        {
            return FName(*FString::Printf(TEXT("ContenuCarton_%s_%d"),Role,Side+1));
        };
        auto Block=[&](const TCHAR* Role,const TCHAR* Mat,double Across,double Height,double Depth,double Width,double Tall,double Thick)
        {
            const FName Id=Name(Role);
            auto* Mesh=FindObjectFast<UStaticMeshComponent>(&Owner,Id);
            if(!Mesh && Count>0)
            {
                Mesh=NewObject<UStaticMeshComponent>(&Owner,Id,RF_Transient);
                Mesh->SetupAttachment(Parent);
                Mesh->SetRelativeLocation(Point(Across,Height,Depth));
                Mesh->SetRelativeRotation(Rotation);
                Mesh->SetRelativeScale3D(FVector(Thick,Width,Tall)*.01);
                Mesh->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
                MarketVisuals::Paint(Mesh,Mat);
                Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Mesh->SetCastShadow(false);
                Mesh->RegisterComponent();
            }
            if(Mesh) Mesh->SetVisibility(Count>0);
        };
        auto Print=[&](const TCHAR* Role,const FString& Line,double Across,double Height,float Size,FColor Color)
        {
            const FName Id=Name(Role);
            auto* Tag=FindObjectFast<UTextRenderComponent>(&Owner,Id);
            if(!Tag && Count>0)
            {
                Tag=NewObject<UTextRenderComponent>(&Owner,Id,RF_Transient);
                Tag->SetupAttachment(Parent);
                Tag->SetRelativeLocation(Point(Across,Height,.125));
                Tag->SetRelativeRotation(Rotation);
                Tag->SetHorizontalAlignment(EHTA_Center);
                Tag->SetVerticalAlignment(EVRTA_TextCenter);
                Tag->SetWorldSize(Size);
                Tag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Tag->SetCastShadow(false);
                Tag->RegisterComponent();
            }
            if(Tag)
            {
                Tag->SetVisibility(Count>0);
                if(Count>0)
                {
                    Tag->SetTextRenderColor(Color);
                    Tag->SetText(FText::FromString(Line));
                }
            }
        };
        Block(TEXT("Plaque"),TEXT("Paper"),0,0,0,29.4,16.0,.085);
        Block(TEXT("Filet"),TEXT("Black"),0,3.8,.081,25.9,.12,.02);
        Block(TEXT("FiletBas"),TEXT("Black"),0,-3.50,.081,25.9,.12,.02);
        Print(TEXT("Entete"),TEXT("MARKET EMPIRE  /  LOGISTIQUE"),0,5.75,1.30f,Ink);
        Print(TEXT("Produit"),ShortName,-4.9,1.72,FCString::Strlen(ShortName)>9?2.35f:3.30f,Accent);
        Print(TEXT("Texte"),FString::Printf(TEXT("%s\n%02d RESTANT%s"),
            ShortName,Count,Count==1?TEXT(""):TEXT("S")),8.7,.26,1.55f,Ink);
        Print(TEXT("Lot"),FString::Printf(TEXT("LOT  %s\n%s"),Lot,bCold?TEXT("LIQUIDE / HAUT"):TEXT("GARDER AU SEC")),6.55,-5.43,1.12f,Ink);

        double Cursor=-12.65;
        constexpr double Bars[]={.14,.28,.14,.12,.42,.18,.26,.12,.20,.37,.11,.27,.12,.40,.12,.26,.15,.20};
        for(int32 I=0;I<UE_ARRAY_COUNT(Bars);++I)
        {
            const auto Width=Bars[I];
            const FString Symbol=FString::Printf(TEXT("Barre%02d"),I);
            Block(*Symbol,TEXT("Black"),Cursor+Width*.5,-5.38,.081,Width,2.1,.02);
            Cursor+=Width+(I%3==0?.25:.14);
        }
    }
}
}
