#include "MarketFixture.h"
#include "MarketCheckoutCounter.h"
#include "Components/ChildActorComponent.h"
#include "MarketVisuals.h"
#include "MarketCartonVisuals.h"
#include "MarketOakDisplays.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

#define LOCTEXT_NAMESPACE "MarketFixture"

namespace
{
constexpr int32 ShelfRows=4;
constexpr int32 ShelfFacings=4;
constexpr int32 ShelfDepth=3;
constexpr int32 SlotsPerDeck=ShelfFacings*ShelfDepth;
constexpr int32 ShelfLabels=ShelfRows*ShelfFacings;
constexpr int32 MaxShelfStock=ShelfRows*ShelfFacings*ShelfDepth;
constexpr double PriceCardWidth = 32.;
constexpr double PriceCardHeight = 7.5;
constexpr float PriceTextSize = 3.35f;
FTransform PriceCardTransform(const FVector& Center)
{
    return FTransform(FRotator::ZeroRotator, Center + FVector(.4, 0., 0.),
        FVector(.0055, PriceCardWidth / 100., PriceCardHeight / 100.));
}
FText ShelfCardText(const FText& Product, int64 PriceCents)
{
    if (PriceCents < 0) return Product;
    FNumberFormattingOptions CentsFormat;
    CentsFormat.SetUseGrouping(false).SetMinimumIntegralDigits(2);
    return FText::Format(LOCTEXT("ShelfCardWithPrice", "{0}<br>{1},{2} EUR"), Product,
        FText::AsNumber(PriceCents / 100, &FNumberFormattingOptions::DefaultNoGrouping()),
        FText::AsNumber(PriceCents % 100, &CentsFormat));
}
void SetPriceCardText(UTextRenderComponent& Label, const FText& Value)
{
    Label.SetWorldSize(PriceTextSize);
    Label.SetText(Value);
    const FVector Size = Label.GetTextLocalSize();
    const double Ratio = FMath::Max3(1., Size.Y / (PriceCardWidth - 2.5), Size.Z / (PriceCardHeight - 1.2));
    if (Ratio > 1.) Label.SetWorldSize(static_cast<float>(PriceTextSize / Ratio));
}
constexpr double DeckFirst=20.0;
constexpr double DeckPitch=44.0;
constexpr double DeckTop=1.65;
constexpr float CerealHeight=24.6f;
constexpr float ColaHeight=22.52f;
const FRotator ShelfFacing(0.0,90.0,0.0);
constexpr int32 LayersPerProduct = 3;
constexpr const TCHAR* LayerSuffixes[] = {TEXT("LiquideRayon"), TEXT("FilmRayon"), TEXT("PoigneeRayon")};
constexpr int32 LayerPriorities[] = {-1, 1, 2};
TAutoConsoleVariable<int32> OpaqueShelfLiquids(
    TEXT("me.Optics.OpaqueShelfLiquids"), 0,
    TEXT("Liquide en rayon du cola, du thé pêche et du soda orange. 0 : réfractif. 1 : opaque teinté."));

TAutoConsoleVariable<int32> ShelfSecondaryRayTracing(
    TEXT("me.Optics.ShelfSecondaryRayTracing"), 1,
    TEXT("Visibilité en ray tracing du liquide, du film et de la poignée en rayon. 0 : exclus. 1 : inclus."));

FAutoConsoleVariableSink ShelfOpticsSink(FConsoleCommandDelegate::CreateLambda([]
{
    static int32 LastOpaque = 0;
    static int32 LastRayTracing = 1;
    const int32 Opaque = OpaqueShelfLiquids.GetValueOnGameThread();
    const int32 RayTracing = ShelfSecondaryRayTracing.GetValueOnGameThread();
    if (Opaque == LastOpaque && RayTracing == LastRayTracing) return;
    LastOpaque = Opaque;
    LastRayTracing = RayTracing;
    for (TObjectIterator<AMarketFixture> It; It; ++It)
        if (!It->IsTemplate() && IsValid(*It)) It->RefreshShelfOptics();
}));

int32 ProductGroup(Market::Product SKU)
{
    return SKU == Market::Product::Cola ? 0 : SKU == Market::Product::Cereals ? 1 : int32(SKU) + 2;
}

UStaticMesh* ReassortMesh(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}

UMaterialInterface* ShelfMaterial(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/M_%s.M_%s"),Name,Name);
    if(auto* Imported=LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet)) return Imported;
    const TCHAR* Fallback=FCString::Strcmp(Name,TEXT("RayonEtiquette"))==0?TEXT("Paper"):
        FCString::Strcmp(Name,TEXT("RayonFond"))==0?TEXT("Black"):TEXT("Steel");
    return MarketVisuals::Material(Fallback);
}

FVector ShelfCenter(EMarketStation Kind,bool bCola,int32 Deck,int32 Slot)
{
    const int32 Row=FMath::Clamp(Deck,0,ShelfRows-1);
    const int32 Position=FMath::Clamp(Slot,0,SlotsPerDeck-1);
    const int32 Facing=Position%ShelfFacings;
    const int32 Depth=Position/ShelfFacings;
    const double Height=bCola?ColaHeight:CerealHeight;
    return FVector(-28.0+18.0*Depth,MarketOakDisplays::Facing(Kind,Facing),MarketOakDisplays::Level(Kind,Row)+Height*.5);
}

}


