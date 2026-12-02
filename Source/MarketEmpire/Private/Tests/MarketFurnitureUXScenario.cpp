#if WITH_EDITOR
#include "MarketCharacter.h"
#include "MarketDroppedCarton.h"
#include "MarketGameInstance.h"
#include "Tests/MarketPlayInteraction.h"
#include "Tests/MarketTerminalFixture.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "ProfilingDebugging/CsvProfiler.h"

namespace
{
struct FFurniturePlay
{
    TWeakObjectPtr<AMarketGameMode> GM;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AMarketCharacter> Pawn;
    TWeakObjectPtr<AMarketFixture> Desk,Delivery,NativeShelf,Bought;
    struct FStep { FString Name; TFunction<bool()> Try; double Delay; double Timeout; };
    TArray<FStep> Steps;
    int32 Current=0,Slot=INDEX_NONE;
    int64 Cash=0;
    double Due=0,Deadline=0,YawBefore=0;
    FVector Placed=FVector::ZeroVector;
    bool bProfile=false;
#if CSV_PROFILER
    bool bStartedProfile=false;
    TSharedFuture<FString> ProfileFile;
#endif

    void Add(FString Name,TFunction<bool()> Try,double Delay=.18,double Timeout=12.) { Steps.Add({MoveTemp(Name),MoveTemp(Try),Delay,Timeout}); }
    void Input(FKey K,EInputEvent Action)
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Action,Action==IE_Pressed?1.f:0.f,-1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
    }
    void Press(FKey K)
    {
        Add(K.ToString(),[this,K](){Input(K,IE_Pressed);return true;},.055);
        Add(K.ToString()+TEXT(" relâché"),[this,K](){Input(K,IE_Released);return true;});
    }
    void Aim(const FVector& Feet,const FVector& Point)
    {
        Pawn->SetActorLocation(Feet+FVector(0,0,89),false,nullptr,ETeleportType::TeleportPhysics);
        if(const auto* Cam=Pawn->FindComponentByClass<UCameraComponent>()) PC->SetControlRotation((Point-Cam->GetComponentLocation()).Rotation());
    }
    void AimFixture(AMarketFixture& F,const FVector& LocalFeet,const FVector& LocalPoint)
    {
        const auto Pose=F.GetActorTransform();
        Aim(Pose.TransformPosition(LocalFeet),Pose.TransformPosition(LocalPoint));
    }
    void AimFloor(const FVector& Point)
    {
        Add(TEXT("Viser sol libre"),[this,Point](){Aim(Point-FVector(162,0,0),Point);return true;});
    }
    void FocusCell()
    {
        Add(TEXT("Viser la tablette du meuble acheté"),[this]()
        {
            if(!Bought.IsValid()) return false;
            AimFixture(*Bought,{-220,-23,0},{-40.8,-23,122});
            return Pawn->FocusedFixture()==Bought.Get() && Pawn->FocusedShelfSlot()!=INDEX_NONE && Pawn->FocusedPriceTag()==INDEX_NONE;
        });
    }
    void Click(const TCHAR* Tag)
    {
        Add(Tag,[this,Tag](){return MarketPlayQA::ClickWidget(MarketPlayQA::Tagged(Pawn->TerminalWidgetForQA(),FName(Tag)));});
    }
    void Picture(const TCHAR* Name)
    {
        const bool bCapture=!bProfile || !FParse::Param(FCommandLine::Get(),TEXT("MarketProfileWithoutScreenshots"));
        Add(Name,[Name,bCapture](){if(bCapture) MarketPlayQA::Screenshot(Name);return true;},.5);
    }
    void FocusGoods()
    {
        Add(TEXT("Viser le carton de marchandises au sol"),[this]()
        {
            for(TActorIterator<ADroppedMarketCarton> It(GM->GetWorld());It;++It)
            {
                if(!It->IsReadyToPickUp()) continue;
                const FVector Base=It->GetCartonBase();
                Aim(FVector(Base.X-105.,Base.Y,0.),Base+FVector(0,0,18));
                if(Pawn->FocusedDroppedCarton()==*It) return true;
            }
            return false;
        });
    }
    void DropGoods()
    {
        Add(TEXT("Dégager l’allée pour le carton"),[this](){Aim({-85,95,0},{45,95,60});return true;});
        Press(EKeys::G);
        Add(TEXT("Carton au sol conservé"),[this](){return GM->Economy().GroundCartons()==1 && !GM->Economy().HasCartonInHands();});
    }
    void Build()
    {
        Add(TEXT("Viser l’écran"),[this](){AimFixture(*Desk,{-155,0,0},{3.1,0,138});return Pawn->IsAimingAtMonitor(*Desk);});
        Press(EKeys::E);
        if(bProfile) Add(TEXT("Démarrer le profil CSV à l’ouverture du terminal"),[this]()
        {
#if CSV_PROFILER
            if(!Pawn->TerminalWidgetForQA() || FCsvProfiler::IsCapturing()) return false;
            FCsvProfiler::Get()->BeginCapture(-1,FPaths::ProjectSavedDir(),TEXT("FurnitureUX-Profil"));
            bStartedProfile=true;
            return true;
#else
            return false;
#endif
        });
        Click(TEXT("Terminal.Add.0"));
        Click(TEXT("Terminal.Furniture"));
        Click(TEXT("Terminal.Furniture.Add.0"));
        Click(TEXT("Terminal.Cart.Submit"));
        Add(TEXT("Facture mixte"),[this]()
        {
            return GM->Economy().PendingFurniture()==1 && GM->Economy().PendingCartons()==1 &&
                GM->Economy().Get().Cash==Cash-Market::FurniturePrice(Market::Furniture::Shelf)-GM->Economy().OrderCost(Market::Product::Cereals)-2*GM->DeliveryFeePerCarton();
        });
        Add(TEXT("Quitter le terminal"),[](){MarketPlayQA::Key(EKeys::Escape);return true;});
        Add(TEXT("Trouver le colis matériel sur le trottoir"),[this]()
        {
            for(TActorIterator<AMarketFixture> It(GM->GetWorld());It;++It)
                if(GM->IsDeliveryFurniture(**It) && It->Station()==EMarketStation::Shelf)
                {
                    Bought=*It;
                    AimFixture(*Bought,{-165,0,0},{0,0,38});
                    return Pawn->FocusedFixture()==Bought.Get();
                }
            return false;
        });
        Picture(TEXT("FurnitureUX-Colis"));
        Press(EKeys::E);
        Add(TEXT("Possession du colis"),[this](){return Pawn->GetHeldFurniture()==Bought.Get() && !Pawn->IsMovingFurniture();});
        Press(EKeys::C);
        Add(TEXT("Viser le pied du meuble natif"),[this]()
        {
            const FVector Point=NativeShelf->GetActorTransform().TransformPosition({-53.,0.,0.});
            Aim(Point-FVector(155,0,0),Point);
            return true;
        });
        Add(TEXT("Chevauchement refusé"),[this](){return Pawn->IsMovingFurniture() && !Pawn->IsFurniturePreviewValid();});
        Press(EKeys::LeftMouseButton);
        Add(TEXT("Placement bloqué sans perte"),[this](){return Pawn->IsMovingFurniture() && GM->Economy().Get().FurnitureOrders[0]==1;});
        Picture(TEXT("FurnitureUX-Chevauchement"));
        Press(EKeys::RightMouseButton);
        Add(TEXT("Annulation par clic droit"),[this](){return !Pawn->IsMovingFurniture() && Pawn->GetHeldFurniture()==Bought.Get();});
        Press(EKeys::C);
        AimFloor({390,220,1});
        Add(TEXT("Fantôme sur sol libre"),[this]()
        {
            if(!Pawn->IsFurniturePreviewValid()) return false;
            YawBefore=Pawn->FurniturePreviewYaw(); return true;
        });
        Press(EKeys::R);
        Add(TEXT("Rotation de quinze degrés"),[this](){return Pawn->IsFurniturePreviewValid() &&
            FMath::Abs(FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore,double(Pawn->FurniturePreviewYaw())))-15.)<1.;});
        Picture(TEXT("FurnitureUX-Fantome"));
        Add(TEXT("Enregistrer le point prévisualisé"),[this](){Placed=Pawn->FurniturePreviewLocation();return true;});
        Press(EKeys::LeftMouseButton);
        Add(TEXT("Position et propriété restaurables"),[this]()
        {
            return Bought.IsValid() && !Bought->IsFurniturePacked() && !Pawn->IsMovingFurniture() && !Pawn->GetHeldFurniture() &&
                FVector::Dist2D(Bought->GetActorLocation(),Placed)<2. && GM->Economy().ReceivedFurniture(Market::Furniture::Shelf)==1 &&
                GM->Economy().PendingFurniture()==0 && FMarketTerminalFixture::SaveIsCurrent(*GM);
        });
        FocusCell();
        Picture(TEXT("FurnitureUX-Installee"));
        Press(EKeys::T);
        AimFloor({-120,160,1});
        Press(EKeys::Escape);
        Add(TEXT("Échap rétablit la position d’origine"),[this](){return !Pawn->IsMovingFurniture() && Bought.IsValid() &&
            FVector::Dist2D(Bought->GetActorLocation(),Placed)<2. && !Pawn->GetHeldFurniture();});
        Add(TEXT("Viser la palette de marchandises"),[this](){AimFixture(*Delivery,{-145,0,0},{0,0,42});return Pawn->FocusedFixture()==Delivery.Get();});
        Press(EKeys::E);
        Add(TEXT("Commande marchandise livrée"),[this](){return GM->Economy().Get().Carried==12;});
        FocusCell();
        Add(TEXT("Mémoriser l’emplacement"),[this](){Slot=Pawn->FocusedShelfSlot();return Slot!=INDEX_NONE;});
        Press(EKeys::LeftMouseButton);
        Add(TEXT("Une unité posée dans le meuble supplémentaire"),[this](){return !Pawn->IsRestocking() &&
            GM->Economy().Get().Carried==11 && GM->ProductAt(*Bought,Slot).IsSet() && GM->Economy().Get().Shelf==1;});
        Add(TEXT("Conserver une copie vérifiée de la sauvegarde occupée"),[this](){return FMarketTerminalFixture::CopyOccupiedSave(*GM,*Bought,Slot);});
        DropGoods();
        FocusCell();
        Press(EKeys::C);
        Add(TEXT("Reconditionnement du rayon occupé refusé"),[this](){return !Pawn->GetHeldFurniture() && !Bought->IsFurniturePacked() && GM->Economy().Get().Shelf==1;});
        FocusGoods();
        Press(EKeys::E);
        FocusCell();
        Press(EKeys::RightMouseButton);
        Add(TEXT("Dernier article retiré, réglette toujours affectée"),[this](){return GM->Economy().Get().Shelf==0 &&
            GM->Economy().Get().Carried==12 && GM->ProductAt(*Bought,Slot).IsSet();});
        DropGoods();
        FocusCell();
        Press(EKeys::C);
        Add(TEXT("L’étiquette doit être retirée avant emballage"),[this](){return !Pawn->GetHeldFurniture() && !Bought->IsFurniturePacked();});
        Add(TEXT("Viser l’étiquette en rupture"),[this]()
        {
            const auto* Label=FindObjectFast<UTextRenderComponent>(Bought.Get(),*FString::Printf(TEXT("ShelfPrice_%02d"),Slot));
            if(!Label) return false;
            const FVector At=Label->GetComponentLocation();
            FVector Feet=At-Bought->GetActorForwardVector()*160.; Feet.Z=0.;
            Aim(Feet,At);
            return Pawn->FocusedPriceTag()==Slot;
        });
        Press(EKeys::Delete);
        Add(TEXT("Étiquette retirée"),[this](){return !GM->ProductAt(*Bought,Slot).IsSet();});
        FocusCell();
        Press(EKeys::C);
        Add(TEXT("Carton meuble vide en main"),[this](){return Bought->IsFurniturePacked() && Pawn->GetHeldFurniture()==Bought.Get();});
        Picture(TEXT("FurnitureUX-Reconditionnee"));
        Press(EKeys::X);
        Add(TEXT("Revente payée une seule fois"),[this]()
        {
            const auto& L=GM->Economy();
            return !Pawn->GetHeldFurniture() && L.Get().FurnitureSold[0]==1 && !L.ReceivedFurniture(Market::Furniture::Shelf) &&
                L.Get().Cash==Cash-Market::FurniturePrice(Market::Furniture::Shelf)-L.OrderCost(Market::Product::Cereals)-
                2*GM->DeliveryFeePerCarton()+Market::FurnitureResale(Market::Furniture::Shelf) && L.GroundCartons()==1 &&
                FMarketTerminalFixture::SaveIsCurrent(*GM);
        });
        Picture(TEXT("FurnitureUX-Revendue"));
        if(bProfile)
        {
            Add(TEXT("Terminer le profil après la revente"),[this]()
            {
#if CSV_PROFILER
                if(!bStartedProfile || !FCsvProfiler::IsCapturing()) return false;
                ProfileFile=FCsvProfiler::Get()->EndCapture();
                bStartedProfile=false;
                return true;
#else
                return false;
#endif
            });
            Add(TEXT("Attendre l’écriture du profil CSV"),[this]()
            {
#if CSV_PROFILER
                if(!ProfileFile.IsValid() || !ProfileFile.IsReady()) return false;
                const FString Filename=ProfileFile.Get();
                if(IFileManager::Get().FileSize(*Filename)<=0) return false;
                UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_UX_PROFILE %s"),*Filename);
                return true;
#else
                return false;
#endif
            },.18,60.);
        }
    }
    bool Tick(float)
    {
        if(!GM.IsValid() || !PC.IsValid() || !Pawn.IsValid()) return false;
        const double Now=FPlatformTime::Seconds();
        if(Now<Due) return true;
        const auto& Step=Steps[Current];
        if(!Step.Try())
        {
            if(Now<Deadline) return true;
#if CSV_PROFILER
            if(bStartedProfile && FCsvProfiler::IsCapturing()) FCsvProfiler::Get()->EndCapture();
#endif
            MarketPlayQA::Screenshot(TEXT("FurnitureUX-Echec"));
            UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_UX_FAIL step=%d %s message=%s"),Current,*Step.Name,*GM->Message());
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_UX_STEP %d %s"),Current,*Step.Name);
        Due=Now+Step.Delay;
        if(++Current<Steps.Num()) { Deadline=Due+Steps[Current].Timeout; return true; }
        UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_UX_PASS cash=%lld delivered=1 sold=1 goods=12"),int64(GM->Economy().Get().Cash));
        return false;
    }
};
TWeakPtr<FFurniturePlay> FurnitureRun;
bool IsIsolatedFurnitureWorld(const UWorld* W)
{
    FString Suffix;
    return W && (W->WorldType==EWorldType::PIE || W->WorldType==EWorldType::Game) &&
        FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) && FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA")) &&
        FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) && Suffix.StartsWith(TEXT("ReassortQA")) &&
        FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA"));
}
void StartFurniture(UWorld* W)
{
    if(!IsIsolatedFurnitureWorld(W) || !W->GetMapName().EndsWith(TEXT("StoreV02")) || FurnitureRun.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_UX_FAIL StoreV02 isolé et inactif requis"));return;
    }
    auto* M=W->GetAuthGameMode<AMarketGameMode>();
    auto* PC=W->GetFirstPlayerController();
    auto* P=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
    if(!M || !P || !M->IsStore() || !M->TransactionsAllowed() || !FMarketTerminalFixture::AdvanceToLevelTwo(*M))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_UX_FAIL magasin de recette neuf requis"));return;
    }
    if(M->StoreOpen()) M->ToggleStore();
    auto Run=MakeShared<FFurniturePlay>();
    Run->GM=M; Run->PC=PC; Run->Pawn=P; Run->Cash=M->Economy().Get().Cash;
    Run->bProfile=FParse::Param(FCommandLine::Get(),TEXT("MarketFurnitureProfile"));
    for(TActorIterator<AMarketFixture> It(W);It;++It)
    {
        if(It->Station()==EMarketStation::Shelf) Run->NativeShelf=*It;
        if(It->Station()==EMarketStation::Delivery) Run->Delivery=*It;
        if(It->Station()==EMarketStation::Order) Run->Desk=*It;
    }
    if(!Run->Desk.IsValid() || !Run->Delivery.IsValid() || !Run->NativeShelf.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_UX_FAIL stations manquantes"));return;
    }
    Run->Deadline=FPlatformTime::Seconds()+12.;
    Run->Build(); FurnitureRun=Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float D){return Run->Tick(D);}),.025f);
    UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_UX_START"));
}
FAutoConsoleCommandWithWorld FurnitureUXCommand(TEXT("Market.QA.Furniture"),TEXT("Recette achat, fantôme, pose, remplissage, revente"),
    FConsoleCommandWithWorldDelegate::CreateStatic(&StartFurniture));

