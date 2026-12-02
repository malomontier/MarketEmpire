#if WITH_EDITOR
#include "MarketCharacter.h"
#include "MarketGameMode.h"
#include "MarketReserveRack.h"
#include "MarketReserveWorker.h"
#include "Camera/CameraComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "UnrealClient.h"

namespace
{
struct FLogisticsPlay
{
    enum class EStep { Order, Receive, PlaceUnit, StoreBox, Restock, Recycle, Pack, Select, Move, Price, Inspect, Edit, Confirm, Finish };
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AMarketFixture> Desk, Delivery, Shelf;
    TWeakObjectPtr<AMarketReserveRack> Rack;
    TWeakObjectPtr<AMarketReserveWorker> Worker;
    TWeakObjectPtr<AActor> Bin;
    EStep Step=EStep::Order;
    bool bPressed=false;
    FKey Held;
    double Due=0., ReleaseAt=0., Deadline=0., LastDiagnostic=-1., PressTime=0., AimedSince=-1.;
    int32 Slot=INDEX_NONE;
    int64 ExpectedCash=0, ExpectedPrice=0;
    bool bProfile=false;
#if CSV_PROFILER
    TSharedFuture<FString> ProfileFile;
#endif
    const FVector NewLocation=FVector(330.,225.,0.);

    void Go(EStep Next,double Now,double Delay=.18)
    {
        Step=Next; bPressed=false; Due=Now+Delay; Deadline=Now+65.; LastDiagnostic=-1.; AimedSince=-1.;
        UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_STEP %d"),int32(Next));
    }

    static bool Fail(EStep At,const FString& Why)
    {
        Picture(TEXT("Logistique-Echec.png"));
        UE_LOG(LogTemp,Error,TEXT("MARKET_LOGISTIQUE_FAIL phase=%d %s"),int32(At),*Why);
        return false;
    }

