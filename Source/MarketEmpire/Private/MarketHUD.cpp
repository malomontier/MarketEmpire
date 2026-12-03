#include "MarketHUD.h"
#include "MarketGameMode.h"
#include "MarketCharacter.h"
#include "MarketCheckoutCounter.h"
#include "MarketCheckoutSession.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace MarketHUDStyle
{
const FLinearColor Ink(.018f,.035f,.032f,.94f), Panel(.048f,.083f,.071f,.94f), Paper(.96f,.96f,.93f,1.f), Mint(.54f,.85f,.63f,1.f), Dim(.65f,.73f,.69f,1.f), Amber(.98f,.71f,.38f,1.f);
struct FMenuRect { float X,Y,W,H; bool Contains(float PX,float PY) const {return PX>=X&&PX<=X+W&&PY>=Y&&PY<=Y+H;} };
FMenuRect MenuRect(float W,float H,int32 Index)
{
    const float Scale=FMath::Clamp(H/1080.f,.65f,1.4f);
    return {W*.07f,H*.43f+Index*64.f*Scale,FMath::Min(W*.36f,430.f*Scale),52.f*Scale};
}
FString Euros(double Cents)
{
    const int64 N=FMath::Max<int64>(0,FMath::RoundToInt64(Cents));
    return FString::Printf(TEXT("%lld,%02lld €"),static_cast<long long>(N/100),static_cast<long long>(N%100));
}
}
void AMarketHUD::RequestNewGame()
{
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(!GM||!GM->IsMenu()) return;
    if(GM->HasSave()&&!bConfirmNew) {bConfirmNew=true;return;}
    GM->StartSession(false);
}
void AMarketHUD::ClickMenu()
{
    using namespace MarketHUDStyle;
    auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>(); auto* PC=GetOwningPlayerController();
    if(!GM||!GM->IsMenu()||!PC) return;
    int32 W=0,H=0; float X=0,Y=0; PC->GetViewportSize(W,H);
    if(!PC->GetMousePosition(X,Y)||W<=0||H<=0) return;
    if(MenuRect(W,H,0).Contains(X,Y))
    {
        RequestNewGame();
    }
    else if(MenuRect(W,H,1).Contains(X,Y)) {bConfirmNew=false;GM->StartSession(true);}
    else if(MenuRect(W,H,2).Contains(X,Y)) GM->Quit();
    else bConfirmNew=false;
}
void AMarketHUD::DrawHUD()
{
    using namespace MarketHUDStyle;
    Super::DrawHUD();
    if(!Canvas) return;
    const auto* GM=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(!GM) return;
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float Scale=FMath::Clamp(H/1080.f,.65f,1.4f);
    if(GM->IsMenu())
    {
        DrawRect(FLinearColor(.015f,.025f,.022f,.76f),0,0,W*.49f,H);
        DrawRect(Mint,W*.07f,H*.165f,58*Scale,3*Scale);
        DrawText(TEXT("MARKET"),Paper,W*.07f,H*.19f,nullptr,4.2f*Scale);
        DrawText(TEXT("EMPIRE"),Mint,W*.07f,H*.26f,nullptr,4.2f*Scale);
        DrawText(TEXT("Votre commerce. Votre histoire."),Dim,W*.07f,H*.355f,nullptr,1.2f*Scale);
        float X=-1,Y=-1; if(auto* PC=GetOwningPlayerController()) PC->GetMousePosition(X,Y);
        const FString Labels[]={bConfirmNew?TEXT("Confirmer la nouvelle partie"):TEXT("Nouvelle partie"),GM->HasSave()?TEXT("Continuer"):TEXT("Continuer (aucune sauvegarde)"),TEXT("Quitter")};
        for(int32 I=0;I<3;++I)
        {
            const auto R=MenuRect(W,H,I); const bool bDisabled=I==1&&!GM->HasSave(); const bool bHover=R.Contains(X,Y)&&!bDisabled;
            DrawRect(bHover?FLinearColor(.17f,.34f,.23f,.98f):Panel,R.X,R.Y,R.W,R.H);
            DrawRect(bHover?Mint:FLinearColor(.22f,.33f,.28f,1),R.X,R.Y,3*Scale,R.H);
            DrawText(Labels[I],bDisabled?Dim:Paper,R.X+16*Scale,R.Y+15*Scale,nullptr,1.2f*Scale);
        }
        DrawText(TEXT("N : nouvelle partie  •  Entrée : continuer  •  F10 : quitter"),Dim,W*.07f,H*.72f,nullptr,.86f*Scale);
        if(bConfirmNew) DrawText(TEXT("La partie actuelle sera remplacée. Une copie de secours est conservée."),Amber,W*.07f,H*.76f,nullptr,.86f*Scale);
        DrawText(GM->Message(),Mint,W*.07f,H*.81f,nullptr,1.0f*Scale);
        DrawText(TEXT("VERSION DE DÉVELOPPEMENT 0.0.2"),Dim,W*.07f,H*.93f,nullptr,.9f*Scale);
        return;
    }
    if(!GM->IsStore()) return;
    if(const auto* PC=GetOwningPlayerController())
        if(const auto* P=Cast<AMarketCharacter>(PC->GetPawn());P && (P->IsTerminalOpen() || P->IsEditingPrice())) return;
    if(const auto* PC=GetOwningPlayerController())
        if(const auto* Player=Cast<AMarketCharacter>(PC->GetPawn()); Player && Player->IsOperatingCheckout())
        {
            const auto* Counter=Player->ActiveCounter();
            const auto* Fixture=Counter?Cast<AMarketFixture>(Counter->GetParentActor()):nullptr;
            const auto* Session=Fixture?GM->CheckoutSession(*Fixture):nullptr;
            FString Action=TEXT("En attente du prochain client");
            if(Session)
            {
                switch(Session->State)
                {
                    case ECheckoutState::CustomerArriving: Action=TEXT("Le client dépose ses articles"); break;
                    case ECheckoutState::Scanning: Action=TEXT("Cliquez sur un article du tapis pour le scanner"); break;
                    case ECheckoutState::PaymentSelection: Action=Session->PaymentMethod==ECheckoutPayment::Card?
                        TEXT("Cliquez sur la carte du client"):TEXT("Cliquez sur les espèces du client"); break;
                    case ECheckoutState::CardProcessing: Action=TEXT("Saisissez le total sur le TPE   ·   Entrée pour valider"); break;
                    case ECheckoutState::CashChange: Action=TEXT("Clic gauche pour ajouter   ·   Clic droit pour retirer   ·   Espace pour rendre"); break;
                    case ECheckoutState::Completed: Action=TEXT("Paiement approuvé"); break;
                    default: break;
                }
            }
            DrawRect(Ink,0,H-48*Scale,W,48*Scale);
            DrawText(Action,Paper,20*Scale,H-34*Scale,nullptr,1.08f*Scale);
            DrawText(TEXT("Échap   Quitter le poste"),Dim,W-174*Scale,H-34*Scale,nullptr,.94f*Scale);
            return;
        }
    const auto& S=GM->Economy().Get();
    if(VisibleCash<0) VisibleCash=static_cast<double>(S.Cash);
    const float Delta=FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.1f);
    VisibleCash=FMath::Lerp(VisibleCash,static_cast<double>(S.Cash),static_cast<double>(FMath::Min(1.f,Delta*9.f)));
    if(FMath::Abs(VisibleCash-static_cast<double>(S.Cash))<.5) VisibleCash=static_cast<double>(S.Cash);
    const float X=24*Scale,Y=24*Scale,Width=420*Scale,Height=181*Scale;
    DrawRect(Ink,X,Y,Width,Height);
    DrawRect(Mint,X,Y,Width,3*Scale);
    DrawText(FString::Printf(TEXT("NIVEAU %lld   ·   %s"),GM->Economy().ShopLevel(),*GM->TerminalClock().ToString()),
        Dim,X+16*Scale,Y+13*Scale,nullptr,.88f*Scale);
    DrawText(Euros(VisibleCash),Paper,X+16*Scale,Y+36*Scale,nullptr,2.4f*Scale);
    DrawText(GM->StoreOpen()?TEXT("OUVERT"):TEXT("FERMÉ"),GM->StoreOpen()?Mint:Amber,X+Width-100*Scale,Y+45*Scale,nullptr,1.05f*Scale);
    DrawText(FString::Printf(TEXT("Rayon : %d articles   •   Réservés : %d"),int32(S.Shelf),int32(S.Shelf)-GM->AvailableStock()),Paper,X+16*Scale,Y+86*Scale,nullptr,1.08f*Scale);
    DrawText(FString::Printf(TEXT("Carton : %d   |   Au sol : %d carton(s)   |   Palette : %d   |   Ventes : %d"),int32(S.Carried),int32(GM->Economy().GroundCartons()),int32(GM->Economy().PendingParcels()),int32(S.Sold)),Dim,X+16*Scale,Y+115*Scale,nullptr,.94f*Scale);
    DrawText(FString::Printf(TEXT("Clients %d   ·   En caisse %d   ·   Réputation %lld/100"),GM->ActiveCustomers(),GM->QueueCount(),S.Reputation),Mint,X+16*Scale,Y+145*Scale,nullptr,1.0f*Scale);
    const float OW=320*Scale,OX=W-OW-24*Scale;
    DrawRect(Panel,OX,Y,OW,105*Scale);
    DrawText(TEXT("OBJECTIF DU JOUR"),Dim,OX+14*Scale,Y+13*Scale,nullptr,.86f*Scale);
    FString Objective;
    if(S.Upgraded) Objective=TEXT("Rayon agrandi : développez vos ventes.");
    else if(S.Carried) Objective=TEXT("Remplissez le rayon épicerie.");
    else if(S.Pending) Objective=TEXT("Récupérez votre livraison.");
    else if(GM->QueueCount()||S.Shelf) Objective=TEXT("Servez les clients à la caisse.");
    else if(S.Sold>=12) Objective=TEXT("Achetez l'agrandissement du rayon.");
    else Objective=TEXT("Commandez un carton de marchandises.");
    DrawText(Objective,Paper,OX+14*Scale,Y+37*Scale,nullptr,.86f*Scale);
    DrawRect(FLinearColor(.15f,.23f,.19f,1),OX+14*Scale,Y+72*Scale,OW-28*Scale,6*Scale);
    const float Progress=S.Upgraded?1.f:FMath::Clamp(static_cast<float>(S.Sold)/12.f,0.f,1.f);
    DrawRect(Mint,OX+14*Scale,Y+72*Scale,(OW-28*Scale)*Progress,6*Scale);
    DrawRect(Paper,W*.5f-1.5f,H*.5f-1.5f,3,3);
    const float BW=FMath::Min(W-48*Scale,1000*Scale);
    DrawRect(Ink,X,H-95*Scale,BW,71*Scale);
    DrawText(GM->Message(),GM->TransactionsAllowed()?Mint:Amber,X+14*Scale,H-83*Scale,nullptr,1.02f*Scale);
    DrawText(TEXT("ZQSD / WASD : déplacement   |   E : utiliser   |   C : rabats / G : jeter le carton   |   E au PC : terminal   |   F : portes froides   |   O : magasin   |   F5 : sauvegarder"),Dim,X+14*Scale,H-52*Scale,nullptr,.86f*Scale);
    if(const auto* PC=GetOwningPlayerController())
        if(const auto* P=Cast<AMarketCharacter>(PC->GetPawn()))
        {
            FString Hint;
            if(P->IsMovingFurniture() || P->GetHeldFurniture()) Hint=P->FurniturePlacementHint();
            else if(const auto* Parcel=P->FocusedFixture(); Parcel && GM->IsFurnitureParcel(*Parcel))
                Hint=TEXT("E / clic gauche : saisir le colis de mobilier   ·   X : revendre");
            else if(const int32 Bay=P->FocusedReserveBay(); Bay!=INDEX_NONE) Hint=GM->ReserveHint(Bay);
            else if(P->FocusedRecycleBin()) Hint=TEXT("E / G : recycler le carton vide");
            else if(P->FocusedDroppedCarton()) Hint=TEXT("E  Ramasser le carton");
            else if(const auto* F=P->FocusedFixture())
            {
                if(F->StorageType().IsSet())
                {
                    if(F->IsFurniturePacked()) Hint=TEXT("E / clic : saisir le colis");
                    else if(GM->ProductAt(*F,P->FocusedPriceTag()).IsSet()) Hint=TEXT("E / clic gauche : modifier le prix  |  Suppr si vide");
                    else Hint=P->IsRestocking()?TEXT("E  Interrompre le réassort"):GM->StockTargetHint(*F,P->FocusedShelfSlot());
                    if(!F->IsFurniturePacked() && !GM->Economy().HasCartonInHands())
                        Hint+=TEXT("  |  C emballer · T déplacer");
                }
                else if(F->Station()==EMarketStation::Order && !P->IsAimingAtMonitor(*F)) Hint=TEXT("Visez l’écran du terminal");
                else
                {
                    Hint=GM->StationHint(F->Station(),F);
                    if(F->IsMovableFurniture() && !GM->Economy().HasCartonInHands()) Hint+=TEXT("   ·   T déplacer   ·   C emballer");
                }
            }
            if(!Hint.IsEmpty())
            {
                float TW=0,TH=0; GetTextSize(Hint,TW,TH,nullptr,1.15f*Scale);
                const float HW=FMath::Max(300.f*Scale,TW+42*Scale);
                const float Fit=FMath::Min(1.f,(W-32*Scale)/HW);
                const float HintY=H*.5f+86*Scale;
                DrawRect(Ink,W*.5f-HW*Fit*.5f,HintY,HW*Fit,46*Scale);
                DrawText(Hint,P->IsMovingFurniture()?(P->IsFurniturePreviewValid()?Mint:Amber):Paper,
                    W*.5f-TW*Fit*.5f,HintY+12*Scale,nullptr,1.15f*Scale*Fit);
            }
        }
    if(bDebug)
    {
        DrawRect(Ink,X,Y+Height+12*Scale,Width,90*Scale);
        DrawText(FString::Printf(TEXT("DIAGNOSTIC  /  %.1f FPS"),1.0f/FMath::Max(.0001f,GetWorld()->GetDeltaSeconds())),Amber,X+14*Scale,Y+Height+24*Scale,nullptr,1.0f*Scale);
        DrawText(FString::Printf(TEXT("Stock comptable : %lld  |  File : %d"),static_cast<long long>(S.Shelf),GM->QueueCount()),Dim,X+14*Scale,Y+Height+52*Scale,nullptr,.94f*Scale);
    }
}