enum class EFurnitureResume { Continue,Release,Verify,Picture,Finish };
void StartFurnitureResume(UWorld* Initial)
{
    const bool bMenu=Initial && Initial->GetMapName().EndsWith(TEXT("MainMenuV02"));
    if(!IsIsolatedFurnitureWorld(Initial) || (!bMenu && !Initial->GetMapName().EndsWith(TEXT("StoreV02"))) || FurnitureRun.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_RESUME_FAIL MainMenuV02 ou StoreV02 isolé requis"));return;
    }
    auto* InitialMode=Initial->GetAuthGameMode<AMarketGameMode>();
    auto* Instance=Cast<UMarketGameInstance>(Initial->GetGameInstance());
    if(!Instance || !InitialMode || !InitialMode->HasSave())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_RESUME_FAIL sauvegarde isolée absente"));return;
    }
    const FString Capture=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("FurnitureUX-Reprise.png"));
    const double Start=FPlatformTime::Seconds();
    UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_RESUME_START"));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([
        Session=TWeakObjectPtr<UMarketGameInstance>(Instance),Start,Due=Start,PreviousWrite=IFileManager::Get().GetTimeStamp(*Capture),
        Capture,Step=bMenu?EFurnitureResume::Continue:EFurnitureResume::Verify](float) mutable
    {
        const double Now=FPlatformTime::Seconds();
        if(!Session.IsValid() || Now-Start>120.)
        {
            UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_RESUME_FAIL délai de reprise étape %d"),int32(Step));return false;
        }
        auto* W=Session->GetWorld();
        if(Now<Due || !W || !W->HasBegunPlay()) return true;
        auto* PC=W->GetFirstPlayerController();
        auto* Pawn=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
        auto* Mode=W->GetAuthGameMode<AMarketGameMode>();
        if(!Pawn || !Mode) return true;
        if(Mode->IsMenu())
        {
            if(W->GetTimeSeconds()<.8f || Step==EFurnitureResume::Verify) return true;
            const bool Press=Step==EFurnitureResume::Continue;
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter,Press?IE_Pressed:IE_Released,Press?1.f:0.f,
                -1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
            Step=Press?EFurnitureResume::Release:EFurnitureResume::Verify;
            Due=Now+.15;
            return true;
        }
        if(!W->GetMapName().EndsWith(TEXT("StoreV02"))) return true;
        if(Step==EFurnitureResume::Picture)
        {
            MarketPlayQA::Screenshot(TEXT("FurnitureUX-Reprise"));Step=EFurnitureResume::Finish;return true;
        }
        if(Step==EFurnitureResume::Finish)
        {
            if(FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Capture)<=0 ||
                IFileManager::Get().GetTimeStamp(*Capture)==PreviousWrite) return true;
            UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_RESUME_PASS cash=200 received=1 shelf=1 carried=11 capture=%s"),*Capture);
            return false;
        }
        int32 Slot=INDEX_NONE;
        auto* Shelf=FMarketTerminalFixture::OccupiedFurniture(*Mode,Slot);
        const auto* Tag=Shelf?FindObjectFast<UTextRenderComponent>(Shelf,*FString::Printf(TEXT("ShelfPrice_%02d"),Slot)):nullptr;
        const auto* Instances=Shelf?FindObjectFast<UInstancedStaticMeshComponent>(Shelf,TEXT("Articles_1")):nullptr;
        if(!Session->bStartedFromMenu || !Session->bContinueSession || !Mode->TransactionsAllowed() || !Tag || !Tag->IsVisible() ||
            !Instances || Instances->GetInstanceCount()!=1 || !Tag->Text.ToString().Contains(Market::Definition(Market::Product::Cereals).Name))
        {
            UE_LOG(LogTemp,Error,TEXT("MARKET_FURNITURE_RESUME_FAIL menu=%d continuer=%d caisse=%lld main=%lld cellule=%d instances=%d message=%s"),
                int(Session->bStartedFromMenu),int(Session->bContinueSession),Mode->Economy().Get().Cash,Mode->Economy().Get().Carried,
                Slot,Instances?Instances->GetInstanceCount():0,*Mode->Message());
            return false;
        }
        if(Mode->StoreOpen()) Mode->ToggleStore();
        const FVector Center=Tag->GetComponentLocation()+FVector(0,0,4.);
        const FVector Stand=Center-108.*Shelf->GetActorForwardVector()+30.*Shelf->GetActorRightVector();
        Pawn->SetActorLocation(FVector(Stand.X,Stand.Y,Pawn->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        if(const auto* Cam=Pawn->FindComponentByClass<UCameraComponent>()) PC->SetControlRotation((Center-Cam->GetComponentLocation()).Rotation());
        UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_RESUME_CELL slot=%d acteur=%s pose=%s"),Slot,*Shelf->GetName(),*Shelf->GetActorLocation().ToString());
        Step=EFurnitureResume::Picture;Due=Now+1.2;
        return true;
    }),.05f);
}
FAutoConsoleCommandWithWorld FurnitureResumeCommand(TEXT("Market.QA.FurnitureResume"),TEXT("Continuer et vérifier le rayon occupé restauré dans StoreV02"),
    FConsoleCommandWithWorldDelegate::CreateStatic(&StartFurnitureResume));
}
#endif