    static void Picture(const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),Name),true,false,false,FIntRect(),true);
    }

    static void Input(APlayerController& PC,const FKey& Key,EInputEvent Event)
    {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Event==IE_Pressed?1.f:0.f,
            -1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
    }

    void Press(APlayerController& PC,const FKey& Key,double Now)
    {
        if(bPressed) return;
        Input(PC,Key,IE_Pressed);
        Held=Key; ReleaseAt=Now+.10; bPressed=true; PressTime=Now;
        UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_KEY step=%d key=%s"),int32(Step),*Key.ToString());
    }

    static void Aim(AMarketCharacter& Pawn,APlayerController& PC,const FVector& Feet,const FVector& Target)
    {
        const FVector At=Feet+FVector(0,0,89.);
        if(!Pawn.GetActorLocation().Equals(At,2.)) Pawn.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        if(Camera) PC.SetControlRotation((Target-Camera->GetComponentLocation()).Rotation());
    }

    static void AimLocal(AMarketCharacter& Pawn,APlayerController& PC,const AActor& Actor,const FVector& Feet,const FVector& Target)
    {
        Aim(Pawn,PC,Actor.GetActorTransform().TransformPosition(Feet),Actor.GetActorTransform().TransformPosition(Target));
    }

    bool Tick(float)
    {
        auto* W=World.Get();
        auto* M=W?W->GetAuthGameMode<AMarketGameMode>():nullptr;
        auto* PC=W?W->GetFirstPlayerController():nullptr;
        auto* P=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
        if(!M || !PC || !P || !Desk.IsValid() || !Delivery.IsValid() || !Shelf.IsValid() || !Rack.IsValid()
            || !Worker.IsValid() || !Bin.IsValid()) return Fail(Step,TEXT("Contexte du magasin incomplet"));
        const double Now=W->GetTimeSeconds();
        if(Held.IsValid() && Now>=ReleaseAt) { Input(*PC,Held,IE_Released); Held=FKey(); }
        if(Now>Deadline) return Fail(Step,M->Message());
        if(Held.IsValid() || Now<Due) return true;
        const auto& L=M->Economy();
        const auto& S=L.Get();
        constexpr auto SKU=Market::Product::Cereals;
        switch(Step)
        {
            case EStep::Order:
                if(M->StoreOpen()) M->ToggleStore();
                if(M->ActiveCustomers()) break;
                if(!P->IsTerminalOpen())
                {
                    Aim(*P,*PC,Desk->GetActorTransform().TransformPosition({-155.,0.,0.}),Desk->MonitorCenter());
                    if(P->FocusedFixture()==Desk.Get() && P->IsAimingAtMonitor(*Desk)) Press(*PC,EKeys::E,Now);
                    break;
                }
                if(!P->DriveTerminalQA(4) || S.Orders!=1 || S.Pending!=12 || S.Cash!=ExpectedCash)
                    return Fail(Step,TEXT("Commande du terminal et débit"));
                Go(EStep::Receive,Now);
                break;
            case EStep::Receive:
                if(S.Carried==12 && S.Pending==0) { Go(EStep::PlaceUnit,Now); break; }
                AimLocal(*P,*PC,*Delivery,{-145.,0.,0.},{0.,0.,42.});
                if(P->FocusedFixture()==Delivery.Get()) Press(*PC,EKeys::E,Now);
                break;
            case EStep::PlaceUnit:
                if(S.Shelf && !P->IsRestocking())
                {
                    if(S.Shelf!=1 || S.Carried!=11 || !M->ProductAt(*Shelf,Slot).IsSet())
                        return Fail(Step,TEXT("Le clic doit transférer une seule unité et affecter son emplacement"));
                    Go(EStep::StoreBox,Now);
                    break;
                }
                AimLocal(*P,*PC,*Shelf,{-225.,-23.,0.},{-40.83,-23.,122.});
                if(LastDiagnostic<0. || Now-LastDiagnostic>4.)
                {
                    LastDiagnostic=Now;
                    auto* Cam=P->FindComponentByClass<UCameraComponent>();
                    FHitResult Hit;
                    if(Cam) W->LineTraceSingleByChannel(Hit,Cam->GetComponentLocation(),
                        Cam->GetComponentLocation()+Cam->GetForwardVector()*M->Range(),ECC_Visibility,
                        FCollisionQueryParams(SCENE_QUERY_STAT(LogisticsTarget),false,P));
                    UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_AIM actor=%s hit=%s slot=%d tag=%d restock=%d pressed=%d transfer=%d"),
                        *GetNameSafe(Hit.GetActor()),*Hit.ImpactPoint.ToString(),P->FocusedShelfSlot(),P->FocusedPriceTag(),
                        M->RestockSlot(*Shelf,P->FocusedShelfSlot()),bPressed,P->IsRestocking());
                }
                if(P->FocusedFixture()==Shelf.Get() && P->FocusedShelfSlot()==2*Market::Lanes && P->FocusedPriceTag()==INDEX_NONE
                    && M->RestockSlot(*Shelf,P->FocusedShelfSlot())==0)
                {
                    if(AimedSince<0.) AimedSince=Now;
                    if(Now-AimedSince>.25 && !S.Shelf && !P->IsRestocking())
                    {
                        if(bPressed && Now-PressTime>2.) bPressed=false;
                        Slot=P->FocusedShelfSlot();
                        Press(*PC,EKeys::LeftMouseButton,Now);
                    }
                }
                else AimedSince=-1.;
                break;
            case EStep::StoreBox:
            {
                if(!L.HasCartonInHands())
                {
                    const auto& Bay=S.Reserve.Bays[0];
                    if(!((Bay.Size==1 && Bay.Boxes[0]==11) || (S.Reserve.EmployeeBay==0 && S.Reserve.EmployeeUnits==11)))
                        return Fail(Step,TEXT("Le carton déposé doit contenir onze unités"));
                    Picture(TEXT("Logistique-Reserve.png"));
                    Go(EStep::Restock,Now,.55);
                    break;
                }
                const FVector Stand=Rack->Approach(0)-Rack->GetActorForwardVector()*55.;
                Aim(*P,*PC,Stand,Rack->Approach(0)+Rack->GetActorForwardVector()*82.+FVector(0.,0.,60.));
                if(P->FocusedReserveBay()==0 && !bPressed)
                {
#if CSV_PROFILER
                    if(bProfile) FCsvProfiler::Get()->BeginCapture(-1,FPaths::ProjectSavedDir(),TEXT("Logistique-1080p"));
#endif
                    Press(*PC,EKeys::E,Now);
                }
                break;
            }
            case EStep::Restock:
                AimLocal(*P,*PC,*Shelf,{-219.,-118.,0.},{-36.,-23.,110.});
                if(S.Shelf>1 && S.Reserve.EmployeeBay==0)
                {
                    Picture(TEXT("Logistique-Reassort.png"));
                    Go(EStep::Recycle,Now,.6);
                }
                break;
            case EStep::Recycle:
                if(S.Shelf!=12 || S.Reserve.EmployeeBay!=INDEX_NONE) break;
                if(S.Cash!=ExpectedCash || S.Sold || S.Carried || S.Pending || S.Dropped || S.Reserve.Bays[0].Size
                    || M->DisplayedStock(SKU)!=12 || FVector::Dist2D(Worker->GetActorLocation(),Bin->GetActorLocation())>180.)
                    return Fail(Step,TEXT("Conservation des douze unités et passage effectif de l’employé à la benne"));
                Go(EStep::Pack,Now);
                break;
            case EStep::Pack:
                AimLocal(*P,*PC,*Shelf,{-155.,0.,0.},{-40.,0.,36.});
                if(bPressed && Now-PressTime>.25)
                {
                    if(Shelf->IsFurniturePacked() || P->GetHeldFurniture() || !M->Message().Contains(TEXT("étiquettes")))
                        return Fail(Step,TEXT("Le rayon chargé doit refuser le reconditionnement"));
                    Picture(TEXT("Logistique-Reconditionnement-Refuse.png"));
                    Go(EStep::Select,Now,.6);
                }
                else if(P->FocusedFixture()==Shelf.Get()) Press(*PC,EKeys::C,Now);
                break;
            case EStep::Select:
                if(P->IsMovingFurniture()) { Go(EStep::Move,Now); break; }
                if(P->FocusedFixture()==Shelf.Get()) Press(*PC,EKeys::T,Now);
                break;
            case EStep::Move:
            {
                if(!P->IsMovingFurniture())
                {
                    if(FVector::Dist2D(Shelf->GetActorLocation(),NewLocation)>5. || Shelf->IsFurniturePacked() ||
                        M->DisplayedStock(SKU)!=12 || !M->ProductAt(*Shelf,Slot).IsSet())
                        return Fail(Step,TEXT("Le rayon déplacé doit conserver douze articles et son étiquette"));
                    Go(EStep::Price,Now);
                    break;
                }
                Aim(*P,*PC,NewLocation-FVector(168.,0.,0.),NewLocation);
                if(LastDiagnostic<0. || Now-LastDiagnostic>=4.)
                {
                    LastDiagnostic=Now;
                    UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_POSE valide=%d clic=%d cible=%s fantôme=%s yaw=%.1f meuble=%s yaw=%.1f %s"),
                        int(P->IsFurniturePreviewValid()),int(bPressed),*NewLocation.ToCompactString(),*P->FurniturePreviewLocation().ToCompactString(),
                        P->FurniturePreviewYaw(),*Shelf->GetActorLocation().ToCompactString(),Shelf->GetActorRotation().Yaw,*P->FurnitureFloorDiagnosticForQA());
                }
                if(P->IsFurniturePreviewValid() && P->FurniturePreviewLocation().Equals(NewLocation,3.))
                    Press(*PC,EKeys::LeftMouseButton,Now);
                break;
            }
            case EStep::Price:
                if(L.Price(SKU)==ExpectedPrice)
                {
                    Picture(TEXT("Logistique-Rayon-Restaure.png"));
                    Go(EStep::Inspect,Now,.6);
                    break;
                }
                AimLocal(*P,*PC,*Shelf,{-156.,-23.,0.},{-40.83,-23.,122.});
                if(P->FocusedShelfSlot()==Slot) Press(*PC,EKeys::Up,Now);
                break;
            case EStep::Inspect:
            {
                auto* Tag=FindObjectFast<UTextRenderComponent>(Shelf.Get(),*FString::Printf(TEXT("ShelfPrice_%02d"),Slot));
                if(!Tag || Tag->bHiddenInGame || !Tag->IsVisible() || !Tag->Text.ToString().Contains(
                    FString::Printf(TEXT("%lld,%02lld EUR"),ExpectedPrice/100,ExpectedPrice%100)))
                    return Fail(Step,TEXT("Étiquette ou prix global non restauré"));
                if(P->IsEditingPrice())
                    Go(EStep::Edit,Now,.25);
                else
                {
                    Aim(*P,*PC,Shelf->GetActorTransform().TransformPosition({-130.,-23.,0.}),Tag->GetComponentLocation());
                    if(P->FocusedPriceTag()==Slot) Press(*PC,EKeys::E,Now);
                }
                break;
            }
            case EStep::Edit:
            {
                if(!P->IsEditingPrice()) return Fail(Step,TEXT("Fenêtre de prix fermée avant saisie"));
                auto& Slate=FSlateApplication::Get();
                for(const TCHAR C:FString(TEXT("1,95")))
                    Slate.ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),0u,false));
                Picture(TEXT("Logistique-Prix.png"));
                Go(EStep::Confirm,Now,.65);
                break;
            }
            case EStep::Confirm:
            {
                auto& Slate=FSlateApplication::Get();
                const FKeyEvent Enter(EKeys::Enter,FModifierKeysState(),0u,false,0,0);
                Slate.ProcessKeyDownEvent(Enter);
                Slate.ProcessKeyUpEvent(Enter);
                if(P->IsEditingPrice() || L.Price(SKU)!=195 || S.Cash!=ExpectedCash || S.Shelf!=12)
                    return Fail(Step,TEXT("Entrée doit appliquer 1,95 € à tout le magasin et fermer la fenêtre"));
                auto* Tag=FindObjectFast<UTextRenderComponent>(Shelf.Get(),*FString::Printf(TEXT("ShelfPrice_%02d"),Slot));
                if(!Tag || !Tag->Text.ToString().EndsWith(TEXT("1,95 EUR"))) return Fail(Step,TEXT("Nouveau prix sur la réglette"));
#if CSV_PROFILER
                if(bProfile)
                {
                    if(!FCsvProfiler::IsCapturing()) return Fail(Step,TEXT("Profil CSV non démarré"));
                    ProfileFile=FCsvProfiler::Get()->EndCapture();
                }
#endif
                Go(EStep::Finish,Now);
                break;
            }
            case EStep::Finish:
