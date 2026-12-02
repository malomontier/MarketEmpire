#pragma once
#include "MarketVisuals.h"

namespace MarketCartonVisuals
{
inline constexpr const TCHAR* FlapMeshes[]={
    TEXT("SM_Carton_Rabat_Avant"),TEXT("SM_Carton_Rabat_Arriere"),
    TEXT("SM_Carton_Rabat_Gauche"),TEXT("SM_Carton_Rabat_Droite")
};
inline constexpr float FlapTravelDegrees[]={160.f,117.f,112.f,112.f};
inline constexpr float FlapTimeOffsets[]={.00f,.16f,.31f,.40f};

inline UStaticMesh* Asset(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}

inline FVector FlapInward(const UStaticMesh& Mesh,int32 Which)
{
    const FVector Origin=Mesh.GetBounds().Origin;
    if(FMath::Max(FMath::Abs(Origin.X),FMath::Abs(Origin.Y))<1.0)
    {
        const FVector Fallback[]={FVector::YAxisVector,-FVector::YAxisVector,FVector::XAxisVector,-FVector::XAxisVector};
        return Fallback[Which];
    }
    return FMath::Abs(Origin.X)>FMath::Abs(Origin.Y) ? FVector(FMath::Sign(Origin.X),0,0) : FVector(0,FMath::Sign(Origin.Y),0);
}

inline void Initialize(UStaticMeshComponent& Body,const TArray<TObjectPtr<UStaticMeshComponent>>& Flaps)
{
    if(auto* Carton=Asset(TEXT("SM_Carton_Base")))
    {
        Body.SetStaticMesh(Carton);
        for(int32 I=0;I<Flaps.Num();++I)
        {
            auto* Wing=Asset(FlapMeshes[I]);
            if(!Wing) continue;
            const FVector Inward=FlapInward(*Wing,I);
            const bool bWideEdge=FMath::Abs(Inward.Y)>.5;
            Flaps[I]->SetStaticMesh(Wing);
            Flaps[I]->SetRelativeLocation(FVector(0,0,bWideEdge?37.52:36.75)-Inward*(bWideEdge?16.55:22.10));
        }
    }
    else
    {
        auto* Model=MarketVisuals::Model(TEXT("SM_CartonLivraison"));
        Body.SetStaticMesh(Model?Model:MarketVisuals::Shape(TEXT("Cube")));
        if(!Model) MarketVisuals::Paint(&Body,TEXT("Kraft"));
        Body.SetRelativeTransform(MarketVisuals::Fit(Body.GetStaticMesh(),{0,0,18},36.f));
    }
}

inline UStaticMesh* ClosedAsset()
{
    static TWeakObjectPtr<UStaticMesh> Mesh;
    if(!Mesh.IsValid()) Mesh=Asset(TEXT("SM_ME_CartonLivraison_Archive"));
    return Mesh.Get();
}
inline FVector ClosedScale(const UStaticMesh& Closed)
{
    const FVector D=Closed.GetBounds().BoxExtent*2;
    return FVector(44.825/FMath::Max(1.,D.X),33.58/FMath::Max(1.,D.Y),37.545/FMath::Max(1.,D.Z));
}
inline void SetLid(UStaticMeshComponent& Body,const TArray<TObjectPtr<UStaticMeshComponent>>& Flaps,float Alpha,bool bVisible)
{
    auto* Closed=ClosedAsset();
    const bool bUseClosed=Closed && Alpha<.015f;
    if(bUseClosed)
    {
        if(Body.GetStaticMesh()!=Closed)
        {
            Body.SetStaticMesh(Closed); Body.SetRelativeScale3D(ClosedScale(*Closed));
        }
    }
    else if(Closed && Body.GetStaticMesh()==Closed)
    {
        Body.SetStaticMesh(Asset(TEXT("SM_Carton_Base"))); Body.SetRelativeScale3D(FVector::OneVector);
    }
    if(bUseClosed) bVisible=false;
    for(int32 I=0;I<Flaps.Num();++I)
    {
        auto* Part=Flaps[I].Get();
        UStaticMesh* Wing=Part->GetStaticMesh();
        Part->SetVisibility(bVisible && Wing!=nullptr);
        if(!Wing) continue;
        const FVector Axis=FVector::CrossProduct(FlapInward(*Wing,I),FVector::UpVector);
        const float Linear=FMath::Clamp((Alpha-FlapTimeOffsets[I])/(1.f-FlapTimeOffsets[I]),0.f,1.f);
        const float Eased=Linear*Linear*(3.f-2.f*Linear);
        Part->SetRelativeRotation(FQuat(Axis,FMath::DegreesToRadians(FlapTravelDegrees[I]*Eased)));
    }
}
}