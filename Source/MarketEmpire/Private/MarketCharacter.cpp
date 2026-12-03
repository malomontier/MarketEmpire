#include "MarketCharacter.h"
#include "MarketGameMode.h"
#include "MarketFixture.h"
#include "MarketReserveRack.h"
#include "MarketCartonLabel.h"
#include "MarketHUD.h"
#include "MarketVisuals.h"
#include "MarketDroppedCarton.h"
#include "MarketCartonVisuals.h"
#include "MarketPricePanel.h"
#include "MarketTerminal.h"
#include "Camera/CameraActor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/GameViewportClient.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"

namespace
{
bool LegacyReassortInput()
{
#if WITH_EDITOR
    return FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) && !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA"));
#else
    return false;
#endif
}
constexpr int32 MaxPresentedArticles=24;
constexpr float CartonOpenSeconds=1.125f;
constexpr float ArticleFlightSeconds=.15f;
constexpr float TerminalBlendSeconds=.30f;
}
AMarketCharacter::AMarketCharacter()
{
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->InitCapsuleSize(34.f,88.f);
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    Camera->SetupAttachment(GetCapsuleComponent());
    Camera->SetRelativeLocation(FVector(0,0,66));
    Camera->bUsePawnControlRotation=true;
    Camera->FieldOfView=90.f;
    HeldFurnitureVisual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ColisMobilierTenu"));
    HeldFurnitureVisual->SetupAttachment(Camera);
    HeldFurnitureVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldFurnitureVisual->SetCastShadow(false);
    HeldFurnitureVisual->SetVisibility(false);
    HeldFurnitureLabel=CreateDefaultSubobject<UTextRenderComponent>(TEXT("NomColisMobilier"));
    HeldFurnitureLabel->SetupAttachment(Camera);
    HeldFurnitureLabel->SetRelativeLocation(FVector(40.,22.,-25.));
    HeldFurnitureLabel->SetRelativeRotation(FRotator(0.,168.,0.));
    HeldFurnitureLabel->SetHorizontalAlignment(EHTA_Center);
    HeldFurnitureLabel->SetVerticalAlignment(EVRTA_TextCenter);
    HeldFurnitureLabel->SetWorldSize(2.2f);
    HeldFurnitureLabel->SetTextRenderColor(FColor(37,28,21));
    HeldFurnitureLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeldFurnitureLabel->SetVisibility(false);
    CarryRoot=CreateDefaultSubobject<USceneComponent>(TEXT("CarryRoot"));
    CarryRoot->SetupAttachment(Camera);
    auto ConfigureVisual=[](UStaticMeshComponent* Part,USceneComponent* Parent)
    {
        Part->SetupAttachment(Parent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetVisibility(false);
        Part->SetGenerateOverlapEvents(false);
    };
    CarryMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarryMesh"));
    ConfigureVisual(CarryMesh,CarryRoot);
    for(int32 I=0;I<UE_ARRAY_COUNT(MarketCartonVisuals::FlapMeshes);++I)
    {
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("CarryRabat_%d"),I));
        ConfigureVisual(Part,CarryRoot);
        CarryFlaps.Add(Part);
    }
    for(int32 I=0;I<MaxPresentedArticles;++I)
    {
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("CarryArticle_%02d"),I));
        ConfigureVisual(Part,CarryRoot);
        CarryItems.Add(Part);
    }
    FlightMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RestockArticle"));
    ConfigureVisual(FlightMesh,GetRootComponent());
    bUseControllerRotationYaw=true;
    GetCharacterMovement()->bOrientRotationToMovement=false;
    GetCharacterMovement()->MaxWalkSpeed=400.f;
}
void AMarketCharacter::BeginPlay()
{
    Super::BeginPlay();
    PrepareCartonVisuals();
}

void AMarketCharacter::PrepareCartonVisuals()
{

    MarketCartonVisuals::Initialize(*CarryMesh,CarryFlaps);
    StockMeshes.Reset();
    for(const auto SKU:Market::Catalog)
    {
        auto* ArticleMesh=MarketCartonVisuals::Asset(Market::Definition(SKU).Mesh);
        if(!ArticleMesh) ArticleMesh=MarketVisuals::Model(SKU==Market::Product::Cereals?TEXT("SM_Brique"):TEXT("SM_Bouteille"));
        StockMeshes.Add(ArticleMesh);
    }
}

UStaticMesh* AMarketCharacter::ProductMesh(Market::Product SKU) const
{
    return StockMeshes.IsValidIndex(int32(SKU))?StockMeshes[int32(SKU)].Get():nullptr;
}