AMarketFixture::AMarketFixture()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    Scene=CreateDefaultSubobject<USceneComponent>(TEXT("Scene"));
    SetRootComponent(Scene);
    RegisterAssembly=CreateDefaultSubobject<UChildActorComponent>(TEXT("PosteCaisse"));
    RegisterAssembly->SetupAttachment(Scene);
    FurnitureCarton=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FurnitureCarton"));
    FurnitureCarton->SetupAttachment(Scene);
    FurnitureCarton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FurnitureCarton->SetVisibility(false);
    FurnitureCartonLabel=CreateDefaultSubobject<UTextRenderComponent>(TEXT("FurnitureCartonLabel"));
    FurnitureCartonLabel->SetupAttachment(Scene);
    FurnitureCartonLabel->SetRelativeLocation(FVector(-40.5, 0., 37.));
    FurnitureCartonLabel->SetRelativeRotation(FRotator(0., 180., 0.));
    FurnitureCartonLabel->SetHorizontalAlignment(EHTA_Center);
    FurnitureCartonLabel->SetVerticalAlignment(EVRTA_TextCenter);
    FurnitureCartonLabel->SetTextRenderColor(FColor(42, 33, 22));
    FurnitureCartonLabel->SetWorldSize(8.f);
    FurnitureCartonLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FurnitureCartonLabel->SetVisibility(false);
    Interaction=CreateDefaultSubobject<UBoxComponent>(TEXT("Interaction"));
    Interaction->SetupAttachment(Scene);
    Interaction->SetCollisionProfileName(TEXT("BlockAll"));
    Target=CreateDefaultSubobject<UBoxComponent>(TEXT("Target"));
    Target->SetupAttachment(Scene);
    Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Target->SetCollisionResponseToAllChannels(ECR_Ignore);
    Target->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    SlotHighlight=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SlotHighlight"));
    SlotHighlight->SetupAttachment(Scene);
    SlotHighlight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SlotHighlight->SetCastShadow(false);
    SlotHighlight->SetVisibility(false);
    for(int32 D=0;D<2;++D)
    {
        auto* H=CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("ColdHinge_%d"),D));
        H->SetupAttachment(Scene);
        ColdHinges.Add(H);
        for(int32 PartIndex=0;PartIndex<13;++PartIndex)
        {
            auto* P=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("ColdDoor_%d_%d"),D,PartIndex));
            P->SetupAttachment(H);
            P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            P->SetVisibility(false);
            ColdDoorParts.Add(P);
        }
        auto* Light=CreateDefaultSubobject<URectLightComponent>(*FString::Printf(TEXT("ColdLight_%d"),D));
        Light->SetupAttachment(Scene);
        const double Side=D==0?1.:-1.;
        Light->SetRelativeLocation(FVector(-32.,Side*108.,119.));
        Light->SetRelativeRotation(FRotator(0,-Side*24.,0));
        Light->SetLightColor(FColor(219,235,255));
        Light->SetIntensity(130.f);
        Light->SetSourceWidth(4.f);
        Light->SetSourceHeight(168.f);
        Light->SetAttenuationRadius(195.f);
        Light->SetCastShadows(true);
        Light->SetVisibility(false);
        ColdLighting.Add(Light);
    }
    Sign=CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
    Sign->SetupAttachment(Scene);
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetVerticalAlignment(EVRTA_TextCenter);
    Sign->SetWorldSize(17.f);
    Sign->SetTextRenderColor(FColor(245,248,239));
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->SetRelativeRotation(FRotator(0,180,0));
    ShelfCards=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ShelfPriceCards"));
    ShelfCards->SetupAttachment(Scene);
    ShelfCards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for(int32 I=0;I<ShelfLabels;++I)
    {
        auto* Text=CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("ShelfPrice_%02d"),I));
        Text->SetupAttachment(Scene);
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetWorldSize(PriceTextSize);
        Text->SetTextRenderColor(FColor(37,34,29));
        Text->SetRelativeRotation(FRotator(0,180,0));
        Text->SetVisibility(false);
        ShelfPrices.Add(Text);
    }
    for (int32 I=0;I<66;++I)
    {
        auto* P=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Piece_%02d"),I));
        P->SetupAttachment(Scene);
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        P->SetVisibility(false);
        Pieces.Add(P);
    }
    for (int32 I=0;I<int32(Market::ProductCount)+2;++I)
    {
        auto* P=CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Articles_%d"),I));
        P->SetupAttachment(Scene);
        P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Products.Add(P);
    }
}
void AMarketFixture::ConfigureColdFront(bool bEnabled)
{
    bPlayerDoor=false;
    ColdLeases=0;
    DoorAlpha=0;
    for(const auto& Light:ColdLighting) Light->SetVisibility(bEnabled);
    for(const auto& Part:ColdDoorParts) Part->SetVisibility(bEnabled);
    if(!bEnabled) { SetActorTickEnabled(false); return; }
    if(Kind==EMarketStation::Chiller)
    {
        const double Scale=MarketOakDisplays::DepthScale(true);
        auto* Negative=MarketOakDisplays::Mesh(TEXT("SM_NB_FrigoPorteYNeg"));
        auto* Positive=MarketOakDisplays::Mesh(TEXT("SM_NB_FrigoPorteYPos"));
        for(int32 Module=0;Module<2;++Module)
        {
            const double Y=MarketOakDisplays::ModuleY(true,Module);
            ColdHinges[Module]->SetRelativeLocation(FVector(MarketOakDisplays::OffsetX(true),Y,0.));
            ColdHinges[Module]->SetRelativeRotation(FRotator::ZeroRotator);
            ColdLighting[Module]->SetRelativeLocation(FVector(-30.,Y,172.));
            ColdLighting[Module]->SetRelativeRotation(FRotator(-70.,0.,0.));
            ColdLighting[Module]->SetSourceWidth(88.);
            ColdLighting[Module]->SetSourceHeight(3.);
            for(int32 Index=0;Index<13;++Index)
            {
                auto* Part=ColdDoorParts[Module*13+Index].Get();
                Part->SetVisibility(Index<2);
                if(Index>=2) continue;
                Part->EmptyOverrideMaterials();
                Part->SetStaticMesh(Index==0?Negative:Positive);
                Part->SetRelativeLocation(FVector(-29.1*Scale,Index==0?48.25:-48.25,28.));
                Part->SetRelativeScale3D(FVector(Scale,1.,1.));
                Part->SetCastShadow(false);
            }
        }
        PoseColdDoors();
        SetActorTickEnabled(false);
        return;
    }
    auto* Pane = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/MarketEmpire/Art/Reassort/MI_ME_Optique_VitreFrigo.MI_ME_Optique_VitreFrigo"),
        nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (!Pane) Pane = ShelfMaterial(TEXT("PilotVitrage"));
    const bool bNativePane = Pane && (Pane->GetFName() == TEXT("MI_ME_Optique_VitreFrigo") ||
                                      Pane->GetFName() == TEXT("M_PilotVitrage"));
    for(int32 D=0;D<2;++D)
    {
        const double Side=D==0?1.:-1.;
        ColdLighting[D]->SetRelativeLocation(FVector(-32.,Side*108.,119.));
        ColdLighting[D]->SetRelativeRotation(FRotator(0,-Side*24.,0));
        ColdLighting[D]->SetSourceWidth(4.f);
        ColdLighting[D]->SetSourceHeight(168.f);
        ColdHinges[D]->SetRelativeLocation(FVector(-44.,-Side*113.,0.));
        auto Panel=[&](int32 I,double X,double Across,double Z,double Width,double Span,double Height,bool bGlass=false)
        {
            auto* P=ColdDoorParts[D*13+I].Get();
            const bool bSinglePane = bGlass && bNativePane;
            P->SetStaticMesh(MarketVisuals::Shape(bSinglePane?TEXT("Plane"):TEXT("Cube")));
            P->SetRelativeLocation(FVector(X,Side*Across,Z));
            P->SetRelativeRotation(bSinglePane?FRotator(90,0,0):FRotator::ZeroRotator);
            P->SetRelativeScale3D((bSinglePane?FVector(Height,Span,1):FVector(Width,Span,Height))/100.);
            const TCHAR* Finish=I>=8&&I<=11?TEXT("PilotJoint"):
                I==5||I==6||I==7||I==12?TEXT("PilotAlu"):TEXT("PilotEmail");
            P->SetMaterial(0,bGlass?(bSinglePane?Pane:MarketVisuals::Material(TEXT("Glass"))):ShelfMaterial(Finish));
            P->SetCastShadow(!bGlass);
        };
        Panel(0,.15,56.1,109,1.1,103.3,178,true);
        Panel(1,0,1.8,109,4.0,3.8,188);
        Panel(2,0,110.3,109,4.0,3.8,188);
        Panel(3,0,56.0,201.1,4.0,108.7,4.2);
        Panel(4,0,56.0,16.9,4.0,108.7,4.2);
        Panel(5,-7.3,100.5,107,2.1,2.8,34);
        Panel(6,-4.2,100.5,120,7.0,2.8,2.6);
        Panel(7,-4.2,100.5,94,7.0,2.8,2.6);
        Panel(8,-.38,4.19,109,1.72,1.72,179.1);
        Panel(9,-.38,108.2,109,1.72,1.72,179.1);
        Panel(10,-.38,56.1,198.7,1.72,104.1,1.44);
        Panel(11,-.38,56.1,19.3,1.72,104.1,1.44);
        Panel(12,-2.16,110.3,109,.38,.55,183.0);
    }
    PoseColdDoors();
    SetActorTickEnabled(false);
}
void AMarketFixture::PoseColdDoors()
{
    const float Smooth=DoorAlpha*DoorAlpha*(3.f-2.f*DoorAlpha);
    if(Kind==EMarketStation::Chiller)
    {
        for(int32 Module=0;Module<2;++Module)
            for(int32 Leaf=0;Leaf<2;++Leaf)
                ColdDoorParts[Module*13+Leaf]->SetRelativeRotation(FRotator(0.,180.+(Leaf?73.:-73.)*Smooth,0.));
        return;
    }
    ColdHinges[0]->SetRelativeRotation(FRotator(0,73.f*Smooth,0));
    ColdHinges[1]->SetRelativeRotation(FRotator(0,-73.f*Smooth,0));
}
void AMarketFixture::ToggleColdDoors()
{
    if(bFurniturePacked || (Kind!=EMarketStation::Chiller&&Kind!=EMarketStation::Freezer)) return;
    bPlayerDoor=!bPlayerDoor;
    SetActorTickEnabled(true);
}
void AMarketFixture::SetCustomerColdAccess(bool bOpen)
{
    if(bFurniturePacked || (Kind!=EMarketStation::Chiller && Kind!=EMarketStation::Freezer)) return;
    ColdLeases=FMath::Max(0,ColdLeases+(bOpen?1:-1));
    SetActorTickEnabled(true);
}
void AMarketFixture::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float TargetAlpha=bPlayerDoor||ColdLeases>0?1.f:0.f;
    DoorAlpha=FMath::FInterpConstantTo(DoorAlpha,TargetAlpha,DeltaSeconds,3.4f);
    PoseColdDoors();
    if(DoorAlpha==TargetAlpha) SetActorTickEnabled(false);
}
void AMarketFixture::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Assemble();
    if(Accepts(false)||Accepts(true))
    {
        const int32 Preview=GetWorld()&&!GetWorld()->IsGameWorld()?12:0;
        SetDeckStock({0,Preview,0,0},24);
    }
    else SetDeliveryCartons(0);
}
void AMarketFixture::ConfigureStation(int32 StationIndex)
{
    if (StationIndex<0 || StationIndex>static_cast<int32>(EMarketStation::ReserveRack)) return;
    Kind=static_cast<EMarketStation>(StationIndex);
    Assemble();
    if(Accepts(false)||Accepts(true))
    {
        const int32 Preview=GetWorld()&&!GetWorld()->IsGameWorld()?12:0;
        SetDeckStock({0,Preview,0,0},24);
    }
    else SetDeliveryCartons(0);
}
void AMarketFixture::Part(const FVector& Center,const FVector& Size,const TCHAR* Material,const TCHAR* Shape,const FRotator& Rotation)
{
    if (!Pieces.IsValidIndex(UsedPieces)) return;
    auto* P=Pieces[UsedPieces++].Get();
    P->SetStaticMesh(MarketVisuals::Shape(Shape));
    P->EmptyOverrideMaterials();
    P->SetRelativeLocation(Center);
    P->SetRelativeRotation(Rotation);
    P->SetRelativeScale3D(Size/100.0);
    if(FCString::Strncmp(Material,TEXT("Rayon"),5)==0) P->SetMaterial(0,ShelfMaterial(Material));
    else MarketVisuals::Paint(P,Material);
    P->SetVisibility(true);
}
void AMarketFixture::DisplayModule(const TCHAR* MeshName,const FTransform& Local)
{
    auto* Part=Pieces[UsedPieces++].Get();
    Part->EmptyOverrideMaterials();
    Part->SetStaticMesh(MarketOakDisplays::Mesh(MeshName));
    Part->SetRelativeTransform(Local);
    Part->SetVisibility(true);
}
void AMarketFixture::EnsureProductComponents()
{
    const int32 Needed=int32(Market::ProductCount)+2;
    Products.SetNum(Needed);
    for(int32 I=0;I<Needed;++I)
    {
        if(IsValid(Products[I]) && Products[I]->GetOwner()==this) continue;
        const FName Name(*FString::Printf(TEXT("Articles_%d"),I));
        auto* Component=FindObjectFast<UInstancedStaticMeshComponent>(this,Name);
        if(!Component)
        {
            Component=NewObject<UInstancedStaticMeshComponent>(this,Name,RF_Transient);
            Component->SetupAttachment(Scene);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->RegisterComponent();
        }
        Products[I]=Component;
    }
}
void AMarketFixture::ConfigureShelfOptics(int32 Type, Market::Product SKU, UStaticMesh* Reference)
{
    if (!Reference || !Compatible(SKU) || SKU == Market::Product::Cereals) return;
    const FString Prefix = Reference->GetName() + TEXT("_");
    UStaticMesh* Body = ReassortMesh(*(Prefix + TEXT("CorpsRayon")));
    if (!Body) return;
    const bool bPack = SKU == Market::Product::EauSourcePack6 || SKU == Market::Product::EauMineralePack6;
    const int32 Count = bPack ? LayersPerProduct : 1;
    UStaticMesh* Meshes[LayersPerProduct] = {};
    for (int32 Layer = 0; Layer < Count; ++Layer)
    {
        Meshes[Layer] = ReassortMesh(*(Prefix + LayerSuffixes[Layer]));
        if (!Meshes[Layer]) return;
    }
    ShelfReferenceMeshes[Type] = Reference;
    Products[Type]->SetStaticMesh(Body);
    Products[Type]->SetTranslucentSortPriority(0);
    for (int32 Layer = 0; Layer < Count; ++Layer)
    {
        auto& Component = OpticalLayers[Type * LayersPerProduct + Layer];
        if (!IsValid(Component))
        {
            const FName Name(*FString::Printf(TEXT("Optique_%d_%s"),Type,LayerSuffixes[Layer]));
            Component = NewObject<UInstancedStaticMeshComponent>(this, Name, RF_Transient);
            Component->SetupAttachment(Scene);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->RegisterComponent();
        }
        Component->SetStaticMesh(Meshes[Layer]);
        Component->SetMaterial(0, nullptr);
        Component->SetTranslucentSortPriority(LayerPriorities[Layer]);
        Component->SetHiddenInGame(bFurniturePacked);
    }
}

