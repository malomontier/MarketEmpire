#include "MarketCharacter.h"
#include "MarketCartonVisuals.h"
#include "MarketFurnitureGhost.h"
#include "MarketFurnitureKind.h"
#include "MarketFurnitureSpec.h"
#include "MarketFurnitureLabel.h"
#include "MarketGameMode.h"
#include "MarketFixture.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void AMarketCharacter::CacheFurnitureFloors()
{
    if(!FurnitureFloors.IsEmpty()) return;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* Surface=It->GetStaticMeshComponent();
        if(!Surface || !Surface->IsQueryCollisionEnabled()) continue;
        const auto& B=Surface->Bounds;
        // StoreV02 antérieur au tag porte ces deux dalles de fondation non subdivisées.
        const bool bLegacy=It->ActorHasTag(TEXT("MarketV02Generated")) &&
            ((B.Origin.Equals(FVector(0,0,-12.5),1.) && B.BoxExtent.Equals(FVector(700,500,12.5),2.)) ||
             (B.Origin.Equals(FVector(-1300,0,-15),1.) && B.BoxExtent.Equals(FVector(600,700,15),2.)));
        if(It->ActorHasTag(TEXT("MarketPlacementFloor")) || It->ActorHasTag(TEXT("ME_AfterRain_Terrain_v1")) || bLegacy)
            FurnitureFloors.Add(Surface);
    }
}
bool AMarketCharacter::QueryFurnitureFloor(FHitResult& Hit) const
{
    const FVector Start=Camera->GetComponentLocation();
    const FVector End=Start+Camera->GetForwardVector()*450.;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketFurnitureFloor),false,this);
    Hit=FHitResult();
    Hit.ImpactPoint=End;
    for(auto Floor:FurnitureFloors)
    {
        FHitResult Candidate;
        if(Floor.IsValid() && Floor->LineTraceComponent(Candidate,Start,End,Query) && Candidate.ImpactNormal.Z>.98 &&
            (!Hit.bBlockingHit || Candidate.Time<Hit.Time))
        {
            Hit=Candidate;
            // Chaos body traces report overlaps even for solid floors selected by this component query.
            Hit.bBlockingHit=true;
        }
    }
    return Hit.bBlockingHit;
}
#if WITH_EDITOR
FString AMarketCharacter::FurnitureFloorDiagnosticForQA() const
{
    FHitResult Floor;
    const bool Found=QueryFurnitureFloor(Floor);
    const AActor* Surface=Floor.GetActor();
    return FString::Printf(TEXT("sols=%d sol=%s impact=%s nz=%.2f raison=\"%s\" caméra=%s rotation=%s"),
        FurnitureFloors.Num(),Surface?*Surface->GetActorNameOrLabel():TEXT("aucun"),Found?*Floor.ImpactPoint.ToCompactString():TEXT("-"),
        Floor.ImpactNormal.Z,*PlacementReason,*Camera->GetComponentLocation().ToCompactString(),*Camera->GetComponentRotation().ToCompactString());
}
#endif
bool AMarketCharacter::WantsFurnitureSnap() const
{
    const auto* PC=Cast<APlayerController>(GetController());
    return !PC || !(PC->IsInputKeyDown(EKeys::LeftAlt) || PC->IsInputKeyDown(EKeys::RightAlt));
}
void AMarketCharacter::HoldFurniture(AMarketFixture& Furniture)
{
    if(!Furniture.IsFurniturePacked() || HeldFurniture.IsValid()) return;
    CacheFurnitureFloors();
    ClearPlacement(); bFillHeld=false;
    HeldFurniture=&Furniture;
    Furniture.SetBeingPositioned(true);
    auto* Box=MarketCartonVisuals::ClosedAsset();
    HeldFurnitureVisual->SetStaticMesh(Box?Box:MarketVisuals::Shape(TEXT("Cube")));
    if(!Box) MarketVisuals::Paint(HeldFurnitureVisual,TEXT("Kraft"));
    HeldFurnitureVisual->SetRelativeTransform(MarketVisuals::Fit(HeldFurnitureVisual->GetStaticMesh(),{57,20,-28},34.f,FRotator(0,-12,0)));
    HeldFurnitureVisual->SetVisibility(true);
    MarketFurnitureLabel::Print(*HeldFurnitureLabel,*HeldFurnitureVisual,*MarketFurnitureKind::For(Furniture.Station()));
    HeldFurnitureLabel->SetVisibility(true,true);
}
void AMarketCharacter::BeginFurniturePlacement(AMarketFixture& Furniture)
{
    if(FurnitureGhost || !Furniture.IsMovableFurniture()) return;
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(!GM || !GM->CanHandleFurniture(Furniture)) return;
    CacheFurnitureFloors();
    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    FurnitureGhost=GetWorld()->SpawnActor<AMarketFurnitureGhost>(Furniture.GetActorLocation(),Furniture.GetActorRotation(),Params);
    if(!FurnitureGhost || !FurnitureGhost->Build(Furniture))
    { if(FurnitureGhost) FurnitureGhost->Destroy(); FurnitureGhost=nullptr; return; }
    MovingFurniture=&Furniture;
    PlacementYaw=FRotator::NormalizeAxis(Furniture.GetActorRotation().Yaw);
    Furniture.SetBeingPositioned(true);
    HeldFurnitureVisual->SetVisibility(false);
    HeldFurnitureLabel->SetVisibility(false,true);
    UpdateFurniturePlacement();
}
void AMarketCharacter::UpdateFurniturePlacement()
{
    const auto* Furniture=MovingFurniture.Get();
    if(!Furniture || !FurnitureGhost) return;
    FHitResult Hit;
    QueryFurnitureFloor(Hit);
    FMarketFurniturePose Candidate;
    bFurniturePreviewValid=Furniture->EvaluatePlacement(Hit,PlacementYaw,Candidate,PlacementReason,WantsFurnitureSnap());
    PreviewLocation=Candidate.Location;
    FurnitureGhost->SetActorLocationAndRotation(PreviewLocation,FRotator(0,Candidate.Yaw,0));
    FurnitureGhost->SetValidTint(bFurniturePreviewValid);
}
void AMarketCharacter::ConfirmFurniture()
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* Furniture=MovingFurniture.Get();
    if(!GM || !Furniture) return;
    UpdateFurniturePlacement();
    FHitResult Hit;
    if(!bFurniturePreviewValid || !QueryFurnitureFloor(Hit) || !GM->PlaceFurniture(*Furniture,Hit,PlacementYaw,WantsFurnitureSnap())) return;
    CancelFurniturePlacement(); ReleaseHeldFurniture();
}
void AMarketCharacter::CancelFurniturePlacement()
{
    auto* Furniture=MovingFurniture.Get();
    if(FurnitureGhost) FurnitureGhost->Destroy();
    FurnitureGhost=nullptr;
    if(Furniture && Furniture!=HeldFurniture.Get()) Furniture->SetBeingPositioned(false);
    MovingFurniture.Reset();
    bFurniturePreviewValid=false; PlacementReason.Reset();
    if(HeldFurnitureVisual) HeldFurnitureVisual->SetVisibility(HeldFurniture.IsValid());
    if(HeldFurnitureLabel) HeldFurnitureLabel->SetVisibility(HeldFurniture.IsValid(),true);
}
void AMarketCharacter::ReleaseHeldFurniture()
{
    if(auto* Furniture=HeldFurniture.Get()) Furniture->SetBeingPositioned(false);
    HeldFurniture.Reset();
    if(HeldFurnitureVisual) HeldFurnitureVisual->SetVisibility(false);
    if(HeldFurnitureLabel) HeldFurnitureLabel->SetVisibility(false,true);
}
void AMarketCharacter::DropHeldFurniture()
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* Furniture=HeldFurniture.Get();
    if(!GM || !Furniture) return;
    FHitResult Floor;
    if(QueryFurnitureFloor(Floor) && GM->DropFurnitureParcel(*Furniture,Floor,GetControlRotation().Yaw))
        ReleaseHeldFurniture();
}
void AMarketCharacter::SellHeldFurniture()
{
    if(IsMovingFurniture() || PricePanel || TerminalPanel) return;
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* Furniture=HeldFurniture.IsValid()?HeldFurniture.Get():FocusedFixture();
    if(GM && Furniture && GM->IsFurnitureParcel(*Furniture) && GM->SellFurniture(*Furniture)) ReleaseHeldFurniture();
}
void AMarketCharacter::RotateFurniture(double Direction)
{
    if(!IsMovingFurniture()) return;
    const auto* PC=Cast<APlayerController>(GetController());
    const bool Fast=PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
    PlacementYaw=FRotator::NormalizeAxis(PlacementYaw+Direction*(Fast?45.:15.));
    UpdateFurniturePlacement();
}
void AMarketCharacter::RotateFurnitureClockwise() {RotateFurniture(1.);}
void AMarketCharacter::RotateFurnitureCounterclockwise() {RotateFurniture(-1.);}
double AMarketCharacter::FurniturePreviewYaw() const
{
    return FurnitureGhost?FurnitureGhost->GetActorRotation().Yaw:PlacementYaw;
}
FString AMarketCharacter::FurniturePlacementHint() const
{
    if(IsMovingFurniture()) return FString::Printf(TEXT("%s  ·  %.0f°  ·  Clic : placer   Molette / R : tourner   Maj : 45°   Alt : libre   Clic droit : annuler"),*PlacementReason,FurniturePreviewYaw());
    const auto* Parcel=HeldFurniture.Get();
    if(!Parcel) return {};
    const auto Kind=*MarketFurnitureKind::For(Parcel->Station());
    const auto Price=Market::FurnitureResale(Kind);
    return FString::Printf(TEXT("%s   ·   C / clic : déployer   ·   G : déposer   ·   X : revendre %lld,%02lld €"),
        Market::FurnitureDefinition(Kind).Name,Price/100,Price%100);
}
