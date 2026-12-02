#pragma once
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace MarketVisuals
{
inline UStaticMesh* Shape(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path);
}
inline UStaticMesh* Model(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Generated/Models/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}
inline UMaterialInterface* Material(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Generated/Materials/M_%s.M_%s"),Name,Name);
    return LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}
inline void Paint(UStaticMeshComponent* Mesh,const TCHAR* Name)
{
    if (!Mesh) return;
    Mesh->SetMaterial(0,Material(Name));
}
inline FTransform Fit(UStaticMesh* Mesh,const FVector& Center,float Height,const FRotator& Rotation=FRotator::ZeroRotator)
{
    if (!Mesh) return FTransform(Rotation,Center,FVector::OneVector);
    const FBoxSphereBounds Bounds=Mesh->GetBounds();
    const float Scale=Height/FMath::Max(1.f,static_cast<float>(Bounds.BoxExtent.Z*2.0));
    return FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),FVector(Scale));
}
}