void AMarketFixture::RefreshShelfOptics()
{
    const bool bIncludeLayers = ShelfSecondaryRayTracing.GetValueOnGameThread() != 0;
    for (const auto& Layer : OpticalLayers)
        if (IsValid(Layer)) Layer->SetVisibleInRayTracing(bIncludeLayers);
    const bool bOpaque = OpaqueShelfLiquids.GetValueOnGameThread() != 0;
    for (const auto SKU : {Market::Product::Cola, Market::Product::Orange, Market::Product::ThePeche})
    {
        const int32 Index = ProductGroup(SKU) * LayersPerProduct;
        if (!OpticalLayers.IsValidIndex(Index)) continue;
        auto* Liquid = OpticalLayers[Index].Get();
        if (!IsValid(Liquid) || !Liquid->GetStaticMesh()) continue;
        UMaterialInterface* Override = nullptr;
        if (bOpaque)
        {
            const TCHAR* Variant = SKU == Market::Product::Cola ? TEXT("Cola") :
                SKU == Market::Product::Orange ? TEXT("Orange") : TEXT("ThePeche");
            const FString Name = FString(TEXT("M_ME_LiquideRayon_")) + Variant;
            const FString Path = FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"), *Name, *Name);
            Override = LoadObject<UMaterialInterface>(nullptr, *Path);
        }
        Liquid->SetMaterial(0, Override);
    }
}