void AMarketCharacter::PresentCarton(int32 Count, Market::Product SKU,bool bHasCarton)
{
    const float Pose=LidAlpha*LidAlpha*(3.f-2.f*LidAlpha);
    const FQuat Facing=FRotator(0,83,0).Quaternion();
    const FQuat Tilt(FVector::XAxisVector,FMath::DegreesToRadians(-43.f*Pose));
    const FVector Position=FMath::Lerp(FVector(77,17,-44),FVector(87,19,-27),Pose);
    const double CarryScale=FMath::Lerp(.72,.65,static_cast<double>(Pose));
    CarryRoot->SetRelativeTransform(FTransform(Facing*Tilt,Position,FVector(CarryScale)));
    CarryMesh->SetVisibility(bHasCarton);
    MarketCartonVisuals::SetLid(*CarryMesh,CarryFlaps,LidAlpha,bHasCarton);
    const bool bStockChanged=Count!=PresentedCount || SKU!=PresentedProduct;
    if(bStockChanged) MarketCartonLabel::Update(*this,CarryRoot,SKU,Count);
    const bool bFlying=FlightElapsed>=0.f && PlacementIndex!=INDEX_NONE && FlightMesh->IsVisible();
    for(int32 I=0;I<CarryItems.Num();++I)
    {
        auto* Part=CarryItems[I].Get();
        if(bStockChanged && I<Count)
        {
            UStaticMesh* Product=ProductMesh(SKU);
            Part->SetStaticMesh(Product);
            if(Product)
            {
                const FBoxSphereBounds Bounds=Product->GetBounds();
                const double Height=Bounds.BoxExtent.Z*2.0;
                const double Scale=(I>=12 || Count>12) ? .56 : .92;
                const FVector Base=Market::IsSixPack(SKU)?FVector(0,0,1.):FVector(-11.0+11.0*(I%3),-10.8+7.2*((I/3)%4),1.0+(I>=12?14.0:0.0));
                const float Yaw=SKU==Market::Product::Cereals?0.f:-7.f;
                const FRotator Rotation(0,Yaw,0);
                Part->SetRelativeTransform(FTransform(Rotation,Base-Rotation.RotateVector((Bounds.Origin-FVector(0,0,Height*.5))*Scale),FVector(Scale)));
            }
        }
        Part->SetVisibility(I<Count && Part->GetStaticMesh()!=nullptr && LidAlpha>.33f && !(bFlying && I==Count-1));
    }
    PresentedCount=Count;
    PresentedProduct=SKU;
}

void AMarketCharacter::ClearPlacement()
{
    bFillToggle=false;
    PlacementShelf.Reset();
    PlacementSlot=INDEX_NONE;
    PlacementIndex=INDEX_NONE;
    FlightElapsed=-1.f;
    FlightMesh->SetVisibility(false);
}

void AMarketCharacter::UpdateRestock(AMarketGameMode& GM,float DeltaSeconds)
{
    if(PlacementIndex==INDEX_NONE) return;
    auto* Shelf=PlacementShelf.Get();
    if(!Shelf || FocusedFixture()!=Shelf || FocusedPriceTag()!=INDEX_NONE || FocusedShelfSlot()!=PlacementSlot || GM.RestockSlot(*Shelf,PlacementSlot)==INDEX_NONE)
    {
        ClearPlacement();
        return;
    }
    const Market::Product SKU=GM.Economy().Get().CarriedProduct;
    const int32 Available=GM.RestockSlot(*Shelf,PlacementSlot);
    const int32 Count=static_cast<int32>(GM.Economy().Get().Carried);
    if(Available!=PlacementIndex)
    {
        PlacementIndex=Available;
        FlightElapsed=-1.f;
        FlightMesh->SetVisibility(false);
    }
    if(LidAlpha<1.f) return;
    const float TargetHeight=static_cast<float>(Market::Definition(SKU).DisplayHeight);
    if(FlightElapsed<0.f)
    {
        UStaticMesh* Product=ProductMesh(SKU);
        FlightMesh->SetStaticMesh(Product);
        if(CarryItems.IsValidIndex(Count-1)) FlightStart=CarryItems[Count-1]->GetComponentTransform();
        else FlightStart=CarryRoot->GetComponentTransform();
        FlightMesh->SetVisibility(Product!=nullptr);
        FlightElapsed=0.f;
    }
    FlightElapsed=FMath::Min(FlightElapsed+DeltaSeconds,ArticleFlightSeconds);
    const float T=FlightElapsed/ArticleFlightSeconds;
    const float Ease=T*T*(3.f-2.f*T);
    const FTransform Target=MarketVisuals::Fit(FlightMesh->GetStaticMesh(),Shelf->SlotItemTarget(PlacementSlot,PlacementIndex,SKU),TargetHeight,Shelf->StockPlacementRotation());
    const FVector Approach=Target.GetLocation()-Shelf->GetActorForwardVector()*55.f;
    constexpr float SlideStart=.68f;
    const float AirTime=FMath::Min(1.f,T/SlideStart);
    const float SlideTime=FMath::Clamp((T-SlideStart)/(1.f-SlideStart),0.f,1.f);
    const FVector Position=T<SlideStart
        ? FMath::Lerp(FlightStart.GetLocation(),Approach,AirTime)+FVector(0,0,24.f*4.f*AirTime*(1.f-AirTime))
        : FMath::Lerp(Approach,Target.GetLocation(),SlideTime);
    FlightMesh->SetWorldTransform(FTransform(FQuat::Slerp(FlightStart.GetRotation(),Target.GetRotation(),Ease),Position,FMath::Lerp(FlightStart.GetScale3D(),Target.GetScale3D(),Ease)));
    if(T<1.f) return;

    FlightMesh->SetVisibility(false);
    if(!GM.RestockAt(*Shelf,PlacementSlot,PlacementIndex)) { ClearPlacement(); return; }
    if(!bFillHeld && !bFillToggle) { ClearPlacement(); return; }
    PlacementIndex=GM.RestockSlot(*Shelf,PlacementSlot);
    if(PlacementIndex==INDEX_NONE) ClearPlacement();
    else FlightElapsed=-1.f;
}

void AMarketCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(IsMovingFurniture()) UpdateFurniturePlacement();
    if(TerminalPanel && TerminalBlendElapsed<TerminalBlendSeconds)
    {
        TerminalBlendElapsed=FMath::Min(TerminalBlendSeconds,TerminalBlendElapsed+DeltaSeconds);
        TerminalPanel->SetRenderOpacity(FMath::SmoothStep(.08f,TerminalBlendSeconds,TerminalBlendElapsed));
    }
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    const int32 Count=(GM && GM->IsStore())?static_cast<int32>(GM->Economy().Get().Carried):0;
    const bool bHasCarton=GM && GM->IsStore() && GM->Economy().HasCartonInHands();
    if(!bHasCarton)
    {
        bCartonOpen=false;
        LidAlpha=0.f;
        if(PlacementIndex!=INDEX_NONE) ClearPlacement();
    }
    else LidAlpha=FMath::Clamp(LidAlpha+(bCartonOpen?1.f:-1.f)*DeltaSeconds/CartonOpenSeconds,0.f,1.f);
    PresentCarton(Count,GM?GM->Economy().Get().CarriedProduct:Market::Product::Cereals,bHasCarton);
    if(CheckoutInput && !ActiveCounter()) CloseCheckout();
    auto* Focus=(PricePanel || TerminalPanel || CheckoutInput || IsMovingFurniture() || HeldFurniture.IsValid())?nullptr:FocusedFixture();
    if(Highlighted.Get()!=Focus && Highlighted.IsValid()) Highlighted->HighlightSlot(INDEX_NONE);
    Highlighted=Focus;
    if(Focus) Focus->HighlightSlot(FocusedShelfSlot());
    if(GM && PlacementIndex!=INDEX_NONE)
    {
        UpdateRestock(*GM,DeltaSeconds);
        PresentCarton(static_cast<int32>(GM->Economy().Get().Carried),GM->Economy().Get().CarriedProduct,GM->Economy().HasCartonInHands());
    }
}
void AMarketCharacter::BuildInput()
{
    if (Mapping) return;
    Mapping=NewObject<UInputMappingContext>(this);
    for (int32 I=0;I<25;++I)
    {
        auto* A=NewObject<UInputAction>(this);
        A->ValueType=I<4 ? EInputActionValueType::Axis1D : EInputActionValueType::Boolean;
        Actions.Add(A);
    }
    auto Bind=[&](int32 Index,FKey Key,bool bNegate=false) {
        auto& M=Mapping->MapKey(Actions[Index],Key);
        if (bNegate) M.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
    };
    Bind(0,EKeys::W); Bind(0,EKeys::Z); Bind(0,EKeys::S,true);
    Bind(1,EKeys::D); Bind(1,EKeys::A,true); Bind(1,EKeys::Q,true);
    Bind(2,EKeys::MouseX); Bind(3,EKeys::MouseY,true);
    Bind(4,EKeys::E); Bind(18,EKeys::LeftMouseButton); Bind(19,EKeys::C); Bind(20,EKeys::RightMouseButton);
    Bind(21,EKeys::T);
    Bind(22,EKeys::MouseScrollUp); Bind(23,EKeys::MouseScrollDown); Bind(24,EKeys::X);
    Bind(5,EKeys::Enter); Bind(6,EKeys::N); Bind(7,EKeys::Escape); Bind(7,EKeys::M); Bind(8,EKeys::O); Bind(9,EKeys::F10);
#if UE_BUILD_DEBUG || UE_BUILD_DEVELOPMENT
    Bind(10,EKeys::F1);
#endif
    Bind(11,EKeys::F5); Bind(12,EKeys::G); Bind(13,EKeys::R); Bind(14,EKeys::F); Bind(15,EKeys::Up); Bind(16,EKeys::Down); Bind(17,EKeys::Delete);
}
void AMarketCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    BuildInput();
    if (auto* E=Cast<UEnhancedInputComponent>(Input))
    {
        E->BindAction(Actions[0],ETriggerEvent::Triggered,this,&AMarketCharacter::Forward);
        E->BindAction(Actions[1],ETriggerEvent::Triggered,this,&AMarketCharacter::Right);
        E->BindAction(Actions[2],ETriggerEvent::Triggered,this,&AMarketCharacter::Yaw);
        E->BindAction(Actions[3],ETriggerEvent::Triggered,this,&AMarketCharacter::Pitch);
        E->BindAction(Actions[4],ETriggerEvent::Started,this,&AMarketCharacter::Interact);
        E->BindAction(Actions[5],ETriggerEvent::Started,this,&AMarketCharacter::Continue);
        E->BindAction(Actions[6],ETriggerEvent::Started,this,&AMarketCharacter::NewGame);
        E->BindAction(Actions[7],ETriggerEvent::Started,this,&AMarketCharacter::Menu);
        E->BindAction(Actions[8],ETriggerEvent::Started,this,&AMarketCharacter::ToggleStore);
        E->BindAction(Actions[9],ETriggerEvent::Started,this,&AMarketCharacter::QuitGame);
        E->BindAction(Actions[10],ETriggerEvent::Started,this,&AMarketCharacter::ToggleDebug);
        E->BindAction(Actions[11],ETriggerEvent::Started,this,&AMarketCharacter::SaveAgain);
        E->BindAction(Actions[12],ETriggerEvent::Started,this,&AMarketCharacter::DropCarton);
        E->BindAction(Actions[13],ETriggerEvent::Started,this,&AMarketCharacter::ChooseOrderProduct);
        E->BindAction(Actions[14],ETriggerEvent::Started,this,&AMarketCharacter::ToggleColdDoors);
        E->BindAction(Actions[15],ETriggerEvent::Started,this,&AMarketCharacter::RaisePrice);
        E->BindAction(Actions[16],ETriggerEvent::Started,this,&AMarketCharacter::LowerPrice);
        E->BindAction(Actions[17],ETriggerEvent::Started,this,&AMarketCharacter::RemoveLabel);
        E->BindAction(Actions[18],ETriggerEvent::Started,this,&AMarketCharacter::MouseInteract);
        E->BindAction(Actions[18],ETriggerEvent::Completed,this,&AMarketCharacter::MouseReleased);
        E->BindAction(Actions[18],ETriggerEvent::Canceled,this,&AMarketCharacter::MouseReleased);
        E->BindAction(Actions[19],ETriggerEvent::Started,this,&AMarketCharacter::ToggleCarton);
        E->BindAction(Actions[20],ETriggerEvent::Started,this,&AMarketCharacter::Withdraw);
        E->BindAction(Actions[21],ETriggerEvent::Started,this,&AMarketCharacter::MoveFurniture);
        E->BindAction(Actions[22],ETriggerEvent::Started,this,&AMarketCharacter::RotateFurnitureClockwise);
        E->BindAction(Actions[23],ETriggerEvent::Started,this,&AMarketCharacter::RotateFurnitureCounterclockwise);
        E->BindAction(Actions[24],ETriggerEvent::Started,this,&AMarketCharacter::SellHeldFurniture);
    }
}
void AMarketCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();
    BuildInput();
    if (auto* PC=Cast<APlayerController>(GetController()))
    {
        if (auto* LP=PC->GetLocalPlayer())
        {
            if (auto* S=LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                S->RemoveMappingContext(Mapping);
                S->AddMappingContext(Mapping,0);
                InputSubsystem=S;
            }
        }
        const auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
        if(GM&&GM->IsMenu())
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(Mode);
            PC->bShowMouseCursor=true;
        }
        else { PC->SetInputMode(FInputModeGameOnly()); PC->bShowMouseCursor=false; }
    }
}
void AMarketCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    CancelFurniturePlacement();
    ReleaseHeldFurniture();
    CloseTerminal(); ClosePricePanel();
    CloseCheckout();
    if (InputSubsystem.IsValid() && Mapping) InputSubsystem->RemoveMappingContext(Mapping);
    Super::EndPlay(Reason);
}
void AMarketCharacter::Forward(const FInputActionValue& Value)
{
    if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); GM && GM->IsStore())
    {
        GetCharacterMovement()->MaxWalkSpeed=GM->WalkSpeed();
        AddMovementInput(GetActorForwardVector(),Value.Get<float>());
    }
}
void AMarketCharacter::Right(const FInputActionValue& Value)
{
    if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); GM && GM->IsStore())
    {
        GetCharacterMovement()->MaxWalkSpeed=GM->WalkSpeed();
        AddMovementInput(GetActorRightVector(),Value.Get<float>());
    }
}
void AMarketCharacter::Yaw(const FInputActionValue& Value) { if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); GM && GM->IsStore()) AddControllerYawInput(Value.Get<float>()); }
void AMarketCharacter::Pitch(const FInputActionValue& Value) { if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); GM && GM->IsStore()) AddControllerPitchInput(Value.Get<float>()); }
bool AMarketCharacter::TraceFocus(FHitResult& Hit) const
{
    const auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if (!GM || !GM->IsStore()) return false;
    FCollisionQueryParams Params; Params.AddIgnoredActor(this);
    const FVector Start=Camera->GetComponentLocation();
    return GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Camera->GetForwardVector()*GM->Range(),ECC_Visibility,Params);
}
AActor* AMarketCharacter::FocusedActor() const
{
    FHitResult Hit;
    return TraceFocus(Hit)?Hit.GetActor():nullptr;
}
AMarketFixture* AMarketCharacter::FocusedFixture() const
{
    return Cast<AMarketFixture>(FocusedActor());
}
int32 AMarketCharacter::FocusedShelfSlot() const
{
    FHitResult Hit;
    if(TraceFocus(Hit)) if(const auto* Shelf=Cast<AMarketFixture>(Hit.GetActor())) return Shelf->ShelfSlotAt(Hit.ImpactPoint);
    return INDEX_NONE;
}
int32 AMarketCharacter::FocusedPriceTag() const
{
    FHitResult Hit;
    if(TraceFocus(Hit)) if(const auto* Shelf=Cast<AMarketFixture>(Hit.GetActor())) return Shelf->PriceTagOnRay(Camera->GetComponentLocation(),Camera->GetForwardVector());
    return INDEX_NONE;
}
ADroppedMarketCarton* AMarketCharacter::FocusedDroppedCarton() const
{
    auto* Dropped=Cast<ADroppedMarketCarton>(FocusedActor());
    return Dropped && Dropped->IsReadyToPickUp() ? Dropped : nullptr;
}
int32 AMarketCharacter::FocusedReserveBay() const
{
    FHitResult Hit;
    if(TraceFocus(Hit))
        if(const auto* Rack=Cast<AMarketReserveRack>(Hit.GetActor()); Rack && !Rack->IsFurniturePacked() && !Rack->IsBeingPositioned())
            if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) return GM->GlobalReserveBay(*Rack,Rack->BayAt(Hit.ImpactPoint));
    return INDEX_NONE;
}
const AActor* AMarketCharacter::FocusedRecycleBin() const
{
    const auto* Target=FocusedActor();
    return Target && Target->ActorHasTag(TEXT("MarketRecycleBin")) ? Target : nullptr;
}
void AMarketCharacter::DropCarton()
{
    if(PricePanel || TerminalPanel) return;
    if(IsMovingFurniture()) return;
    if(HeldFurniture.IsValid()) {DropHeldFurniture();return;}
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(!GM || !GM->TryDropCarton(*this,CarryRoot->GetComponentTransform(),LidAlpha)) return;
    ClearPlacement();
    bFillHeld=false;
    bCartonOpen=false;
    LidAlpha=0.f;
    CarryMesh->SetVisibility(false);
    MarketCartonLabel::Update(*this,CarryRoot,Market::Product::Cereals,0);
    MarketCartonVisuals::SetLid(*CarryMesh,CarryFlaps,0.f,false);
    for(auto& Part:CarryItems) Part->SetVisibility(false);
    PresentedCount=INDEX_NONE;
}
void AMarketCharacter::ToggleColdDoors()
{
    if(IsMovingFurniture() || HeldFurniture.IsValid()) return;
    if(auto* F=FocusedFixture(); F && (F->Station()==EMarketStation::Chiller || F->Station()==EMarketStation::Freezer)) F->ToggleColdDoors();
}
void AMarketCharacter::ChooseOrderProduct()
{
    if(IsMovingFurniture()) {RotateFurnitureClockwise();return;}
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* Fixture=FocusedFixture();
    if(GM && Fixture && Fixture->Station()==EMarketStation::Order && LegacyReassortInput()) GM->ChooseOrderProduct();
}
void AMarketCharacter::Interact()
{
    if(PricePanel || TerminalPanel || CheckoutInput) return;
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>())
    {
        if(GM->IsMenu())
        {
            if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<AMarketHUD>(PC->GetHUD())) HUD->ClickMenu();
        }
        else if(IsMovingFurniture()) return;
        else if(HeldFurniture.IsValid()) BeginFurniturePlacement(*HeldFurniture.Get());
        else if(auto* Parcel=FocusedFixture(); Parcel && GM->IsFurnitureParcel(*Parcel))
        {
            if(GM->CanHandleFurniture(*Parcel)) HoldFurniture(*Parcel);
        }
        else if(const int32 Bay=FocusedReserveBay(); Bay!=INDEX_NONE)
        {
            if(GM->UseReserveBay(Bay))
            {
                ClearPlacement(); bFillHeld=false; bCartonOpen=false; LidAlpha=0.f; PresentedCount=INDEX_NONE;
            }
        }
        else if(FocusedRecycleBin()) DropCarton();
        else if(auto* Dropped=FocusedDroppedCarton())
        {
            if(GM->TryPickUpCarton(*Dropped))
            {
                ClearPlacement();
                bCartonOpen=false;
                LidAlpha=0.f;
                PresentedCount=INDEX_NONE;
            }
        }
        else if(auto* F=FocusedFixture())
        {
            if(!F->StorageType().IsSet())
            {
                if(F->Station()==EMarketStation::Order && !LegacyReassortInput())
                {
                    if(IsAimingAtMonitor(*F)) OpenTerminal(*F);
                    return;
                }
                if(F->Station()==EMarketStation::Checkout) {GM->UseCheckout(*F);return;}
                const bool bNewDelivery=F->Station()==EMarketStation::Delivery && GM->Economy().Get().Pending>0 && !GM->Economy().Get().Carried;
                GM->UseStation(F->Station());
                if(bNewDelivery && GM->Economy().Get().Carried>0)
                {
                    ClearPlacement(); bFillHeld=false; bCartonOpen=false; LidAlpha=0.f; PresentedCount=INDEX_NONE;
                }
                return;
            }
            if(const auto SKU=GM->ProductAt(*F,FocusedPriceTag()); SKU.IsSet()) { OpenPricePanel(*SKU); return; }
            if(IsRestocking()) { ClearPlacement(); return; }
            InteractShelf(*GM,*F);
            bFillToggle=IsRestocking();
        }
    }
}
void AMarketCharacter::InteractShelf(AMarketGameMode& GM,AMarketFixture& Shelf)
{
    const int32 Slot=FocusedShelfSlot();
    const int32 Item=GM.RestockSlot(Shelf,Slot);
    if(Item==INDEX_NONE)
    {
        GM.RejectShelfPlacement(Shelf,Slot);
        return;
    }
    bCartonOpen=true;
    PlacementShelf=&Shelf;
    PlacementSlot=Slot;
    PlacementIndex=Item;
    FlightElapsed=-1.f;
}
void AMarketCharacter::MouseInteract()
{
    if(PricePanel || TerminalPanel) return;
    if(IsMovingFurniture()) {ConfirmFurniture();return;}
    if(HeldFurniture.IsValid()) {BeginFurniturePlacement(*HeldFurniture.Get());return;}
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); GM && GM->IsStore())
        if(auto* F=FocusedFixture(); F && F->StorageType().IsSet())
        {
            if(GM->IsFurnitureParcel(*F)) {Interact();return;}
            if(const auto SKU=GM->ProductAt(*F,FocusedPriceTag()); SKU.IsSet()) { OpenPricePanel(*SKU); return; }
            ClearPlacement();
            bFillHeld=true;
            InteractShelf(*GM,*F);
            return;
        }
    Interact();
}
void AMarketCharacter::MouseReleased() { bFillHeld=false; }
void AMarketCharacter::ToggleCarton()
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(PricePanel || TerminalPanel || !GM || !GM->IsStore()) return;
    if(IsMovingFurniture()) {ConfirmFurniture();return;}
    if(HeldFurniture.IsValid()) {BeginFurniturePlacement(*HeldFurniture.Get());return;}
    if(GM->Economy().HasCartonInHands())
    {
        ClearPlacement(); bFillHeld=false;
        bCartonOpen=!bCartonOpen;
    }
    else if(auto* F=FocusedFixture(); F && F->IsMovableFurniture())
    {
        if(F->IsFurniturePacked()) {if(GM->CanHandleFurniture(*F)) HoldFurniture(*F);}
        else if(GM->ToggleFurniturePacking(*F)) HoldFurniture(*F);
    }
}
void AMarketCharacter::MoveFurniture()
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(PricePanel || TerminalPanel || !GM || !GM->IsStore() || GM->Economy().HasCartonInHands()) return;
    if(IsMovingFurniture()) {ConfirmFurniture();return;}
    if(HeldFurniture.IsValid()) {BeginFurniturePlacement(*HeldFurniture.Get());return;}
    if(auto* F=FocusedFixture(); F && F->IsMovableFurniture() && GM->CanHandleFurniture(*F))
    {
        if(F->IsFurniturePacked()) HoldFurniture(*F);
        BeginFurniturePlacement(*F);
    }
}
void AMarketCharacter::Withdraw()
{
    if(IsMovingFurniture()) {CancelFurniturePlacement();return;}
    if(HeldFurniture.IsValid()) return;
    if(PricePanel || TerminalPanel) return;
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* F=FocusedFixture();
    if(!GM || !F) return;
    ClearPlacement(); bFillHeld=false;
    if(GM->WithdrawAt(*F,FocusedShelfSlot())) bCartonOpen=true;
}
bool AMarketCharacter::IsAimingAtMonitor(const AMarketFixture& Desk) const
{
    const auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    return GM && Desk.HitsMonitor(Camera->GetComponentLocation(),Camera->GetForwardVector(),GM->Range());
}
void AMarketCharacter::OpenTerminal(const AMarketFixture& Desk)
{
    auto* W=GetWorld();
    auto* GM=W->GetAuthGameMode<AMarketGameMode>();
    auto* PC=Cast<APlayerController>(GetController());
    auto* Viewport=W->GetGameViewport();
    if(!GM || !PC || !Viewport || TerminalPanel || PricePanel) return;
    ClearPlacement(); bFillHeld=false;
    const FVector Monitor=Desk.MonitorCenter();
    int32 Width=0,Height=0;
    PC->GetViewportSize(Width,Height);
    const double Aspect=Height>0?double(Width)/Height:16./9.;
    constexpr float FieldOfView=55.f;
    const double HalfWidth=FMath::Max(27.5,15.5*Aspect)*1.07;
    const double Distance=HalfWidth/FMath::Tan(FMath::DegreesToRadians(FieldOfView*.5));
    const FVector Eye=Monitor-Desk.GetActorForwardVector()*Distance;
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=W->SpawnActor<ACameraActor>(Eye,(Monitor-Eye).Rotation(),Params);
    if(!Actor) return;
    auto* Lens=Actor->GetCameraComponent();
    Lens->bConstrainAspectRatio=false;
    Lens->SetFieldOfView(FieldOfView);
    Lens->PostProcessSettings.bOverride_DepthOfFieldFocalDistance=true;
    Lens->PostProcessSettings.DepthOfFieldFocalDistance=Distance;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFstop=true;
    Lens->PostProcessSettings.DepthOfFieldFstop=5.6f;
    Lens->PostProcessSettings.bOverride_FilmGrainIntensity=true;
    Lens->PostProcessSettings.FilmGrainIntensity=.035f;
    TerminalCamera=Actor;
    PC->SetViewTargetWithBlend(Actor,TerminalBlendSeconds,VTBlend_Cubic,0.f,true);
    GetCharacterMovement()->StopMovementImmediately();
    ConsumeMovementInputVector();
    CarryRoot->SetHiddenInGame(true,true);
    const TWeakObjectPtr<AMarketCharacter> Weak(this);
    TerminalPanel=SNew(SMarketTerminal).Shop(GM).Close(FSimpleDelegate::CreateLambda([Weak](){if(auto* P=Weak.Get()) P->CloseTerminal();}));
    TerminalBlendElapsed=0.f;
    TerminalPanel->SetRenderOpacity(0.f);
    Viewport->AddViewportWidgetContent(TerminalPanel.ToSharedRef(),95);
    PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
    FInputModeUIOnly Mode; Mode.SetWidgetToFocus(TerminalPanel); PC->SetInputMode(Mode);
    PC->bShowMouseCursor=true;
}

