#include "MarketDoor.h"
#include "MarketCustomer.h"
#include "MarketVisuals.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"

AMarketDoor::AMarketDoor()
{
    PrimaryActorTick.bCanEverTick=true;
    Scene=CreateDefaultSubobject<USceneComponent>(TEXT("Scene")); SetRootComponent(Scene);
    for(int32 I=0;I<2;++I)
    {
        auto* Panel=CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Panel%d"),I));
        Panel->SetupAttachment(Scene); Panels.Add(Panel);
        auto* Pane=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Glass%d"),I));
        Pane->SetupAttachment(Panel); Pane->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pane->SetCastShadow(false); Glass.Add(Pane);
        auto* Solid=CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Collision%d"),I));
        Solid->SetupAttachment(Panel); Solid->SetBoxExtent(FVector(5,67,110)); Solid->SetRelativeLocation(FVector(0,0,110)); Solid->SetCollisionProfileName(TEXT("BlockAll")); Solids.Add(Solid);
        for(int32 J=0;J<4;++J)
        {
            auto* P=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Frame%d_%d"),I,J));
            P->SetupAttachment(Panel); P->SetCollisionEnabled(ECollisionEnabled::NoCollision); Frames.Add(P);
        }
    }
}
void AMarketDoor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform); Assemble(); PositionPanels();
}
void AMarketDoor::BeginPlay()
{
    Super::BeginPlay(); Assemble(); PositionPanels();
}
void AMarketDoor::Assemble()
{
    auto* Cube=MarketVisuals::Shape(TEXT("Cube"));
    for(int32 I=0;I<2;++I)
    {
        Glass[I]->SetStaticMesh(Cube); Glass[I]->SetRelativeLocation(FVector(0,0,110)); Glass[I]->SetRelativeScale3D(FVector(.035,1.30,2.14)); MarketVisuals::Paint(Glass[I],TEXT("Glass"));
        for(int32 J=0;J<4;++J)
        {
            auto* P=Frames[I*4+J].Get(); P->SetStaticMesh(Cube); MarketVisuals::Paint(P,TEXT("Steel"));
            if(J<2) {P->SetRelativeLocation(FVector(0,J==0?-65:65,110));P->SetRelativeScale3D(FVector(.065,.055,2.2));}
            else {P->SetRelativeLocation(FVector(0,0,J==2?4:216));P->SetRelativeScale3D(FVector(.065,1.36,.055));}
        }
    }
}
void AMarketDoor::PositionPanels()
{
    const double Offset=68.0+138.0*OpenAlpha;
    Panels[0]->SetRelativeLocation(FVector(0,-Offset,0)); Panels[1]->SetRelativeLocation(FVector(0,Offset,0));
}
bool AMarketDoor::SomeoneNear() const
{
    auto Near=[this](const AActor* A){ if(!IsValid(A)) return false; FVector D=A->GetActorLocation()-GetActorLocation(); D.Z=0; return D.SizeSquared()<270.0*270.0; };
    if(Near(UGameplayStatics::GetPlayerPawn(this,0))) return true;
    for(TActorIterator<AMarketCustomer> It(GetWorld());It;++It) if(Near(*It)) return true;
    return false;
}
void AMarketDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Target=SomeoneNear()?1.f:0.f;
    const float Next=FMath::FInterpConstantTo(OpenAlpha,Target,DeltaSeconds,3.2f);
    if(!FMath::IsNearlyEqual(Next,OpenAlpha)) {OpenAlpha=Next;PositionPanels();}
}