void AMarketFixture::ClearShelfProduct(int32 Type)
{
    Products[Type]->ClearInstances();
    const int32 First = Type * LayersPerProduct;
    for (int32 i = First; i < First + LayersPerProduct && i < OpticalLayers.Num(); ++i)
        if (IsValid(OpticalLayers[i])) OpticalLayers[i]->ClearInstances();
}

AMarketCheckoutCounter* AMarketFixture::CheckoutCounter() const
{
    return Cast<AMarketCheckoutCounter>(RegisterAssembly->GetChildActor());
}

void AMarketFixture::Assemble()
{
    RegisterAssembly->SetChildActorClass(Kind==EMarketStation::Checkout?AMarketCheckoutCounter::StaticClass():nullptr);
    if(auto* Register=CheckoutCounter()) Register->BindFixture(this);
    Sign->SetVisibility(Kind!=EMarketStation::Checkout);
    if(StorageType().IsSet()) EnsureProductComponents();
    UsedPieces=0;
    RenderedStock=INDEX_NONE;
    RenderedDecks.Reset();
    RenderedSlots.Reset();
    ConfigureColdFront(Kind==EMarketStation::Chiller||Kind==EMarketStation::Freezer);
    ShelfCards->ClearInstances();
    for(const auto& Price:ShelfPrices) Price->SetVisibility(false);
    Sign->SetWorldSize(Accepts(false)||Accepts(true)?7.4f:17.f);
    for (const auto& P:Pieces) if (P) P->SetVisibility(false);
    FVector Extent(55,75,60),SignAt(-60,0,145);
    FText Label;
    switch (Kind)
    {
        case EMarketStation::Order:
        case EMarketStation::Upgrade:
        {
            const bool bOrder=Kind==EMarketStation::Order;
            const TCHAR* Accent=bOrder?TEXT("Green"):TEXT("Orange");
            Part({0,0,47},{76,142,88},TEXT("Wood"));
            Part({0,0,94},{88,150,6},TEXT("Black"));
            Part({-39,0,50},{4,142,82},Accent);
            Part({-44,0,13},{8,150,8},TEXT("Steel"));
            Part({4,0,106},{23,38,5},TEXT("Black"));
            Part({8,0,118},{7,12,24},TEXT("Steel"));
            Part({9,0,138},{9,62,38},TEXT("Black"));
            Part({3.8,0,138},{1.4,55,31},TEXT("Screen"));
            Part({-22,0,99},{23,47,3},TEXT("Black"));
            for(int32 I=0;I<6;++I) Part({-24,static_cast<double>(I*6-15),101},{13,4,1},TEXT("White"));
            Part({-23,42,99},{12,8,4},TEXT("Black"));
            Extent={44,75,78}; SignAt={-49,0,182};
            Label=bOrder?LOCTEXT("OrderSign", "COMMANDES"):LOCTEXT("UpgradeSign", "AGRANDIR");
            break;
        }
        case EMarketStation::Delivery:
            DisplayModule(TEXT("SM_NB_PalettePromo"),FTransform(FRotator(0.,90.,0.)));
            Extent={68,70,25}; SignAt={-72,0,92}; Label=LOCTEXT("DeliverySign", "LIVRAISONS");
            break;
        case EMarketStation::Shelf:
        case EMarketStation::Chiller:
        {
            const bool bFridge=Kind==EMarketStation::Chiller;
            const double Scale=MarketOakDisplays::DepthScale(bFridge);
            for(int32 Module=0;Module<2;++Module)
                DisplayModule(bFridge?TEXT("SM_NB_Frigo"):TEXT("SM_NB_Gondole"),
                    FTransform(FRotator(0.,180.,0.),FVector(MarketOakDisplays::OffsetX(bFridge),MarketOakDisplays::ModuleY(bFridge,Module),0.),FVector(Scale,1.,1.)));
            Sign->SetVisibility(false);
            BuildShelfLabels();
            Extent=MarketOakDisplays::InteractionExtent(bFridge);
            SignAt={-42.,0.,Extent.Z*2.};
            break;
        }
        case EMarketStation::Freezer:
        {
            Part({34.2,0,110},{2.5,229,199},TEXT("RayonRail"));
            for(int32 Side: {-1,1})
            {
                const double Edge=Side*117.0;
                Part({32,Edge,109},{6,5,217},TEXT("RayonMetalPeint"));
                Part({-33,Edge,107},{4.2,4.2,213},TEXT("RayonRail"));
                Part({-.5,Edge,3},{75,9,6},TEXT("RayonRail"));
                Part({-2.,Edge,102},{75.,2.8,201},TEXT("RayonMetalPeint"));
                Part({-2,Edge,16},{68,2,15},TEXT("RayonRail"));
                Part({-23,Side*113.0,114},{12,2.0,185},TEXT("PilotInterieur"));
                Part({-32,Side*111.3,119},{1.4,1.4,166},TEXT("Light"));
            }
            for(int32 Row=0;Row<ShelfRows;++Row)
            {
                const double Z=DeckFirst+DeckPitch*Row;
                Part({-2,0,Z},{74,229,2*DeckTop},TEXT("RayonRail"));
                Part({-39,0,Z-2.4},{2.1,229,7.3},TEXT("RayonRail"));
                Part({-40.1,0,Z+.9},{.8,229,.74},TEXT("RayonMetalPeint"));
                Part({-40.22,0,Z-5.62},{.76,228,.6},TEXT("PilotAlu"));
                Part({29,0,Z+1.6},{3.6,225,5.1},TEXT("RayonRail"));
                Part({-15,0,Z-2.5},{34,205,1.3},TEXT("PilotEmail"));
                Part({-37.1,0,Z-2.2},{.8,211,1.08},TEXT("PilotAlu"));
            }
            Part({-1,0,213},{77,242,3.9},TEXT("RayonMetalPeint"));
            Part({-40.3,0,222},{3.5,242,15.8},TEXT("RayonRail"));
            Part({-42.2,0,215.3},{.45,240,.72},TEXT("Light"));
            Part({-42.22,0,228.63},{.65,238,.64},TEXT("PilotAlu"));
            Part({-29,0,9.3},{20,229,7},TEXT("RayonRail"));
            Part({-36,0,9.6},{8.5,229,13},TEXT("Black"));
            for(int32 R=0;R<5;++R) Part({-40.45,0,5.2+R*2.15},{.75,214,1.05},TEXT("PilotAlu"));
            Part({-40.46,-18.0,9.5},{.76,.74,10.6},TEXT("PilotJoint"));
            Part({-40.46,18.0,9.5},{.76,.74,10.6},TEXT("PilotJoint"));
            Part({-31,0,209.6},{3,206,1.15},TEXT("Light"));
            Part({24,0,201},{12,222,10.5},TEXT("RayonMetalPeint"));
            BuildShelfLabels();
            Extent={41,121,110}; SignAt={-42.35,0,222}; Label=LOCTEXT("FreezerSign", "SURGELÉS");
            break;
        }
        case EMarketStation::ReserveRack:
            Extent={26.,108.,74.}; SignAt={0.,0.,148.}; break;
        case EMarketStation::Checkout:
            if(!RegisterAssembly->GetChildActorClass()) BuildCheckoutDisplay();
            Extent={42.5,110,44}; SignAt={0,0,139}; Label=LOCTEXT("CheckoutSign", "CAISSE");
            break;
    }
    Interaction->SetBoxExtent(Extent);
    Interaction->SetRelativeLocation(FVector(0,0,Extent.Z));
    const double TargetHalfHeight=(SignAt.Z+12.0)*.5;
    Target->SetBoxExtent(FVector(Extent.X+6,Extent.Y+2,TargetHalfHeight));
    Target->SetRelativeLocation(FVector(0,0,TargetHalfHeight));
    Sign->SetRelativeLocation(SignAt);
    Sign->SetText(Label);
    const TCHAR* Names[]={TEXT("SM_Bouteille"),TEXT("SM_Brique"),TEXT("SM_Conserve"),TEXT("SM_CartonLivraison")};
    const TCHAR* Shapes[]={TEXT("Cylinder"),TEXT("Cube"),TEXT("Cylinder"),TEXT("Cube")};
    const TCHAR* Colors[]={TEXT("Blue"),TEXT("Paper"),TEXT("Orange"),TEXT("Kraft")};
    ShelfReferenceMeshes.Init(nullptr, Products.Num());
    OpticalLayers.SetNum(Products.Num() * LayersPerProduct);
    for (auto& Layer : OpticalLayers)
        if (IsValid(Layer)) { Layer->ClearInstances(); Layer->SetStaticMesh(nullptr); }
    for(int32 I=0;I<Products.Num();++I)
    {
        Products[I]->ClearInstances();
        UStaticMesh* Model=nullptr;
        if(StorageType().IsSet())
        {
            if(I==0) Model=ReassortMesh(Market::Definition(Market::Product::Cola).Mesh);
            if(I==1) Model=ReassortMesh(Market::Definition(Market::Product::Cereals).Mesh);
            if(I>=4) Model=ReassortMesh(Market::Definition(Market::Catalog[I-2]).Mesh);
        }
        if(!Model && I<4) Model=MarketVisuals::Model(Names[I]);
        Products[I]->SetStaticMesh(Model?Model:MarketVisuals::Shape(I<4?Shapes[I]:TEXT("Cylinder")));
        Products[I]->SetMaterial(0,Model?nullptr:MarketVisuals::Material(I<4?Colors[I]:TEXT("Blue")));
        if (StorageType().IsSet() && (I == 0 || I >= 4))
            ConfigureShelfOptics(I, I == 0 ? Market::Product::Cola : Market::Catalog[I-2], Model);
    }
    RefreshShelfOptics();
}
void AMarketFixture::SetLabel(const FString& Label) { Sign->SetText(FText::FromString(Label)); }
void AMarketFixture::AddProduct(int32 Type,const FVector& Center,float Height,const FRotator& Rotation)
{
    if(!Products.IsValidIndex(Type) || !IsValid(Products[Type])) return;
    auto* P=Products[Type].Get();
    auto* Reference = ShelfReferenceMeshes.IsValidIndex(Type) ? ShelfReferenceMeshes[Type].Get() : nullptr;
    auto* Mesh = Reference ? Reference : P->GetStaticMesh().Get();
    if (!Mesh) return;
    const FTransform Pose = MarketVisuals::Fit(Mesh, Center, Height, Rotation);
    P->AddInstance(Pose, false);
    if (!Reference) return;
    for (int32 Layer = 0; Layer < LayersPerProduct; ++Layer)
    {
        auto* Part = OpticalLayers[Type * LayersPerProduct + Layer].Get();
        if (IsValid(Part) && Part->GetStaticMesh()) Part->AddInstance(Pose, false);
    }
}
void AMarketFixture::BuildShelfLabels()
{
    ShelfCards->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
    ShelfCards->SetMaterial(0,MarketVisuals::Material(TEXT("Paper")));
    for(int32 I=0;I<ShelfPrices.Num();++I)
    {
        const int32 Row=I/ShelfFacings;
        const FVector Tag=MarketOakDisplays::PricePosition(Kind,Row,I%ShelfFacings);
        ShelfCards->AddInstance(PriceCardTransform(Tag),false);
        ShelfPrices[I]->SetRelativeLocation(Tag);
        ShelfPrices[I]->SetVisibility(true);
    }
    UpdateShelfLabels();
}
void AMarketFixture::UpdateShelfLabels()
{
    const FText Name=Accepts(true)?LOCTEXT("ColaCard", "COLA 50 cl"):LOCTEXT("CerealsCard", "CÉRÉALES");
    const FText Card=ShelfCardText(Name,SalePriceCents);
    for (const auto& Price:ShelfPrices) SetPriceCardText(*Price,Card);
}
void AMarketFixture::SetUnitSalePrice(int64 PriceCents)
{
    if(PriceCents==SalePriceCents) return;
    SalePriceCents=PriceCents;
    if(Accepts(false)||Accepts(true)) UpdateShelfLabels();
}
namespace
{
constexpr int32 LegacyDeckOrder[]={1,2,0,3};
}

