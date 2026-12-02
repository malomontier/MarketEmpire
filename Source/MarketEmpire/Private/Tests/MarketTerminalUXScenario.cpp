#if WITH_EDITOR
#include "MarketCharacter.h"
#include "Tests/MarketPlayInteraction.h"
#include "Tests/MarketTerminalFixture.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
using namespace MarketPlayQA;
struct FTerminalPlay
{
    TWeakObjectPtr<AMarketGameMode> GM;
    TWeakObjectPtr<AMarketCharacter> Pawn;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AMarketFixture> Desk;
    struct FStep { FString Name; TFunction<bool()> Try; };
    TArray<FStep> Steps;
    int32 Current=0;
    double Due=0,Deadline=0;
    int64 Cash=0,Orders=0;
    bool bLevelTwo=false;
    TSharedPtr<SWidget> Get(const TCHAR* Tag) const { return Tagged(Pawn->TerminalWidgetForQA(),FName(Tag)); }
    bool Qty(const TCHAR* Tag,int Value) const
    {
        const auto Widget=Get(Tag);
        if(!Widget || Widget->GetType()!=FName(TEXT("STextBlock"))) return false;
        FString Digits;
        for(const TCHAR C:StaticCastSharedPtr<STextBlock>(Widget)->GetText().ToString()) if(FChar::IsDigit(C)) Digits.AppendChar(C);
        return Digits==FString::FromInt(Value);
    }
    void Add(FString Name,TFunction<bool()> Action) { Steps.Add({MoveTemp(Name),MoveTemp(Action)}); }
    void Click(const TCHAR* Tag) { Add(Tag,[this,Tag](){return ClickWidget(Get(Tag));}); }
    void Tap(FKey K) { Add(K.ToString(),[K](){Key(K);return true;}); }
    void Inspect(const TCHAR* File) { Add(File,[File](){Screenshot(File);return true;}); }
    void Aim(bool bScreen)
    {
        const auto Pose=Desk->GetActorTransform();
        Pawn->SetActorLocation(Pose.TransformPosition(FVector(-155.,0.,89.)),false,nullptr,ETeleportType::TeleportPhysics);
        const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
        const FVector Point=bScreen?Desk->MonitorCenter():Pose.TransformPosition(FVector(0,45,75));
        if(Camera) PC->SetControlRotation((Point-Camera->GetComponentLocation()).Rotation());
    }
    void Interact(bool bScreen)
    {
        Add(bScreen?TEXT("Viser l’écran"):TEXT("Viser le bureau"),[this,bScreen](){Aim(bScreen);return true;});
        Add(TEXT("Appuyer sur E"),[this,bScreen]()
        {
            if(Pawn->FocusedFixture()!=Desk.Get() || Pawn->IsAimingAtMonitor(*Desk)!=bScreen) return false;
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E,IE_Pressed,1.f,-1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
            return true;
        });
        Add(TEXT("Relâcher E"),[this]()
        {
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E,IE_Released,0.f,-1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
            return true;
        });
    }
    void Build()
    {
        Interact(false);
        Add(TEXT("Bureau sans interaction écran"),[this](){return !Pawn->IsTerminalOpen() && !PC->IsMoveInputIgnored();});
        Interact(true);
        Add(TEXT("Vue rapprochée et contrôles bloqués"),[this]()
        {
            if(!Pawn->IsTerminalOpen() || PC->GetViewTarget()==Pawn.Get() || !PC->IsMoveInputIgnored() ||
                !PC->IsLookInputIgnored() || !PC->bShowMouseCursor || !Get(TEXT("Terminal.Card.0"))) return false;
            const auto* Camera=PC->PlayerCameraManager.Get();
            if(!Camera) return false;
            const FVector Delta=Desk->MonitorCenter()-Camera->GetCameraLocation();
            return Delta.Size()<120. && FVector::DotProduct(Delta.GetSafeNormal(),Camera->GetCameraRotation().Vector())>.98;
        });
        Inspect(TEXT("TerminalUX-Catalogue"));
        Click(TEXT("Terminal.Management"));
        Add(TEXT("État de la licence"),[this]()
        {
            const auto Buy=Get(TEXT("Terminal.License.Buy"));
            return bLevelTwo?(Buy && Buy->IsEnabled()):(!Buy || !Buy->IsEnabled());
        });
        Inspect(bLevelTwo?TEXT("TerminalUX-Licence-Achetable"):TEXT("TerminalUX-Licence-Verrouillee"));
        if(bLevelTwo)
        {
            Click(TEXT("Terminal.License.Buy"));
            Add(TEXT("Achat maitrise et sauvegarde"),[this](){return GM->Economy().Get().ExpansionLicensePaid &&
                GM->Economy().Get().Cash==Cash-Market::Ledger::ExpansionPrice && FMarketTerminalFixture::SaveIsCurrent(*GM);});
            Inspect(TEXT("TerminalUX-Licence-Acquise"));
        }
        Click(TEXT("Terminal.Market"));
        Click(TEXT("Terminal.Filter.Freezer"));
        Add(TEXT("Aucun produit surgelé dans le catalogue"),[this]()
        {
            for(auto SKU:Market::Catalog)
                if(Get(*FString::Printf(TEXT("Terminal.Card.%d"),int(SKU)))) return false;
            return true;
        });
        Click(TEXT("Terminal.Filter.Fridge"));
        Add(TEXT("Filtre réfrigéré"),[this](){return Get(TEXT("Terminal.Card.1")) && !Get(TEXT("Terminal.Card.0"));});
        Click(TEXT("Terminal.Filter.All"));
        Click(TEXT("Terminal.Search"));
        Add(TEXT("Saisie de recherche distincte des raccourcis"),[this]()
        {
            auto& Slate=FSlateApplication::Get();
            for(const TCHAR C:FString(TEXT("cola")))
                Slate.ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),0u,false));
            return true;
        });
        Add(TEXT("Résultat de recherche"),[this](){return Get(TEXT("Terminal.Card.1")) && !Get(TEXT("Terminal.Card.0"));});
        Click(TEXT("Terminal.Desktop"));
        Inspect(TEXT("TerminalUX-Bureau"));
        Click(TEXT("Terminal.Management"));
        Click(TEXT("Terminal.Task.Market"));
        Click(TEXT("Terminal.Products"));
        // Reset the query through its normal edit control before testing the cart.
        Click(TEXT("Terminal.Search"));
        Add(TEXT("Effacer recherche"),[]()
        {
            for(int I=0;I<5;++I) Key(EKeys::BackSpace);
            return true;
        });
        Click(TEXT("Terminal.Filter.All"));
        Tap(EKeys::E);
        Add(TEXT("Raccourci suivant : mobilier"),[this](){return Get(TEXT("Terminal.Furniture.Add.0")).IsValid();});
        if(bLevelTwo) Click(TEXT("Terminal.Furniture.Add.0"));
        Tap(EKeys::Q);
        Add(TEXT("Raccourci précédent : produits"),[this](){return Get(TEXT("Terminal.Card.0")).IsValid();});
        if(bLevelTwo)
        {
            Click(TEXT("Terminal.Add.7"));
            Add(TEXT("Deux catégories dans une commande"),[this](){return Qty(TEXT("Terminal.Cart.Quantity.7"),1) &&
                Qty(TEXT("Terminal.Cart.Furniture.Quantity.0"),1);});
            Inspect(TEXT("TerminalUX-Panier-Mixte"));
        }
        else
        {
            Click(TEXT("Terminal.QtyPlus.0"));
            Add(TEXT("Sélection de deux cartons"),[this](){return Qty(TEXT("Terminal.Quantity.0"),2);});
            Tap(EKeys::A);
            Add(TEXT("Le tiroir reprend la quantité sélectionnée"),[this](){return Qty(TEXT("Terminal.Cart.Quantity.0"),2);});
            for(int I=0;I<8;++I) Click(TEXT("Terminal.Cart.Plus.0"));
            Add(TEXT("Limite et commande désactivée"),[this]()
            {
                const auto Submit=Get(TEXT("Terminal.Cart.Submit"));
                return Qty(TEXT("Terminal.Cart.Quantity.0"),10) && Submit && !Submit->IsEnabled() && GM->Economy().Get().Cash==Cash;
            });
            Inspect(TEXT("TerminalUX-Panier-Plein"));
            Click(TEXT("Terminal.Cart.Remove.0"));
            Click(TEXT("Terminal.Add.1"));
            Add(TEXT("Panier ramené à une référence"),[this](){return Qty(TEXT("Terminal.Cart.Quantity.1"),1);});
        }
        Tap(EKeys::SpaceBar);
        Add(TEXT("Livraison, solde, sauvegarde"),[this]()
        {
            const auto& L=GM->Economy();
            const auto SKU=bLevelTwo?Market::Product::EauSourcePack6:Market::Product::Cola;
            const int64 Debited=L.OrderCost(SKU)+GM->DeliveryFeePerCarton()*(bLevelTwo?2:1)+
                (bLevelTwo?Market::Ledger::ExpansionPrice+Market::FurniturePrice(Market::Furniture::Shelf):0);
            return L.Get().Orders==Orders+1 && L.PendingCartons()==1 && L.Get().PendingProduct==SKU &&
                L.PendingFurniture()==std::size_t(bLevelTwo) && L.Get().Cash==Cash-Debited && FMarketTerminalFixture::SaveIsCurrent(*GM);
        });
        Tap(EKeys::Escape);
        Add(TEXT("Retour au jeu en vue subjective"),[this]()
        {
            return !Pawn->IsTerminalOpen() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() &&
                !PC->bShowMouseCursor && PC->GetViewTarget()==Pawn.Get();
        });
    }
    bool Tick(float)
    {
        if(!GM.IsValid() || !Pawn.IsValid() || !PC.IsValid() || !Desk.IsValid()) return false;
        const double Now=FPlatformTime::Seconds();
        if(Now<Due) return true;
        const auto& Step=Steps[Current];
        if(!Step.Try())
        {
            if(Now<Deadline) return true;
            Screenshot(TEXT("TerminalUX-Echec"));
            UE_LOG(LogTemp,Error,TEXT("MARKET_TERMINAL_UX_FAIL step=%d %s"),Current,*Step.Name);
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("MARKET_TERMINAL_UX_STEP %d %s"),Current,*Step.Name);
        if(++Current==Steps.Num())
        {
            UE_LOG(LogTemp,Display,TEXT("MARKET_TERMINAL_UX_PASS level2=%d cash=%lld parcels=%d"),int(bLevelTwo),
                int64(GM->Economy().Get().Cash),int(GM->Economy().PendingParcels()));
            return false;
        }
        Due=Now+.28; Deadline=Due+8.;
        return true;
    }
};
TWeakPtr<FTerminalPlay> RunningTerminal;
void StartTerminalUX(const TArray<FString>& Args,UWorld* W)
{
    FString Suffix;
    if(!W || (W->WorldType!=EWorldType::PIE && W->WorldType!=EWorldType::Game) || RunningTerminal.IsValid() ||
        !FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) || !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA")) ||
        !FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) || !Suffix.StartsWith(TEXT("ReassortQA")) ||
        !FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA"))) return;
    auto* Mode=W->GetAuthGameMode<AMarketGameMode>();
    auto* PC=W->GetFirstPlayerController();
    auto* P=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
    if(!Mode || !Mode->IsStore() || !Mode->TransactionsAllowed() || !P || Mode->Economy().Get().Orders || Mode->Economy().PendingParcels())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_TERMINAL_UX_FAIL partie isolée neuve requise")); return;
    }
    auto Run=MakeShared<FTerminalPlay>();
    Run->bLevelTwo=Args.Contains(TEXT("Level2"));
    Run->GM=Mode; Run->PC=PC; Run->Pawn=P;
    for(TActorIterator<AMarketFixture> It(W);It;++It) if(It->Station()==EMarketStation::Order) Run->Desk=*It;
    if(!Run->Desk.IsValid() || (Run->bLevelTwo && !FMarketTerminalFixture::AdvanceToLevelTwo(*Mode,true)))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_TERMINAL_UX_FAIL préparation du niveau ou du terminal")); return;
    }
    Run->Cash=Mode->Economy().Get().Cash; Run->Orders=Mode->Economy().Get().Orders;
    Run->Deadline=FPlatformTime::Seconds()+10.;
    Run->Build();
    RunningTerminal=Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Delta){return Run->Tick(Delta);}),.05f);
    UE_LOG(LogTemp,Display,TEXT("MARKET_TERMINAL_UX_START level=%lld"),int64(Mode->Economy().ShopLevel()));
}
FAutoConsoleCommandWithWorldAndArgs TerminalUXCommand(TEXT("Market.QA.TerminalUX"),TEXT("Recette du terminal isolé [Level2]"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartTerminalUX));
}
#endif
