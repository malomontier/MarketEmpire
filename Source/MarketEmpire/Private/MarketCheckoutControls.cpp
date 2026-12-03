#include "MarketCharacter.h"
#include "MarketCheckoutCounter.h"
#include "MarketFixture.h"
#include "MarketGameMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"

namespace
{
class SCheckoutControls final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCheckoutControls) {}
        SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Controller)
        SLATE_ARGUMENT(TWeakObjectPtr<AMarketCheckoutCounter>, Counter)
        SLATE_EVENT(FSimpleDelegate, Exit)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Controller=Args._Controller;
        Counter=Args._Counter;
        Exit=Args._Exit;
        ChildSlot.HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(18,0,18,62)
        [
            SNew(SButton).IsFocusable(false).ContentPadding(FMargin(16,7))
            .Text(FText::FromString(TEXT("Valider le rendu")))
            .Visibility_Lambda([this]()
            {
                const auto* Fixture=Counter.IsValid()?Cast<AMarketFixture>(Counter->GetParentActor()):nullptr;
                const auto* GM=Fixture?Fixture->GetWorld()->GetAuthGameMode<AMarketGameMode>():nullptr;
                const auto* Session=GM?GM->CheckoutSession(*Fixture):nullptr;
                return Session && Session->State==ECheckoutState::CashChange?EVisibility::Visible:EVisibility::Collapsed;
            })
            .OnClicked_Lambda([this]()
            {
                if(Counter.IsValid()) Counter->HandleKey(EKeys::SpaceBar);
                return FReply::Handled();
            })
        ];
        SetCanTick(false);
    }

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event) override
    {
        if(Event.GetKey()==EKeys::Escape)
            Exit.ExecuteIfBound();
        else if(Counter.IsValid() && (!Event.IsRepeat() || Event.GetKey()==EKeys::BackSpace))
            Counter->HandleKey(Event.GetKey());
        return FReply::Handled();
    }
    virtual FReply OnMouseMove(const FGeometry& Geometry,const FPointerEvent& Event) override
    {
        FVector Origin,Direction;
        if(Ray(Geometry,Event,Origin,Direction)) Counter->HoverAt(Origin,Direction);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event) override
    {
        const FKey Button=Event.GetEffectingButton();
        FVector Origin,Direction;
        if((Button==EKeys::LeftMouseButton || Button==EKeys::RightMouseButton) && Ray(Geometry,Event,Origin,Direction))
            Counter->ClickAt(Origin,Direction,Button==EKeys::RightMouseButton);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry,const FPointerEvent& Event) override
    {
        return OnMouseButtonDown(Geometry,Event);
    }
private:
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<AMarketCheckoutCounter> Counter;
    FSimpleDelegate Exit;
    bool Ray(const FGeometry& Geometry,const FPointerEvent& Event,FVector& Origin,FVector& Direction) const
    {
        if(!Controller.IsValid() || !Counter.IsValid()) return false;
        const FVector2D Size=Geometry.GetLocalSize();
        if(Size.X<=0. || Size.Y<=0.) return false;
        const FVector2D UV=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())/Size;
        int32 Width,Height;
        Controller->GetViewportSize(Width,Height);
        return Controller->DeprojectScreenPositionToWorld(UV.X*Width,UV.Y*Height,Origin,Direction);
    }
};
}

AMarketCheckoutCounter* AMarketCharacter::ActiveCounter() const
{
    const auto* Fixture=OperatedFixture.Get();
    return Fixture?Fixture->CheckoutCounter():nullptr;
}

bool AMarketCharacter::IsOperatingCheckout(const AMarketFixture* At) const
{
    return CheckoutInput.IsValid() && (!At || OperatedFixture.Get()==At);
}

void AMarketCharacter::OpenCheckout(const AMarketFixture& Fixture)
{
    auto* PC=Cast<APlayerController>(GetController());
    auto* Viewport=GetWorld()->GetGameViewport();
    auto* Counter=Fixture.CheckoutCounter();
    if(!PC || !Viewport || !Counter || CheckoutInput || PricePanel || TerminalPanel || IsMovingFurniture() || HeldFurniture.IsValid()) return;
    OperatedFixture=&Fixture;
    ClearPlacement();
    bFillHeld=false;
    GetCharacterMovement()->StopMovementImmediately();
    ConsumeMovementInputVector();
    CarryRoot->SetHiddenInGame(true,true);
    PC->SetIgnoreMoveInput(true);
    PC->SetIgnoreLookInput(true);
    PC->SetViewTargetWithBlend(Counter,.25f,VTBlend_Cubic,0.f,true);
    Counter->SetOperator(true);
    CheckoutInput=SNew(SCheckoutControls).Controller(PC).Counter(Counter)
        .Exit(FSimpleDelegate::CreateUObject(this,&AMarketCharacter::CloseCheckout));
    Viewport->AddViewportWidgetContent(CheckoutInput.ToSharedRef(),95);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(CheckoutInput);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
    PC->bShowMouseCursor=true;
    int32 Width,Height;
    PC->GetViewportSize(Width,Height);
    PC->SetMouseLocation(Width/2,Height/2);
}

void AMarketCharacter::CloseCheckout()
{
    if(!CheckoutInput) return;
    if(auto* Counter=ActiveCounter()) Counter->SetOperator(false);
    if(auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(CheckoutInput.ToSharedRef());
    CheckoutInput.Reset();
    OperatedFixture.Reset();
    CarryRoot->SetHiddenInGame(false,true);
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        PC->SetViewTargetWithBlend(this,.25f,VTBlend_Cubic,0.f,true);
        PC->SetIgnoreMoveInput(false);
        PC->SetIgnoreLookInput(false);
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor=false;
    }
}