TOptional<Market::Storage> AMarketFixture::StorageType() const
{
    if(Kind==EMarketStation::Shelf) return Market::Storage::Shelf;
    if(Kind==EMarketStation::Chiller) return Market::Storage::Fridge;
    if(Kind==EMarketStation::Freezer) return Market::Storage::Freezer;
    return {};
}
bool AMarketFixture::Compatible(Market::Product SKU) const
{
    const auto Storage=StorageType();
    return Storage.IsSet() && Market::ValidProduct(SKU) && *Storage==Market::Definition(SKU).StorageType;
}
int32 AMarketFixture::ShelfSlotAt(const FVector& WorldPoint) const
{
    const int32 Deck=DeckAt(WorldPoint);
    if(Deck==INDEX_NONE) return INDEX_NONE;
    const auto Local=GetActorTransform().InverseTransformPosition(WorldPoint);
    const double OuterEdge=FMath::Abs(MarketOakDisplays::Facing(Kind,3))+23.;
    if(FMath::Abs(Local.Y)>OuterEdge || Local.Z<MarketOakDisplays::Level(Kind,0)-7.65 ||
        Local.Z>MarketOakDisplays::Level(Kind,ShelfRows-1)+40.35) return INDEX_NONE;
    int32 Best=0;
    for(int32 I=1;I<Market::Lanes;++I)
        if(FMath::Abs(Local.Y-MarketOakDisplays::Facing(Kind,I))<FMath::Abs(Local.Y-MarketOakDisplays::Facing(Kind,Best))) Best=I;
    return Deck*Market::Lanes+Best;
}
int32 AMarketFixture::PriceTagAt(const FVector& WorldPoint) const
{
    if(bFurniturePacked || !StorageType().IsSet()) return INDEX_NONE;
    const auto P=GetActorTransform().InverseTransformPosition(WorldPoint);
    if(P.X>-30.) return INDEX_NONE;
    for(int32 I=0;I<ShelfPrices.Num();++I)
        if(ShelfPrices[I]->IsVisible())
        {
            const auto Tag=ShelfPrices[I]->GetRelativeLocation();
            if(FMath::Abs(P.Y-Tag.Y)<=PriceCardWidth*.5+.75 && FMath::Abs(P.Z-Tag.Z)<=PriceCardHeight*.5+.75) return I;
        }
    return INDEX_NONE;
}
int32 AMarketFixture::PriceTagOnRay(const FVector& Start,const FVector& Direction) const
{
    const FTransform T=GetActorTransform();
    const FVector Origin=T.InverseTransformPosition(Start), Ray=T.InverseTransformVector(Direction);
    const double FaceX=MarketOakDisplays::PricePosition(Kind,0,0).X;
    if(Origin.X>=FaceX || Ray.X<=KINDA_SMALL_NUMBER) return INDEX_NONE;
    const double Distance=(FaceX-Origin.X)/Ray.X;
    return PriceTagAt(T.TransformPosition(Origin+Ray*Distance));
}
FVector AMarketFixture::MonitorCenter() const
{
    return GetActorTransform().TransformPosition(FVector(3.1,0.,138.));
}
bool AMarketFixture::HitsMonitor(const FVector& Eye,const FVector& Direction,float Range) const
{
    if(Kind!=EMarketStation::Order) return false;
    const auto& T=GetActorTransform();
    const FVector Origin=T.InverseTransformPosition(Eye);
    const FVector Ray=T.InverseTransformVector(Direction);
    if(Ray.X<=UE_SMALL_NUMBER || Origin.X>=3.1) return false;
    const double Distance=(3.1-Origin.X)/Ray.X;
    const FVector Hit=Origin+Ray*Distance;
    return Distance<=Range && FMath::Abs(Hit.Y)<=27.5 && FMath::Abs(Hit.Z-138.)<=15.5;
}
void AMarketFixture::HighlightSlot(int32 Slot)
{
    if(bFurniturePacked || Slot<0 || Slot>=Market::SlotsPerFixture || !StorageType().IsSet()) { SlotHighlight->SetVisibility(false); return; }
    if(!SlotHighlight->GetStaticMesh())
    {
        SlotHighlight->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
        MarketVisuals::Paint(SlotHighlight,TEXT("Green"));
    }
    const int32 Row=Slot/Market::Lanes, Lane=Slot%Market::Lanes;
    const FVector Price=MarketOakDisplays::PricePosition(Kind,Row,Lane);
    SlotHighlight->SetRelativeLocation(FVector(Price.X,Price.Y,MarketOakDisplays::Level(Kind,Row)-.5));
    SlotHighlight->SetRelativeScale3D(FVector(.008,.44,.009));
    SlotHighlight->SetVisibility(true);
}
namespace
{
constexpr double SlotWidth=46.,SlotDepth=66.,SlotHeight=40.;
struct FSlotGrid
{
    uint64 Frame=MAX_uint64;
    FVector Pitch=FVector::ZeroVector;
    FIntVector Cells=FIntVector::ZeroValue;
};
const FSlotGrid& ShelfGrid(Market::Product SKU)
{
    static FSlotGrid Grids[Market::ProductCount];
    auto& Grid=Grids[Market::Index(SKU)];
    if(Grid.Frame==GFrameCounter) return Grid;
    const auto Data=Market::Definition(SKU);
    FVector Fit=Data.FallbackDimensions;
    if(const auto* Mesh=ReassortMesh(Data.Mesh))
    {
        const auto D=Mesh->GetBounds().BoxExtent*2.;
        if(D.Z>0.) Fit=FVector(D.Y,D.X,D.Z)*(Data.DisplayHeight/D.Z);
    }
    Grid.Pitch=FVector(FMath::Max(1.,Fit.X+.8),FMath::Max(1.,Fit.Y+.8),FMath::Max(1.,Fit.Z+.5));
    Grid.Cells=FIntVector(FMath::FloorToInt(SlotWidth/Grid.Pitch.Y),FMath::FloorToInt(SlotHeight/Grid.Pitch.Z),
        FMath::FloorToInt(SlotDepth/Grid.Pitch.X));
    Grid.Frame=GFrameCounter;
    return Grid;
}
}
FIntVector AMarketFixture::GridCapacity(Market::Product SKU)
{
    if(!Market::ValidProduct(SKU)) return FIntVector(0,0,0);
    return ShelfGrid(SKU).Cells;
}
int32 AMarketFixture::SlotCapacity(Market::Product SKU)
{
    const auto G=GridCapacity(SKU);
    return G.X*G.Y*G.Z;
}
FVector AMarketFixture::SlotItemTarget(int32 Slot,int32 Item,Market::Product SKU) const
{
    if(!Market::ValidProduct(SKU) || Slot<0 || Slot>=Market::SlotsPerFixture || Item<0) return GetActorLocation();
    const auto& Layout=ShelfGrid(SKU);
    const auto& Grid=Layout.Cells;
    if(Item>=Grid.X*Grid.Y*Grid.Z) return GetActorLocation();
    const auto& P=Layout.Pitch;
    const int32 Across=Item%Grid.X;
    const int32 Deep=Grid.Z-1-(Item/Grid.X)%Grid.Z;
    const int32 High=Item/(Grid.X*Grid.Z);
    return GetActorTransform().TransformPosition(FVector(-38.+P.X*(Deep+.5),
        MarketOakDisplays::Facing(Kind,Slot%Market::Lanes)+P.Y*(Across-(Grid.X-1)*.5),
        MarketOakDisplays::Level(Kind,Slot/Market::Lanes)+Market::Definition(SKU).DisplayHeight*.5+P.Z*High));
}
void AMarketFixture::DisplaySlots(const TArray<Market::ShelfSlot>& Visible,const Market::Ledger& Ledger)
{
    if(!StorageType().IsSet() || Visible.Num()!=Market::SlotsPerFixture) return;
    Market::BasketContents Prices{};
    for(const auto SKU:Market::Catalog) Prices[Market::Index(SKU)]=Ledger.Price(SKU);
    const bool bStockChanged=Visible!=RenderedSlots;
    if(!bStockChanged && Prices==RenderedPrices) return;
    RenderedSlots=Visible;
    RenderedPrices=Prices;
    if(bStockChanged)
    {
        ShelfCards->ClearInstances();
        for(int32 I = 0; I < Products.Num(); ++I) ClearShelfProduct(I);
    }
    RenderedDecks.Reset();
    for(int32 I=0;I<Visible.Num();++I)
    {
        const auto& Slot=Visible[I];
        auto* Tag=ShelfPrices[I].Get();
        Tag->SetVisibility(Slot.Assigned());
        if(!Slot.Assigned()) continue;
        const auto SKU=static_cast<Market::Product>(Slot.AssignedProductID);
        if(!Compatible(SKU)) {Tag->SetVisibility(false); continue;}
        const int64 Cents=Ledger.Price(SKU);
        const auto Data=Market::Definition(SKU);
        Tag->SetTextRenderColor(Slot.Count==0 ? FColor(151,38,28) : FColor(37,34,29));
        const FText CardName=SKU==Market::Product::EauSourcePack6?LOCTEXT("SourcePackCard", "EAU SOURCE x6"):
            SKU==Market::Product::EauMineralePack6?LOCTEXT("MineralPackCard", "MINÉRALE x6"):FText::FromString(Data.Name);
        SetPriceCardText(*Tag,ShelfCardText(CardName,Cents));
        if(!bStockChanged) continue;
        ShelfCards->AddInstance(PriceCardTransform(Tag->GetRelativeLocation()),false);
        for(int32 J=0;J<Slot.Count;++J)
            AddProduct(ProductGroup(SKU),GetActorTransform().InverseTransformPosition(SlotItemTarget(I,J,SKU)),
                static_cast<float>(Data.DisplayHeight),ShelfFacing);
    }
}

