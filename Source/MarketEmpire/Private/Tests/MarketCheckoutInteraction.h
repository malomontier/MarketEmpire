#pragma once
#if WITH_EDITOR
#include "MarketCharacter.h"
#include "MarketCheckoutCounter.h"
#include "MarketCheckoutSession.h"
#include "MarketGameMode.h"
#include "Tests/MarketPlayInteraction.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

struct FMarketCheckoutInteraction
{
    uint64 Ticket=0;
    bool bPhotographed=false;
    bool bCorrected=false;
    bool bResumed=false;
    bool bErrorShown=false;
    bool bOfferCaptured=false;
    static void Photograph(const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("MarketCheckoutProfile"))) MarketPlayQA::Screenshot(Name);
    }

    static bool Click(AMarketCharacter& Player,APlayerController& PC,const FVector& WorldPoint,FKey Button=EKeys::LeftMouseButton)
    {
        const auto Widget=Player.CheckoutWidgetForQA();
        if(!Widget) return false;
        FVector2D Pixel;
        int32 Width,Height;
        PC.GetViewportSize(Width,Height);
        if(!PC.ProjectWorldLocationToScreen(WorldPoint,Pixel) || Width<=0 || Height<=0 ||
            Pixel.X<0 || Pixel.X>=Width || Pixel.Y<0 || Pixel.Y>=Height) return false;
        auto& Slate=FSlateApplication::Get();
        FWidgetPath Path;
        if(!Slate.GeneratePathToWidgetUnchecked(Widget.ToSharedRef(),Path)) return false;
        const auto& Geometry=Widget->GetCachedGeometry();
        const FVector2D At=Geometry.LocalToAbsolute(Geometry.GetLocalSize()*(Pixel/FVector2D(Width,Height)));
        const auto Hit=Slate.LocateWindowUnderMouse(At,{Path.GetWindow()});
        if(!Hit.IsValid() || !Hit.ContainsWidget(Widget.Get())) return false;
        const FModifierKeysState Mods;
        const TSet<FKey> Held{Button},Released;
        Slate.RoutePointerMoveEvent(Hit,FPointerEvent(0,At,At,Released,EKeys::Invalid,0,Mods),false);
        Slate.RoutePointerDownEvent(Hit,FPointerEvent(0,At,At,Held,Button,0,Mods));
        Slate.RoutePointerUpEvent(Hit,FPointerEvent(0,At,At,Released,Button,0,Mods));
        return true;
    }

    bool Drive(AMarketGameMode& GM,AMarketFixture& Fixture,AMarketCharacter& Player,APlayerController& PC)
    {
        const auto* Session=GM.CheckoutSession(Fixture);
        auto* Counter=Player.ActiveCounter();
        if(!Counter || !Session || PC.GetViewTarget()!=Counter) return true;
        if(Ticket!=Session->CustomerId) { *this={}; Ticket=Session->CustomerId; }
        switch(Session->State)
        {
            case ECheckoutState::Scanning:
                if(!bPhotographed)
                {
                    Photograph(TEXT("Caisse-Tapis"));
                    bPhotographed=true;
                    break;
                }
                for(int32 I=0;I<Session->Items.Num();++I)
                    if(!Session->Items[I].bScanned) return Click(Player,PC,Counter->ArticleTarget(I));
                break;
            case ECheckoutState::PaymentSelection:
                if(!bOfferCaptured)
                {
                    Photograph(TEXT("Caisse-Paiement-Presente"));
                    bOfferCaptured=true;
                    return true;
                }
                if(!bResumed)
                {
                    MarketPlayQA::Key(EKeys::Escape);
                    bResumed=true;
                    return !Player.IsOperatingCheckout();
                }
                return Click(Player,PC,Counter->OfferTarget());
            case ECheckoutState::CardProcessing:
            {
                if(!bErrorShown)
                {
                    if(!Click(Player,PC,Counter->KeyTarget(0))) return false;
                    MarketPlayQA::Key(EKeys::Enter);
                    if(Session->State!=ECheckoutState::CardProcessing || !Counter->OperatorMessage().Contains(TEXT("incorrect"))) return false;
                    bErrorShown=true;
                    return true;
                }
                if(!bCorrected)
                {
                    Photograph(TEXT("Caisse-TPE"));
                    bCorrected=true;
                    return true;
                }
                MarketPlayQA::Key(EKeys::BackSpace);
                const FString Amount=FString::Printf(TEXT("%d.%02d"),Session->TotalCents/100,Session->TotalCents%100);
                static const FKey Digits[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,
                    EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
                for(const TCHAR C:Amount)
                    MarketPlayQA::Key(C=='.'?EKeys::Decimal:Digits[C-'0']);
                MarketPlayQA::Key(EKeys::Enter);
                return true;
            }
            case ECheckoutState::CashChange:
            {
                if(!bErrorShown)
                {
                    if(!Click(Player,PC,Counter->DrawerTarget(0))) return false;
                    MarketPlayQA::Key(EKeys::SpaceBar);
                    if(Session->State!=ECheckoutState::CashChange || Session->ComposedChangeCents!=5000 ||
                        !Counter->OperatorMessage().Contains(TEXT("incorrect"))) return false;
                    bErrorShown=true;
                    return true;
                }
                if(!bCorrected)
                {
                    Photograph(TEXT("Caisse-Tiroir"));
                    bCorrected=true;
                    return true;
                }
                if(Session->ComposedChangeCents>Session->RequiredChangeCents)
                    return Click(Player,PC,Counter->DrawerTarget(0),EKeys::RightMouseButton) && Session->ComposedChangeCents==0;
                constexpr int32 Faces[]={5000,2000,1000,500,100,50,25,10,5,1};
                const int32 Missing=Session->RequiredChangeCents-Session->ComposedChangeCents;
                for(int32 I=0;I<UE_ARRAY_COUNT(Faces);++I)
                    if(Faces[I]<=Missing) return Click(Player,PC,Counter->DrawerTarget(I));
                MarketPlayQA::Key(EKeys::SpaceBar);
                return true;
            }
            default: break;
        }
        return true;
    }
};
#endif
