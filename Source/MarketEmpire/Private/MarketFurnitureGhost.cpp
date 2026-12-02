#include "MarketFurnitureGhost.h"
#include "MarketFixture.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AMarketFurnitureGhost::AMarketFurnitureGhost()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Aperçu")));
    SetActorEnableCollision(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/MarketEmpire/Art/Reassort/M_FurniturePlacement.M_FurniturePlacement"));
    GhostMaterial=Material.Object;
}
bool AMarketFurnitureGhost::Build(const AMarketFixture& Furniture)
{
    if(!GhostMaterial) return false;
    Tint=UMaterialInstanceDynamic::Create(GhostMaterial,this);
    Tint->SetScalarParameterValue(TEXT("Opacity"),.41f);
    TArray<UStaticMeshComponent*> Source;
    Furniture.GetComponents(Source);
    TMap<UStaticMesh*,UInstancedStaticMeshComponent*> Batches;
    for(const auto* Part:Source)
    {
        UStaticMesh* Mesh=Part->GetStaticMesh();
        if(!Mesh || !Part->GetVisibleFlag() || Part->GetFName()==TEXT("FurnitureCarton") ||
            Part->GetFName()==TEXT("SlotHighlight") || Part->ComponentHasTag(TEXT("FurnitureParcelLabel"))) continue;
        const auto* Instances=Cast<UInstancedStaticMeshComponent>(Part);
        if(Instances && !Instances->GetInstanceCount()) continue;
        auto& Batch=Batches.FindOrAdd(Mesh);
        if(!Batch)
        {
            Batch=NewObject<UInstancedStaticMeshComponent>(this);
            AddInstanceComponent(Batch);
            Batch->SetupAttachment(GetRootComponent());
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCanEverAffectNavigation(false); Batch->SetCastShadow(false);
            Batch->SetStaticMesh(Mesh);
            for(int32 I=0;I<FMath::Max(1,Batch->GetNumMaterials());++I) Batch->SetMaterial(I,Tint);
            Batch->RegisterComponent();
        }
        const FTransform Local=Part->GetComponentTransform().GetRelativeTransform(Furniture.GetActorTransform());
        if(!Instances) Batch->AddInstance(Local);
        else for(int32 I=0;I<Instances->GetInstanceCount();++I)
        {
            FTransform Item;
            if(Instances->GetInstanceTransform(I,Item,false)) Batch->AddInstance(Item*Local);
        }
    }
    SetValidTint(false);
    return !Batches.IsEmpty();
}
void AMarketFurnitureGhost::SetValidTint(bool bValid)
{
    if(!Tint || (LastValid.IsSet() && *LastValid==bValid)) return;
    LastValid=bValid;
    Tint->SetVectorParameterValue(TEXT("Color"),bValid?FLinearColor(.025f,.9f,.61f,.48f):FLinearColor(1.f,.045f,.025f,.48f));
}