bool AMarketFixture::Accepts(bool bCola) const
{
    return Kind==(bCola?EMarketStation::Chiller:EMarketStation::Shelf);
}
int32 AMarketFixture::DeckAt(const FVector& WorldPoint) const
{
    if(bFurniturePacked || !StorageType().IsSet()) return INDEX_NONE;
    const double Height=GetActorTransform().InverseTransformPosition(WorldPoint).Z;
    const double First=MarketOakDisplays::Level(Kind,0);
    return FMath::Clamp(FMath::RoundToInt((Height-First-12.)/(MarketOakDisplays::Level(Kind,1)-First)),0,ShelfRows-1);
}
FVector AMarketFixture::PlacementTarget(int32 Deck,int32 Slot) const
{
    return GetActorTransform().TransformPosition(ShelfCenter(Kind,Accepts(true),Deck,Slot));
}
FVector AMarketFixture::StockPlacementTarget(bool bCola,int32 SameSkuIndex) const
{
    const int32 Index=FMath::Clamp(SameSkuIndex,0,MaxShelfStock-1);
    return GetActorTransform().TransformPosition(ShelfCenter(Kind,bCola,LegacyDeckOrder[Index/SlotsPerDeck],Index%SlotsPerDeck));
}
FRotator AMarketFixture::StockPlacementRotation() const
{
    return GetActorTransform().TransformRotation(ShelfFacing.Quaternion()).Rotator();
}
FVector AMarketFixture::DeliveryCartonOffset(int32 Index)
{
    check(Index>=0 && Index<int32(Market::DeliveryLimit));
    return FVector(Index%4<2?-25.:25.,Index%2==0?-23.:23.,14.4+(Index/4)*37.6);
}