#if CSV_PROFILER
                if(bProfile)
                {
                    if(!ProfileFile.IsValid()) return Fail(Step,TEXT("Écriture du profil CSV non initialisée"));
                    if(!ProfileFile.IsReady()) break;
                    const FString Filename=ProfileFile.Get();
                    if(!FPaths::FileExists(Filename)) return Fail(Step,TEXT("Fichier du profil CSV introuvable"));
                    UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_PROFILE %s"),*Filename);
                }
#endif
                UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_PASS stock=%lld cash=%lld price=%lld slot=%d"),int64(S.Shelf),int64(S.Cash),int64(L.Price(SKU)),Slot);
                return false;
        }
        return true;
    }
};

TWeakPtr<FLogisticsPlay> ActiveLogistics;

void StartLogistics(const TArray<FString>&,UWorld* World)
{
    FString Suffix;
    if(!World || (World->WorldType!=EWorldType::PIE && World->WorldType!=EWorldType::Game) || ActiveLogistics.IsValid()
        || !FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) || !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA"))
        || !FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) || !Suffix.StartsWith(TEXT("ReassortQA"))
        || !FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA")))
    {
        UE_LOG(LogTemp,Warning,TEXT("MARKET_LOGISTIQUE_FAIL lancer en PIE ou Standalone avec -MarketReassortQA -MarketTerminalQA -saveddirsuffix=ReassortQA..."));
        return;
    }
    auto* M=World->GetAuthGameMode<AMarketGameMode>();
    if(!M || !M->IsStore() || !M->TransactionsAllowed() || M->Economy().Get().Orders || M->Economy().Get().Upgraded)
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_LOGISTIQUE_FAIL magasin isolé neuf requis"));
        return;
    }
    auto Run=MakeShared<FLogisticsPlay>();
    Run->World=World;
    Run->bProfile=World->WorldType==EWorldType::Game && FParse::Param(FCommandLine::Get(),TEXT("MarketLogisticsProfile"));
    for(TActorIterator<AMarketFixture> It(World);It;++It)
    {
        if(It->Station()==EMarketStation::Shelf) Run->Shelf=*It;
        if(It->Station()==EMarketStation::Order) Run->Desk=*It;
        if(It->Station()==EMarketStation::Delivery) Run->Delivery=*It;
    }
    for(TActorIterator<AMarketReserveRack> It(World);It;++It) Run->Rack=*It;
    for(TActorIterator<AMarketReserveWorker> It(World);It;++It) Run->Worker=*It;
    for(TActorIterator<AActor> It(World);It;++It) if(It->ActorHasTag(TEXT("MarketRecycleBin"))) { Run->Bin=*It; break; }
    const auto& L=M->Economy();
    Run->ExpectedCash=L.Get().Cash-L.OrderCost(Market::Product::Cereals)-M->DeliveryFeePerCarton();
    Run->ExpectedPrice=L.Price(Market::Product::Cereals)+10;
    if(Run->Shelf.IsValid())
    {
        constexpr int Samples=4096;
        const auto Capacity=AMarketFixture::SlotCapacity(Market::Product::Cereals);
        if(Capacity<=0) { UE_LOG(LogTemp,Error,TEXT("MARKET_LOGISTIQUE_FAIL capacité céréales nulle")); return; }
        double Sum=0.;
        const double Start=FPlatformTime::Seconds();
        for(int I=0;I<Samples;++I)
            Sum+=Run->Shelf->SlotItemTarget(I%Market::SlotsPerFixture,I%Capacity,Market::Product::Cereals).X;
        UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_GRID cpu_us=%.3f samples=%d capacity=%d checksum=%.1f"),
            (FPlatformTime::Seconds()-Start)*1.e6/Samples,Samples,Capacity,Sum);
    }
    Run->Go(FLogisticsPlay::EStep::Order,World->GetTimeSeconds());
    ActiveLogistics=Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Delta){ return Run->Tick(Delta); }),.02f);
    UE_LOG(LogTemp,Display,TEXT("MARKET_LOGISTIQUE_START"));
}
FAutoConsoleCommandWithWorldAndArgs LogisticsScenarioCommand(TEXT("Market.QA.Logistique"),TEXT("Recette interactive en magasin isolé"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartLogistics));
}
#endif