void AMarketCharacter::CloseTerminal()
{
    if(!TerminalPanel) return;
    if(auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(TerminalPanel.ToSharedRef());
    TerminalPanel.Reset();
    CarryRoot->SetHiddenInGame(false,true);
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        PC->SetViewTarget(this);
        PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false);
        PC->SetInputMode(FInputModeGameOnly()); PC->bShowMouseCursor=false;
    }
    if(auto* Actor=TerminalCamera.Get()) Actor->Destroy();
    TerminalCamera.Reset();
}

#if WITH_EDITOR
TSharedPtr<SWidget> AMarketCharacter::TerminalWidgetForQA() const
{
    return TerminalPanel;
}
bool AMarketCharacter::DriveTerminalQA(int32 Stage)
{
    if(!TerminalPanel || !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA"))) return false;
    const auto Panel=TerminalPanel;
    if(Stage==4)
    {
        Panel->Change(Market::Product::Cereals,1);
        Panel->Submit();
        Panel->CloseNow();
        return true;
    }
    if(Stage==0)
    {
        const bool bBatch=FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalBatchQA"));
        for(int32 I=0;I<(bBatch?6:1);++I) Panel->Change(Market::Product::Cereals,1);
        for(int32 I=0;I<(bBatch?4:1);++I) Panel->Change(Market::Product::Cola,1);
        return true;
    }
    if(Stage==1){Panel->Submit();Panel->Submit();return true;}
    if(Stage==2)
    {
        const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
        return Panel->OnPreviewKeyDown(FGeometry(),Escape).IsEventHandled();
    }
    Panel->CloseNow(); return true;
}
#endif

void AMarketCharacter::OpenPricePanel(Market::Product SKU)
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    auto* PC=Cast<APlayerController>(GetController());
    auto* Viewport=GetWorld()->GetGameViewport();
    if(!GM || !GM->TransactionsAllowed() || !PC || !Viewport || PricePanel) return;
    ClearPlacement(); bFillHeld=false;
    const auto& L=GM->Economy();
    const TWeakObjectPtr<AMarketCharacter> WeakPlayer(this);
    auto Panel=SNew(SMarketPricePanel)
        .ProductName(FText::FromString(Market::Definition(SKU).Name))
        .Cost(L.UnitCost(SKU)).Market(L.ReferencePrice(SKU)).Price(L.Price(SKU))
        .Apply([WeakPlayer,SKU](int64 Cents)
        {
            auto* P=WeakPlayer.Get();
            auto* M=P?P->GetWorld()->GetAuthGameMode<AMarketGameMode>():nullptr;
            if(!M || !M->SetProductPrice(SKU,Cents)) return false;
            P->ClosePricePanel();
            return true;
        })
        .Cancel([WeakPlayer]() { if(auto* P=WeakPlayer.Get()) P->ClosePricePanel(); });
    PricePanel=Panel;
    Viewport->AddViewportWidgetContent(Panel,90);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Panel->Field());
    PC->SetInputMode(Mode);
    PC->bShowMouseCursor=true;
}
void AMarketCharacter::ClosePricePanel()
{
    if(!PricePanel) return;
    if(auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(PricePanel.ToSharedRef());
    PricePanel.Reset();
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor=false;
    }
}
void AMarketCharacter::Continue() { if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) GM->StartSession(true); }
void AMarketCharacter::NewGame() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<AMarketHUD>(PC->GetHUD())) HUD->RequestNewGame(); }
void AMarketCharacter::Menu()
{
    if(IsMovingFurniture()) {CancelFurniturePlacement();return;}
    if(HeldFurniture.IsValid()) ReleaseHeldFurniture();
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) GM->ReturnToMenu();
}

void AMarketCharacter::ToggleStore() { if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) GM->ToggleStore(); }
void AMarketCharacter::QuitGame() { if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) GM->Quit(); }
void AMarketCharacter::ToggleDebug() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<AMarketHUD>(PC->GetHUD())) HUD->ToggleDebug(); }

void AMarketCharacter::SaveAgain() { if (auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) GM->RetrySave(); }

void AMarketCharacter::RaisePrice()
{
    if(IsMovingFurniture() || HeldFurniture.IsValid()) return;
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) if(auto* F=FocusedFixture()) GM->ChangeShelfPrice(*F,FocusedShelfSlot(),10);
}
void AMarketCharacter::LowerPrice()
{
    if(IsMovingFurniture() || HeldFurniture.IsValid()) return;
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) if(auto* F=FocusedFixture()) GM->ChangeShelfPrice(*F,FocusedShelfSlot(),-10);
}
void AMarketCharacter::RemoveLabel()
{
    if(IsMovingFurniture() || HeldFurniture.IsValid()) return;
    if(auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>()) if(auto* F=FocusedFixture()) GM->RemoveShelfLabel(*F,FocusedPriceTag());
}