void AMarketFixture::SetDeliveryCartons(int32 Count)
{
    if(Kind!=EMarketStation::Delivery) return;
    Count=FMath::Clamp(Count,0,int32(Market::DeliveryLimit));
    if(Count==RenderedStock) return;
    RenderedStock=Count;
    auto* Cartons=Products[3].Get();
    Cartons->ClearInstances();
    auto* Model=MarketCartonVisuals::ClosedAsset();
    if(Model)
    {
        Cartons->SetStaticMesh(Model);
        Cartons->SetMaterial(0,nullptr);
    }
    for(int32 I=0;I<Count;++I)
    {
        const auto At=DeliveryCartonOffset(I);
        if(Model)
            Cartons->AddInstance(FTransform(FRotator::ZeroRotator,At,MarketCartonVisuals::ClosedScale(*Model)),false);
        else AddProduct(3,At+FVector(0,0,17),34.f);
    }
    const double Half=FMath::Max(52.,(14.5+FMath::DivideAndRoundUp(Count,4)*37.6)*.5);
    Target->SetBoxExtent(FVector(74,72,Half));
    Target->SetRelativeLocation(FVector(0,0,Half));
}

void AMarketFixture::SetProductStock(int32 Cereales,int32 Cola,int32 GlobalCapacity)
{
    if(!Accepts(false)&&!Accepts(true)) return;
    TArray<int32> Counts;
    Counts.Init(0,ShelfRows);
    int32 Remaining=FMath::Clamp(Accepts(true)?Cola:Cereales,0,MaxShelfStock);
    for(const int32 Deck:LegacyDeckOrder)
    {
        Counts[Deck]=FMath::Min(Remaining,SlotsPerDeck);
        Remaining-=Counts[Deck];
    }
    SetDeckStock(Counts,GlobalCapacity);
}
void AMarketFixture::SetDeckStock(const TArray<int32>& Counts,int32 GlobalCapacity)
{
    if(!Accepts(false)&&!Accepts(true)) return;
    int32 Budget=FMath::Clamp(GlobalCapacity,0,MaxShelfStock);
    TArray<int32> Visible;
    Visible.Reserve(ShelfRows);
    for(int32 Deck=0;Deck<ShelfRows;++Deck)
    {
        const int32 Count=Counts.IsValidIndex(Deck)?FMath::Clamp(Counts[Deck],0,FMath::Min(Budget,SlotsPerDeck)):0;
        Visible.Add(Count);
        Budget-=Count;
    }
    if(Visible==RenderedDecks) return;
    RenderedSlots.Reset();
    RenderedDecks=MoveTemp(Visible);
    const bool bCola=Accepts(true);
    const int32 Type=bCola?0:1;
    ClearShelfProduct(Type);
    for(int32 Deck=0;Deck<ShelfRows;++Deck)
        for(int32 Slot=0;Slot<RenderedDecks[Deck];++Slot)
            AddProduct(Type,ShelfCenter(Kind,bCola,Deck,Slot),bCola?ColaHeight:CerealHeight,ShelfFacing);
}

#undef LOCTEXT_NAMESPACE
