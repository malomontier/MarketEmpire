#include "MarketCheckoutCounter.h"
#include "MarketCheckoutSession.h"
#include "MarketFixture.h"
#include "MarketGameMode.h"
#include "MarketVisuals.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace CheckoutDisplayStyle
{
const FLinearColor Ink(.024f,.025f,.027f), Paper(.95f,.95f,.95f), Mint(.37f,.91f,.68f), Alert(1.f,.24f,.2f);
FString Euros(int32 Cents) { return FString::Printf(TEXT("%d,%02d €"),Cents/100,Cents%100); }
}

namespace
{
const FVector CameraAnchor(78,12,152), BagAnchor(0,65,88), DrawerClosed(20,8,72.5), TerminalDock(-24,22,88);
const FRotator CameraAngle(-36,180,0);
constexpr float FlightSeconds=.42f;
constexpr float KeyRows[]={.2f,1.8f,3.4f,5.f,6.8f};
const TCHAR* const KeyLabels[]={TEXT("1"),TEXT("2"),TEXT("3"),TEXT("4"),TEXT("5"),TEXT("6"),TEXT("7"),TEXT("8"),TEXT("9"),TEXT("."),TEXT("0"),TEXT("00"),TEXT("×"),TEXT("←"),TEXT("OK")};

UStaticMesh* CheckoutMesh(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Checkout/%s.%s"),Name,Name);
    return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
}
FVector Compartment(int32 I) { return {I<5?-7.2:9.85,5.6*((I%5)-2),2.6}; }
FVector KeyCenter(int32 I) { return {KeyRows[I/3],2.5*((I%3)-1),3.85}; }
void Cosmetic(UPrimitiveComponent* C)
{
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetGenerateOverlapEvents(false);
    C->SetCanEverAffectNavigation(false);
}
UMaterialInstanceDynamic* SlotInstance(UStaticMeshComponent* C,FName Slot)
{
    const int32 Index=C->GetMaterialIndex(Slot);
    return Index==INDEX_NONE?nullptr:C->CreateDynamicMaterialInstance(Index);
}
bool RayPlane(const USceneComponent& Frame,const FVector& Start,const FVector& Dir,double Height,FVector& Hit)
{
    const FTransform T=Frame.GetComponentTransform();
    const FVector Origin=T.InverseTransformPosition(Start), D=T.InverseTransformVector(Dir);
    if(FMath::Abs(D.Z)<UE_SMALL_NUMBER) return false;
    const double Distance=(Height-Origin.Z)/D.Z;
    Hit=Origin+D*Distance;
    return Distance>=0.;
}
bool RayMesh(const UStaticMeshComponent& Part,const FVector& Start,const FVector& Dir,double Margin,float& T)
{
    if(!Part.IsVisible() || !Part.GetStaticMesh()) return false;
    const FTransform Frame=Part.GetComponentTransform();
    const FVector Local=Frame.InverseTransformPosition(Start);
    FVector Hit,Normal;
    return FMath::LineExtentBoxIntersection(Part.GetStaticMesh()->GetBoundingBox().ExpandBy(Margin),
        Local,Frame.InverseTransformPosition(Start+Dir*3000.),FVector::ZeroVector,Hit,Normal,T);
}
int32 ReadCents(const FString& Input)
{
    if(Input.IsEmpty()) return INDEX_NONE;
    FString Whole,Fraction;
    if(!Input.Split(TEXT(","),&Whole,&Fraction)) Whole=Input;
    if(Whole.IsEmpty() || Fraction.Len()>2) return INDEX_NONE;
    while(Fraction.Len()<2) Fraction.AppendChar('0');
    const int64 Cents=FCString::Atoi64(*Whole)*100+FCString::Atoi(*Fraction);
    return Cents<=MAX_int32?int32(Cents):INDEX_NONE;
}
void MakeLabel(AActor* Owner,USceneComponent* Parent,const FVector& At,const FString& Caption,float Size)
{
    auto* Label=NewObject<UTextRenderComponent>(Owner);
    Owner->AddInstanceComponent(Label);
    Label->SetupAttachment(Parent);
    Label->SetRelativeLocationAndRotation(At,FRotator(90,0,0));
    Label->SetWorldSize(Size);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetText(FText::FromString(Caption));
    Label->SetCastShadow(false);
    Cosmetic(Label);
    Label->RegisterComponent();
}
}

