#if WITH_EDITOR
#include "MarketCharacter.h"
#include "MarketFixture.h"
#include "MarketGameInstance.h"
#include "MarketGameMode.h"
#include "MarketHUD.h"
#include "Camera/CameraComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
enum class EResumeStep { ShowMenu, PressEnter, ReleaseEnter, Travel, CaptureStore, Finish };
void CaptureResume(const TCHAR* Filename)
{
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),Filename),true,false,false,FIntRect(),true);
}

void StartLogisticsResume(const TArray<FString>&,UWorld* Menu)
{
    FString Suffix;
    if(!Menu || Menu->WorldType!=EWorldType::Game || !Menu->GetMapName().EndsWith(TEXT("MainMenuV02")) ||
        !FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) ||
        !FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) || !Suffix.StartsWith(TEXT("ReassortQA")) ||
        !FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA")))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL MainMenuV02 et répertoire ReassortQA isolé requis"));
        return;
    }
    const auto* MenuMode=Menu->GetAuthGameMode<AMarketGameMode>();
    auto* Instance=Cast<UMarketGameInstance>(Menu->GetGameInstance());
    if(!MenuMode || !MenuMode->IsMenu() || !MenuMode->HasSave() || !Instance)
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL aucune sauvegarde accessible au menu"));
        return;
    }
    const bool bCapture=FParse::Param(FCommandLine::Get(),TEXT("MarketResumeCapture"));
    const double Start=FPlatformTime::Seconds();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([
        Session=TWeakObjectPtr<UMarketGameInstance>(Instance),InitialWorld=TWeakObjectPtr<UWorld>(Menu),bCapture,Start,
        Step=EResumeStep::ShowMenu,LastStep=Start](float) mutable
    {
        const double Now=FPlatformTime::Seconds();
        if(!Session.IsValid() || Now-Start>120.)
        {
            UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL délai de reprise dépassé"));
            return false;
        }
        UWorld* W=Session->GetWorld();
        if(!W || !W->HasBegunPlay()) return true;
        auto* PC=W->GetFirstPlayerController();
        if(!PC || !Cast<AMarketCharacter>(PC->GetPawn()) || !Cast<AMarketHUD>(PC->GetHUD())) return true;
        if(W==InitialWorld.Get())
        {
            if(Step==EResumeStep::ShowMenu)
            {
                if(W->GetTimeSeconds()<.8f) return true;
                if(bCapture) CaptureResume(TEXT("Logistique-Reprise-Menu.png"));
                Step=EResumeStep::PressEnter;
                LastStep=Now;
                return true;
            }
            if(Now-LastStep<.3 || (bCapture && FScreenshotRequest::IsScreenshotRequested())) return true;
            if(Step==EResumeStep::PressEnter || Step==EResumeStep::ReleaseEnter)
            {
                const bool bPress=Step==EResumeStep::PressEnter;
                PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter,bPress?IE_Pressed:IE_Released,bPress?1.f:0.f,
                    -1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
                Step=bPress?EResumeStep::ReleaseEnter:EResumeStep::Travel;
                if(bPress) UE_LOG(LogTemp,Display,TEXT("MARKET_REPRISE_MENU Entrée"));
                LastStep=Now;
            }
            return true;
        }
        const auto* Mode=W->GetAuthGameMode<AMarketGameMode>();
        if(!Mode || !W->GetMapName().EndsWith(TEXT("StoreV02"))) return true;
        if(Step==EResumeStep::CaptureStore)
        {
            if(Now-LastStep<.6) return true;
            CaptureResume(TEXT("Logistique-Reprise-Magasin.png"));
            Step=EResumeStep::Finish;
            return true;
        }
        if(Step==EResumeStep::Finish)
        {
            if(FScreenshotRequest::IsScreenshotRequested()) return true;
            UE_LOG(LogTemp,Display,TEXT("MARKET_REPRISE_PASS"));
            return false;
        }
        const auto SKU=Market::Product::Cereals;
        const auto& L=Mode->Economy();
        const auto& S=L.Get();
        const int64 Cash=L.GetRules().InitialCash-L.OrderCost(SKU)-Mode->DeliveryFeePerCarton();
        if(FParse::Param(FCommandLine::Get(),TEXT("MarketCheckoutResume")))
        {
            const int64 Sale=L.DefaultPrice(SKU);
            if(!Mode->TransactionsAllowed() || S.Cash!=Cash+Sale || S.GrossSales!=Sale || S.Sold!=1 ||
                S.CheckoutReceipts!=1 || S.Shelf!=0 || S.Carried!=L.GetRules().PackSize-1 || Mode->QueueCount())
            {
                UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL état du ticket, du solde ou du stock après reprise"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("MARKET_CHECKOUT_RESUME_PASS sold=1 receipts=1 cash=%lld carried=%lld"),S.Cash,S.Carried);
            }
            return false;
        }
        const int64 Price=L.DefaultPrice(SKU)+15;
        const bool bOwnership=S.Reserve==Market::ReserveStock{} && !L.HasCartonInHands() && !L.GroundCartons() &&
            !L.PendingCartons() && S.Orders==1 && S.Sold==0 && S.Shelf==12;
        AMarketFixture* Shelf=nullptr;
        for(TActorIterator<AMarketFixture> It(W);It;++It)
            if(It->Station()==EMarketStation::Shelf) { Shelf=*It; break; }
        constexpr int32 Slot=2*Market::Lanes;
        auto* Tag=Shelf?FindObjectFast<UTextRenderComponent>(Shelf,*FString::Printf(TEXT("ShelfPrice_%02d"),Slot)):nullptr;
        const auto Assigned=Shelf?Mode->ProductAt(*Shelf,Slot):TOptional<Market::Product>{};
        const bool bShelf=Shelf && !Shelf->IsFurniturePacked() && FVector::Dist2D(Shelf->GetActorLocation(),FVector(330.,225.,0.))<5. &&
            Assigned.IsSet() && Assigned.GetValue()==SKU && Tag && Tag->IsVisible() &&
            Tag->Text.ToString().Contains(FString::Printf(TEXT("%lld,%02lld EUR"),Price/100,Price%100));
        if((Step!=EResumeStep::ReleaseEnter && Step!=EResumeStep::Travel) || !Session->bStartedFromMenu || !Session->bContinueSession || !Mode->TransactionsAllowed() ||
            !bOwnership || !bShelf || S.Cash!=Cash || L.ShelfCount(SKU)!=12 || Mode->DisplayedStock(SKU)!=12 || L.Price(SKU)!=Price)
        {
            UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL cash=%lld stock=%lld prix=%lld réserve=%d meuble=%d message=%s"),
                S.Cash,S.Shelf,L.Price(SKU),int(bOwnership),int(bShelf),*Mode->Message());
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("MARKET_REPRISE_STOCK cash=%lld stock=%lld prix=%lld meuble=%s"),S.Cash,S.Shelf,Price,*Shelf->GetActorLocation().ToString());
        if(!bCapture) { UE_LOG(LogTemp,Display,TEXT("MARKET_REPRISE_PASS")); return false; }
        APawn* Pawn=PC->GetPawn();
        if(!Pawn) { UE_LOG(LogTemp,Error,TEXT("MARKET_REPRISE_FAIL personnage introuvable")); return false; }
        const auto Pose=Shelf->GetActorTransform();
        const FVector Stand=Pose.TransformPosition(FVector(-150.,-32.,0.));
        Pawn->SetActorLocation(FVector(Stand.X,Stand.Y,Pawn->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        if(const auto* Cam=Pawn->FindComponentByClass<UCameraComponent>())
            PC->SetControlRotation((Tag->GetComponentLocation()+FVector(0,0,15.)-Cam->GetComponentLocation()).Rotation());
        Step=EResumeStep::CaptureStore;
        LastStep=Now;
        return true;
    }),.05f);
}
FAutoConsoleCommandWithWorldAndArgs LogisticsResumeCommand(TEXT("Market.QA.RepriseLogistique"),
    TEXT("Reprendre la sauvegarde logistique depuis le menu isolé. -MarketResumeCapture ajoute deux captures."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartLogisticsResume));
}
#endif