UStaticMeshComponent* AMarketCheckoutCounter::Part(FName Name,USceneComponent* Parent)
{
    auto* Mesh=CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Mesh->SetupAttachment(Parent);
    Cosmetic(Mesh);
    return Mesh;
}
UStaticMeshComponent* AMarketCheckoutCounter::RuntimePart(USceneComponent* Parent)
{
    auto* Mesh=NewObject<UStaticMeshComponent>(this);
    AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Parent);
    Cosmetic(Mesh);
    Mesh->RegisterComponent();
    return Mesh;
}
AMarketCheckoutCounter::AMarketCheckoutCounter()
{
    PrimaryActorTick.bCanEverTick=true;
    auto* Frame=GetRootComponent();
    if(!Frame)
    {
        Frame=CreateDefaultSubobject<USceneComponent>(TEXT("RepereCaisse"));
        SetRootComponent(Frame);
    }
    Base=Part(TEXT("Comptoir"),Frame);
    Scanner=Part(TEXT("Scanner"),Frame);
    Monitor=Part(TEXT("Moniteur"),Frame);
    Terminal=Part(TEXT("TerminalCB"),Frame);
    Drawer=Part(TEXT("Tiroir"),Frame);
    Bag=Part(TEXT("Sac"),Frame);
    Offer=Part(TEXT("PaiementPresente"),Frame);
    Outline=Part(TEXT("ContourArticle"),Frame);
    Outline->SetReverseCulling(true);
    Outline->SetCastShadow(false);
    Outline->SetVisibility(false);
    Scanner->SetRelativeLocation(FVector(-3,7,88));
    Monitor->SetRelativeLocationAndRotation(FVector(14,22,88),FRotator(0,-15,0));
    Terminal->SetRelativeLocation(TerminalDock);
    Drawer->SetRelativeLocation(DrawerClosed);
    Bag->SetRelativeLocation(BagAnchor);
    Offer->SetRelativeLocationAndRotation(FVector(-29,-32,118),FRotator(-38,0,-6));
    Offer->SetVisibility(false);
    Bag->SetVisibility(false);
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("CheckoutCameraAnchor"));
    Camera->SetupAttachment(Frame);
    Camera->SetRelativeLocationAndRotation(CameraAnchor,CameraAngle);
    Camera->SetFieldOfView(68.f);
    Camera->bConstrainAspectRatio=false;
    Camera->bOverrideAspectRatioAxisConstraint=true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    ReceiptScreen=CreateDefaultSubobject<UWidgetComponent>(TEXT("Ticket"));
    ReceiptScreen->SetupAttachment(Monitor);
    ReceiptScreen->SetRelativeLocationAndRotation(FVector(4.99,0,31.43),FRotator(-18,0,0));
    ReceiptScreen->SetRelativeScale3D(FVector(.05));
    ReceiptScreen->SetDrawSize(FVector2D(702,522));
    TerminalScreen=CreateDefaultSubobject<UWidgetComponent>(TEXT("EcranTPE"));
    TerminalScreen->SetupAttachment(Terminal);
    TerminalScreen->SetRelativeLocationAndRotation(FVector(-4.8,0,5.29),FRotator(90,0,0));
    TerminalScreen->SetRelativeScale3D(FVector(.015));
    TerminalScreen->SetDrawSize(FVector2D(482,375));
    for(auto* Screen:{ReceiptScreen.Get(),TerminalScreen.Get()})
    {
        Cosmetic(Screen);
        Screen->SetWidgetSpace(EWidgetSpace::World);
        Screen->SetBlendMode(EWidgetBlendMode::Opaque);
        Screen->SetBackgroundColor(CheckoutDisplayStyle::Ink);
        Screen->SetManuallyRedraw(true);
        Screen->SetCastShadow(false);
    }
}
void AMarketCheckoutCounter::BindFixture(AMarketFixture* InFixture) { Fixture=InFixture; }
AMarketGameMode* AMarketCheckoutCounter::Game() const
{
    return GetWorld()?GetWorld()->GetAuthGameMode<AMarketGameMode>():nullptr;
}
const FCheckoutSession* AMarketCheckoutCounter::Session() const
{
    const auto* Mode=Game();
    return Mode && Fixture.IsValid()?Mode->CheckoutSession(*Fixture):nullptr;
}
void AMarketCheckoutCounter::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Base->SetStaticMesh(CheckoutMesh(TEXT("SM_Caisse_Comptoir_Base")));
    Scanner->SetStaticMesh(CheckoutMesh(TEXT("SM_Caisse_Scanner")));
    Monitor->SetStaticMesh(CheckoutMesh(TEXT("SM_Caisse_Moniteur")));
    Drawer->SetStaticMesh(CheckoutMesh(TEXT("SM_Caisse_Tiroir")));
    Terminal->SetStaticMesh(CheckoutMesh(TEXT("SM_Caisse_TPE")));
    Bag->SetStaticMesh(CheckoutMesh(TEXT("SM_Sac_Courses_Papier")));
    Bag->SetVisibility(!GetWorld() || !GetWorld()->IsGameWorld());
}
void AMarketCheckoutCounter::BeginPlay()
{
    Super::BeginPlay();
    if(!Fixture.IsValid()) Fixture=Cast<AMarketFixture>(GetParentActor());
    Bag->SetVisibility(false);
    PaymentCard=CheckoutMesh(TEXT("SM_Caisse_CarteBancaire"));
    const TCHAR* Cues[]={TEXT("S_Caisse01"),TEXT("S_Caisse02"),TEXT("S_Caisse03"),TEXT("S_Validation"),
        TEXT("S_TiroirOuverture"),TEXT("S_TiroirFermeture"),TEXT("S_Billet"),TEXT("S_Piece"),TEXT("S_Refus")};
    for(const TCHAR* Name:Cues)
    {
        const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Generated/Audio/%s.%s"),Name,Name);
        if(auto* Sound=LoadObject<USoundBase>(nullptr,*Path)) Sounds.Add(Name,Sound);
    }
    BeltMaterial=SlotInstance(Base,TEXT("M_Conveyor_Belt"));
    LaserMaterial=SlotInstance(Scanner,TEXT("M_Scanner_Laser"));
    BuildCash();
    ConfigureScreens();
}
void AMarketCheckoutCounter::BuildCash()
{
    auto* Divider=RuntimePart(Drawer);
    Divider->SetStaticMesh(MarketVisuals::Shape(TEXT("Cube")));
    MarketVisuals::Paint(Divider,TEXT("Black"));
    Divider->SetRelativeLocation(FVector(3.1,0,8.66));
    Divider->SetRelativeScale3D(FVector(.024,.286,.002));
    for(int32 I=0;I<UE_ARRAY_COUNT(FCheckoutSession::Denominations);++I)
    {
        auto* Stack=RuntimePart(Drawer);
        Stack->SetStaticMesh(CheckoutMesh(I<5?TEXT("SM_Caisse_Billet"):TEXT("SM_Caisse_Piece")));
        const FVector Scale=I<5?FVector(.85,.76,1.):FVector(1.);
        Stack->SetRelativeScale3D(Scale);
        Stack->SetRelativeLocation(Compartment(I)+FVector(0,0,.18));
        if(auto* Mat=SlotInstance(Stack,TEXT("M_Money_Atlas"))) Mat->SetScalarParameterValue(TEXT("AtlasColumn"),I%5);
        Stack->SetVisibility(false);
        CashStacks.Add(Stack);
        auto* Prepared=RuntimePart(GetRootComponent());
        Prepared->SetStaticMesh(Stack->GetStaticMesh());
        for(int32 S=0;S<Stack->GetNumMaterials();++S) Prepared->SetMaterial(S,Stack->GetMaterial(S));
        Prepared->SetRelativeScale3D(Scale);
        Prepared->SetRelativeLocation(FVector(I<5?22.:32.,-36.+5.9*(I%5),88.65));
        Prepared->SetVisibility(false);
        PreparedCash.Add(Prepared);
        const int32 Cents=FCheckoutSession::Denominations[I];
        const FVector Label=I<5?Compartment(I)+FVector(6.6,0,6.1):FVector(3.1,Compartment(I).Y,8.80);
        MakeLabel(this,Drawer,Label,I<5?FString::FromInt(Cents/100):FString::Printf(TEXT("%d c"),Cents),1.7f);
    }
}
void AMarketCheckoutCounter::ConfigureScreens()
{
    auto* Display=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/MarketEmpire/Checkout/M_CheckoutDisplay.M_CheckoutDisplay"));
    if(Display) for(auto* Screen:{ReceiptScreen.Get(),TerminalScreen.Get()}) Screen->SetMaterial(0,Display);
    const auto Font=[](int Size,bool Bold=false){return FCoreStyle::GetDefaultFontStyle(Bold?TEXT("Bold"):TEXT("Regular"),Size);};
    ReceiptScreen->SetSlateWidget(SNew(SBorder).Padding(FMargin(18,18,18,92)).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(CheckoutDisplayStyle::Ink)
        [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("MARKET EMPIRE   /   CAISSE"))).Font(Font(28,true)).ColorAndOpacity(CheckoutDisplayStyle::Paper)]
        +SVerticalBox::Slot().FillHeight(1.f).Padding(0,12)[SAssignNew(ReceiptLines,STextBlock).Font(Font(30)).ColorAndOpacity(CheckoutDisplayStyle::Paper)]
        +SVerticalBox::Slot().AutoHeight()[SAssignNew(ReceiptTotals,STextBlock).Font(Font(36,true)).ColorAndOpacity(CheckoutDisplayStyle::Paper)]]);
    TerminalScreen->SetSlateWidget(SNew(SBorder).Padding(12).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(CheckoutDisplayStyle::Ink)
        [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("PAIEMENT CB"))).Font(Font(32,true)).ColorAndOpacity(CheckoutDisplayStyle::Paper)]
        +SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Center)[SAssignNew(TerminalText,STextBlock).Font(Font(44,true)).ColorAndOpacity(CheckoutDisplayStyle::Paper).AutoWrapText(true)]]);
    RefreshScreens(nullptr);
}
void AMarketCheckoutCounter::Cue(const TCHAR* Name,float Pitch) const
{
    if(const auto* Sound=Sounds.Find(FName(Name)))
        UGameplayStatics::PlaySoundAtLocation(this,Sound->Get(),Scanner->GetComponentLocation(),.40f,Pitch);
}
void AMarketCheckoutCounter::SetOperator(bool bOperating)
{
    bOperator=bOperating;
    if(!bOperator) SetHovered(INDEX_NONE);
}
void AMarketCheckoutCounter::BuildBasket(const FCheckoutSession* Current)
{
    SetHovered(INDEX_NONE);
    for(auto& Mesh:Articles) Mesh->SetVisibility(false);
    ShownCustomer=Current?Current->CustomerId:0;
    AmountEntry.Empty();
    Feedback.Empty();
    bError=false;
    ShownState=INDEX_NONE;
    if(!Current) return;
    const int32 N=Current->Items.Num();
    ScanTimes.Init(-1.,N);
    ArticlePositions.SetNum(N);
    while(Articles.Num()<N) Articles.Add(RuntimePart(GetRootComponent()));
    for(int32 I=0;I<N;++I)
    {
        auto* Item=Articles[I].Get();
        const auto Def=Market::Definition(Current->Items[I].SKU);
        const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"),Def.Mesh,Def.Mesh);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        if(!Mesh) Mesh=MarketVisuals::Shape(TEXT("Cube"));
        Item->SetStaticMesh(Mesh);
        if(!Mesh) continue;
        const FVector Extent=Mesh->GetBounds().BoxExtent;
        const bool bSmallBasket=N<=3;
        const double CellWidth=bSmallBasket?21.:11.5, CellLength=bSmallBasket?23.:90./7.;
        const double Scale=FMath::Min3(Def.DisplayHeight/FMath::Max(1.,2.*Extent.Z),
            (CellWidth-1.)/FMath::Max(.1,2.*Extent.X),(CellLength-1.)/FMath::Max(.1,2.*Extent.Y));
        const FVector Centers[]={FVector(-10,-29,87.6),FVector(-10,-55,87.6),FVector(-10,-81,87.6)};
        const FVector Bottom=bSmallBasket?Centers[I]:FVector(-24+12*(I%4),-20.-13.*((I/4)%7),87.6);
        const auto T=MarketVisuals::Fit(Mesh,Bottom+FVector(0,0,Extent.Z*Scale),2.*Extent.Z*Scale);
        ArticlePositions[I]=T.GetLocation();
        Item->SetRelativeTransform(T);
        Item->SetVisibility(!Current->Items[I].bScanned && I<28);
        if(Current->Items[I].bScanned) ScanTimes[I]=0.;
    }
}
FVector AMarketCheckoutCounter::ArticleTarget(int32 Index) const
{
    return Articles.IsValidIndex(Index)?Articles[Index]->Bounds.Origin:GetActorLocation();
}
FVector AMarketCheckoutCounter::OfferTarget() const { return Offer->GetComponentLocation(); }
FVector AMarketCheckoutCounter::DrawerTarget(int32 Index) const
{
    Index=FMath::Clamp(Index,0,9);
    return Drawer->GetComponentTransform().TransformPosition(Compartment(Index)+FVector(Index<5?5.:0.,1.1,.35));
}
FVector AMarketCheckoutCounter::KeyTarget(int32 Index) const
{
    return Terminal->GetComponentTransform().TransformPosition(KeyCenter(FMath::Clamp(Index,0,14)));
}
void AMarketCheckoutCounter::SetHovered(int32 Index)
{
    if(Index==Hovered) return;
    Hovered=Index;
    Outline->SetVisibility(Index!=INDEX_NONE);
    if(Index==INDEX_NONE) return;
    auto* Item=Articles[Index].Get();
    UStaticMesh* Mesh=Item->GetStaticMesh();
    Outline->SetStaticMesh(Mesh);
    auto* Highlight=MarketVisuals::Material(TEXT("White"));
    for(int32 I=0;I<Outline->GetNumMaterials();++I) Outline->SetMaterial(I,Highlight);
    const FVector Scale=Item->GetRelativeScale3D();
    const FVector Expanded=Scale+FVector(.18)/Mesh->GetBounds().BoxExtent.ComponentMax(FVector(.1));
    const FVector PivotCorrection=Mesh->GetBounds().Origin*(Scale-Expanded);
    Outline->SetRelativeTransform(FTransform(Item->GetRelativeRotation(),Item->GetRelativeLocation()+PivotCorrection,Expanded));
}
int32 AMarketCheckoutCounter::HitArticle(const FVector& Start,const FVector& Direction) const
{
    const auto* Current=Session();
    if(!Current || Current->State!=ECheckoutState::Scanning || ShownCustomer!=Current->CustomerId) return INDEX_NONE;
    int32 Best=INDEX_NONE;
    float Closest=1.f;
    for(int32 I=0;I<Current->Items.Num() && I<Articles.Num();++I)
    {
        float T;
        if(!Current->Items[I].bScanned && RayMesh(*Articles[I],Start,Direction,.2,T) && T<Closest)
        {
            Closest=T;
            Best=I;
        }
    }
    return Best;
}
void AMarketCheckoutCounter::HoverAt(const FVector& Start,const FVector& Direction)
{
    SetHovered(bOperator?HitArticle(Start,Direction):INDEX_NONE);
}
void AMarketCheckoutCounter::ClickAt(const FVector& Start,const FVector& Direction,bool bRightClick)
{
    const auto* Current=Session();
    if(!bOperator || !Current || !Fixture.IsValid() || Game()->IsCashierAssigned(*Fixture)) return;
    switch(Current->State)
    {
    case ECheckoutState::Scanning:
        if(!bRightClick)
        {
            const int32 I=HitArticle(Start,Direction);
            if(I!=INDEX_NONE && Game()->ScanCheckoutItem(*Fixture,I)) SetHovered(INDEX_NONE);
        }
        break;
    case ECheckoutState::PaymentSelection:
        {
            float T;
            if(!bRightClick && RayMesh(*Offer,Start,Direction,.7,T)) Game()->AcceptCheckoutPayment(*Fixture);
        }
        break;
    case ECheckoutState::CardProcessing:
        {
            FVector Hit;
            if(bRightClick || !RayPlane(*Terminal,Start,Direction,3.85,Hit)) break;
            for(int32 I=0;I<UE_ARRAY_COUNT(KeyLabels);++I)
            {
                const FVector Delta=Hit-KeyCenter(I);
                if(FMath::Abs(Delta.X)<=.62 && FMath::Abs(Delta.Y)<=1.05) {TerminalKey(I);break;}
            }
        }
        break;
    case ECheckoutState::CashChange:
        {
            FVector Hit;
            int32 Selected=INDEX_NONE;
            if(bRightClick)
                for(int32 I=0;I<PreparedCash.Num();++I)
                {
                    float T;
                    if(RayMesh(*PreparedCash[I],Start,Direction,.15,T)) {Selected=I;break;}
                }
            if(Selected==INDEX_NONE && DrawerAlpha>.85f && RayPlane(*Drawer,Start,Direction,8.80,Hit) &&
                FMath::Abs(Hit.X-3.1)<1.2 && FMath::Abs(Hit.Y)<14.)
                Selected=5+FMath::Clamp(FMath::FloorToInt((Hit.Y+14.)/5.6),0,4);
            if(Selected==INDEX_NONE && DrawerAlpha>.85f && RayPlane(*Drawer,Start,Direction,2.95,Hit) && FMath::Abs(Hit.Y)<14.)
            {
                int32 Col=FMath::Clamp(FMath::FloorToInt((Hit.Y+14.)/5.6),0,4);
                if(Hit.X>=-16.5 && Hit.X<=2.1) Selected=Col;
                if(Hit.X>=2.9 && Hit.X<=16.8) Selected=Col+5;
            }
            if(Selected!=INDEX_NONE && Game()->ChangeCheckoutCash(*Fixture,FCheckoutSession::Denominations[Selected],bRightClick))
            {
                Feedback.Empty();
                bError=false;
                Cue(Selected<5?TEXT("S_Billet"):TEXT("S_Piece"),FMath::FRandRange(.96f,1.04f));
            }
        }
        break;
    default: break;
    }
}
void AMarketCheckoutCounter::TerminalKey(int32 I)
{
    const auto* Current=Session();
    if(!Current || Current->State!=ECheckoutState::CardProcessing) return;
    if(I==14)
    {
        const int32 Cents=ReadCents(AmountEntry);
        const bool bCorrect=Cents==Current->TotalCents;
        const bool bPaid=bCorrect && Game()->SubmitCheckoutCard(*Fixture,Cents);
        bError=!bPaid;
        Feedback=bPaid?TEXT("Paiement approuvé"):(bCorrect?Game()->Message():TEXT("Montant incorrect"));
        if(!bPaid) Cue(TEXT("S_Refus"));
        RefreshScreens(Session());
        return;
    }
    Feedback.Empty();
    bError=false;
    if(I==12) AmountEntry.Empty();
    else if(I==13) AmountEntry.LeftChopInline(1);
    else if(I==9)
    {
        if(!AmountEntry.Contains(TEXT(","))) AmountEntry+=(AmountEntry.IsEmpty()?TEXT("0,"):TEXT(","));
    }
    else
    {
        const FString Digits=KeyLabels[I];
        int32 Decimal;
        if(AmountEntry.FindChar(',',Decimal))
        {
            const int32 Room=2-(AmountEntry.Len()-1-Decimal);
            AmountEntry+=Digits.Left(FMath::Max(0,Room));
        }
        else if(AmountEntry.Len()+Digits.Len()<=8)
        {
            if(AmountEntry==TEXT("0")) AmountEntry.Empty();
            AmountEntry+=Digits;
        }
    }
    RefreshScreens(Current);
}
bool AMarketCheckoutCounter::ConfirmCash()
{
    const auto* Current=Session();
    if(!Current || Current->State!=ECheckoutState::CashChange) return false;
    const bool bExact=Current->ComposedChangeCents==Current->RequiredChangeCents;
    const bool bPaid=Game()->ConfirmCheckoutCash(*Fixture);
    bError=!bPaid;
    Feedback=bPaid?TEXT("Paiement approuvé"):(bExact?Game()->Message():TEXT("Montant à rendre incorrect"));
    if(!bPaid) Cue(TEXT("S_Refus"));
    RefreshScreens(Session());
    return true;
}
bool AMarketCheckoutCounter::HandleKey(FKey Key)
{
    const auto* Current=Session();
    if(!bOperator || !Current || Game()->IsCashierAssigned(*Fixture)) return false;
    if(Current->State==ECheckoutState::CashChange && (Key==EKeys::SpaceBar || Key==EKeys::Enter)) return ConfirmCash();
    if(Current->State!=ECheckoutState::CardProcessing) return false;
    static const FKey Numbers[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    static const FKey Pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
    int32 I=INDEX_NONE;
    if(Key==EKeys::Decimal || Key==EKeys::Period || Key==EKeys::Comma) I=9;
    else if(Key==EKeys::BackSpace) I=13;
    else if(Key==EKeys::Delete) I=12;
    else if(Key==EKeys::Enter) I=14;
    else for(int32 D=0;D<10;++D) if(Key==Numbers[D] || Key==Pad[D]) {I=D?D-1:10;break;}
    if(I==INDEX_NONE) return false;
    TerminalKey(I);
    return true;
}
void AMarketCheckoutCounter::RefreshScreens(const FCheckoutSession* Current)
{
    if(!ReceiptLines || !TerminalText) return;
    const auto State=Current?Current->State:ECheckoutState::Idle;
    FString Lines,Totals,LCD;
    if(State==ECheckoutState::Idle) Lines=TEXT("En attente d’un client");
    else if(State==ECheckoutState::Completed) Lines=TEXT("Paiement approuvé\nMerci de votre visite");
    else if(Current->ScannedLines.IsEmpty()) Lines=TEXT("Articles à scanner");
    else
    {
        const int32 Start=FMath::Max(0,Current->ScannedLines.Num()-(State==ECheckoutState::CashChange?3:4));
        for(int32 I=Start;I<Current->ScannedLines.Num();++I)
        {
            const auto& Line=Current->Items[Current->ScannedLines[I]];
            if(I>Start) Lines+=TEXT("\n");
            Lines+=FString::Printf(TEXT("%s   %s"),Market::Definition(Line.SKU).Name,*CheckoutDisplayStyle::Euros(Line.PriceCents));
        }
    }
    Totals=TEXT("TOTAL    ")+CheckoutDisplayStyle::Euros(Current?Current->TotalCents:0);
    if(State==ECheckoutState::CashChange)
        Totals+=FString::Printf(TEXT("\nReçu       %s\nÀ rendre    %s\nPréparé     %s"),*CheckoutDisplayStyle::Euros(Current->TenderedCents),*CheckoutDisplayStyle::Euros(Current->RequiredChangeCents),*CheckoutDisplayStyle::Euros(Current->ComposedChangeCents));
    if(State==ECheckoutState::CashChange && bError) Lines=Feedback;
    if(State==ECheckoutState::Completed) LCD=TEXT("Paiement approuvé");
    else if(State!=ECheckoutState::CardProcessing) LCD=TEXT("Prêt");
    else if(bError) LCD=Feedback;
    else LCD=AmountEntry.IsEmpty()?TEXT("Saisir le montant"):AmountEntry+TEXT(" €");
    if(LastReceipt!=Lines || LastTotals!=Totals)
    {
        ReceiptLines->SetText(FText::FromString(Lines));
        ReceiptLines->SetColorAndOpacity(State==ECheckoutState::CashChange && bError?CheckoutDisplayStyle::Alert:CheckoutDisplayStyle::Paper);
        ReceiptTotals->SetText(FText::FromString(Totals));
        ReceiptScreen->RequestRenderUpdate();
        LastReceipt=MoveTemp(Lines);
        LastTotals=MoveTemp(Totals);
    }
    if(LastTerminal!=LCD)
    {
        TerminalText->SetText(FText::FromString(LCD));
        TerminalText->SetColorAndOpacity(bError?CheckoutDisplayStyle::Alert:(State==ECheckoutState::Completed?CheckoutDisplayStyle::Mint:CheckoutDisplayStyle::Paper));
        TerminalScreen->RequestRenderUpdate();
        LastTerminal=MoveTemp(LCD);
    }
}
void AMarketCheckoutCounter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Current=Session();
    const auto State=Current?Current->State:ECheckoutState::Idle;
    if(!Current && !ShownCustomer && ShownState==int32(State) && !bOperator && TerminalAlpha==0.f && DrawerAlpha==0.f) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if((Current?Current->CustomerId:0)!=ShownCustomer) BuildBasket(Current);
    const bool bStateChanged=int32(State)!=ShownState;
    if(bStateChanged)
    {
        const bool bCloseDrawer=ShownState==int32(ECheckoutState::CashChange) || (State==ECheckoutState::Idle && DrawerAlpha>0.f);
        if(bCloseDrawer || State==ECheckoutState::CashChange)
            Cue(bCloseDrawer?TEXT("S_TiroirFermeture"):TEXT("S_TiroirOuverture"));
        StateStart=Now;
        ShownState=int32(State);
        if(BeltMaterial) BeltMaterial->SetScalarParameterValue(TEXT("BeltSpeed"),State==ECheckoutState::Scanning?1.f:0.f);
        Offer->SetVisibility(State==ECheckoutState::PaymentSelection);
        if(State==ECheckoutState::PaymentSelection)
        {
            const bool bCard=Current->PaymentMethod==ECheckoutPayment::Card;
            Offer->SetStaticMesh(bCard?PaymentCard.Get():CashStacks[0]->GetStaticMesh().Get());
            Offer->EmptyOverrideMaterials();
            if(!bCard)
            {
                int32 Col=0;
                while(Col<4 && FCheckoutSession::Denominations[Col]>Current->TenderedCents) ++Col;
                if(auto* Mat=SlotInstance(Offer,TEXT("M_Money_Atlas"))) Mat->SetScalarParameterValue(TEXT("AtlasColumn"),Col);
            }
        }
        if(State==ECheckoutState::Completed) {Feedback=TEXT("Paiement approuvé");bError=false;Cue(TEXT("S_Validation"));}
        if(State!=ECheckoutState::Scanning) SetHovered(INDEX_NONE);
    }
    if(Current)
    {
        for(int32 I=0;I<Current->Items.Num() && I<ScanTimes.Num();++I)
        {
            auto* Item=Articles[I].Get();
            if(!Current->Items[I].bScanned)
            {
                if(I>=28 && Current->Items[I-28].bScanned && !Articles[I-28]->IsVisible()) Item->SetVisibility(true);
                continue;
            }
            if(ScanTimes[I]<0.)
            {
                ScanTimes[I]=Now;
                LastScan=Now;
                static const TCHAR* const Beeps[]={TEXT("S_Caisse01"),TEXT("S_Caisse02"),TEXT("S_Caisse03")};
                Cue(Beeps[(ShownCustomer+I)%UE_ARRAY_COUNT(Beeps)]);
            }
            if(!Item->IsVisible()) continue;
            const double T=FMath::Clamp((Now-ScanTimes[I])/FlightSeconds,0.,1.);
            Item->SetRelativeLocation(FMath::Lerp(ArticlePositions[I],BagAnchor+FVector(0,0,20),T)+FVector(0,0,140.*T*(1.-T)));
            if(T>=1.) Item->SetVisibility(false);
        }
    }
    if(LaserMaterial && (Now-LastScan<=.15+DeltaSeconds || bStateChanged))
        LaserMaterial->SetVectorParameterValue(TEXT("LaserColor"),Now-LastScan<.15?FLinearColor(.75f,15.f,2.25f):FLinearColor(8.f,.4f,.4f));
    const bool bCompleted=State==ECheckoutState::Completed;
    const double Handoff=bCompleted?FMath::Clamp((Now-StateStart)/.5,0.,1.):0.;
    Bag->SetRelativeLocation(FMath::Lerp(BagAnchor,FVector(-38,23,95),Handoff));
    Bag->SetVisibility(State!=ECheckoutState::Idle && Handoff<1.);
    DrawerAlpha=FMath::FInterpConstantTo(DrawerAlpha,State==ECheckoutState::CashChange?1.f:0.f,DeltaSeconds,3.6f);
    Drawer->SetRelativeLocation(DrawerClosed+FVector(28.*FMath::SmoothStep(0.f,1.f,DrawerAlpha),0,0));
    for(int32 I=0;I<CashStacks.Num();++I)
    {
        CashStacks[I]->SetVisibility(DrawerAlpha>.01f);
        const int32 Count=Current && Current->ChangeCounts.IsValidIndex(I)?Current->ChangeCounts[I]:0;
        PreparedCash[I]->SetVisibility(State==ECheckoutState::CashChange && Count>0);
        if(Count>0)
        {
            const FVector S=CashStacks[I]->GetRelativeScale3D();
            PreparedCash[I]->SetRelativeScale3D(FVector(S.X,S.Y,FMath::Min(Count,I<5?20:8)));
        }
    }
    FVector Eye=CameraAnchor;
    const bool bCashView=bOperator && State==ECheckoutState::CashChange;
    const FRotator ViewAngle=bCashView?FRotator(-50,180,0):(bOperator?FRotator(-38,161,0):CameraAngle);
    double Aspect=16./9.;
    if(bOperator)
    {
        int32 W=1920,H=1080;
        if(auto* PC=GetWorld()->GetFirstPlayerController()) PC->GetViewportSize(W,H);
        if(W>0 && H>0) Aspect=double(W)/H;
        if(!bCashView) Eye+=FVector(4,-42,4);
        const double TanH=FMath::Tan(FMath::DegreesToRadians(34.)),TanV=TanH/Aspect;
        const FVector Look=ViewAngle.Vector(), Right=ViewAngle.RotateVector(FVector::YAxisVector), Up=ViewAngle.RotateVector(FVector::ZAxisVector);
        double Back=0.;
        auto Frame=[&](const FVector& P)
        {
            const FVector D=P-Eye;
            Back=FMath::Max3(Back,FMath::Abs(D.Dot(Right))/(.94*TanH)-D.Dot(Look),FMath::Abs(D.Dot(Up))/(.86*TanV)-D.Dot(Look));
        };
        if(!bCashView)
        {
            for(double X:{-11.,11.}) for(double Y:{-17.,17.}) for(double Z:{0.,47.})
                Frame(BagAnchor+FVector(X,Y,Z));
            Frame(FVector(42,-6,72));
            Frame(FVector(42,23,72));
            Frame(FVector(14,-64,90));
        }
        Frame(FVector(18,30,133));
        if(State==ECheckoutState::CashChange)
        {
            Frame(DrawerClosed+FVector(45,-14,3));
            Frame(DrawerClosed+FVector(45,14,3));
            Frame(FVector(22,-39,89));
        }
        if(Current && State==ECheckoutState::Scanning)
            for(int32 I=0;I<Current->Items.Num() && I<Articles.Num();++I)
                if(!Current->Items[I].bScanned && Articles[I]->IsVisible())
                {
                    const FBox B=Articles[I]->Bounds.GetBox();
                    Frame(GetActorTransform().InverseTransformPosition(B.Min));
                    Frame(GetActorTransform().InverseTransformPosition(B.Max));
                }
        Eye-=Look*Back;
    }
    Camera->SetRelativeLocationAndRotation(FMath::VInterpTo(Camera->GetRelativeLocation(),Eye,DeltaSeconds,12.f),
        FMath::RInterpTo(Camera->GetRelativeRotation(),ViewAngle,DeltaSeconds,12.f));
    const bool bRaised=bOperator && (State==ECheckoutState::CardProcessing || (bCompleted && Current->PaymentMethod==ECheckoutPayment::Card));
    TerminalAlpha=FMath::FInterpConstantTo(TerminalAlpha,bRaised?1.f:0.f,DeltaSeconds,4.f);
    const float T=FMath::SmoothStep(0.f,1.f,TerminalAlpha);
    const FRotator Facing=Camera->GetRelativeRotation();
    const double Distance=FMath::Max(52.,6.+14.*Aspect/FMath::Tan(FMath::DegreesToRadians(34.)));
    const FVector Foreground=Camera->GetRelativeLocation()+Facing.RotateVector(FVector(Distance,.25*Distance,1.));
    const FRotator Tilt(-(90.+Facing.Pitch),FMath::UnwindDegrees(Facing.Yaw-180.),0.);
    Terminal->SetRelativeLocationAndRotation(FMath::Lerp(TerminalDock,Foreground,T),Tilt*T);
    Terminal->SetRelativeScale3D(FVector(1.+.25*T));
    RefreshScreens(Current);
}
