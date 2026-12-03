#if WITH_EDITOR
#include "MarketCharacter.h"
#include "MarketGameMode.h"
#include "StoreCustomerCharacter.h"
#include "StoreCustomerSpawner.h"
#include "Tests/MarketPlayInteraction.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CsvProfiler.h"

namespace
{
constexpr Market::Product Cereal = Market::Product::Cereals;
constexpr int32 FirstPrice = 135, SecondPrice = 149, ChangedPrice = 225;
enum class EVisitStep { Drain, FirstPickup, FirstQueue, FirstAbandon, FirstExit, SecondPickup, SecondQueue, Pay, Bag, FinalExit };

struct FCustomerFlowRun
{
    TWeakObjectPtr<AMarketGameMode> GM;
    TWeakObjectPtr<AStoreCustomerSpawner> Spawner;
    TWeakObjectPtr<AMarketFixture> Shelf, Till;
    TWeakObjectPtr<UInstancedStaticMeshComponent> Articles;
    TWeakObjectPtr<AStoreCustomerCharacter> Customer;
    EVisitStep Step = EVisitStep::Drain;
    int32 PreviousLimit = 0;
    float PreviousInterval = 0;
    double Deadline = 0.;
    int64 Cash = 0, Revenue = 0, Sold = 0, Receipts = 0, Reputation = 0;
    uint64 FirstID = 0;
    bool bSawOutside = false;
    double PickupPhotoAt = 0., BagPhotoAt = 0.;
    bool bBagPhoto = false;
#if CSV_PROFILER
    bool bProfiling = false;
    int32 PreviousGpuCsv = 0;
    double LastMemorySample = 0.;
    float ProcessMiB = 0.f;
    TSharedFuture<FString> CsvFile;

    bool BeginProfile(UWorld& W)
    {
        if (W.WorldType != EWorldType::Game || FParse::Param(FCommandLine::Get(), TEXT("nullrhi"))) return true;
        const auto* View = W.GetGameViewport();
        const auto Size = View && View->Viewport ? View->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
        if (FCsvProfiler::IsCapturing() || Size.X < 1 || Size.Y < 1) return false;
        if (FParse::Param(FCommandLine::Get(), TEXT("MarketCustomerFlowProfile")) && Size != FIntPoint(1920,1080)) return false;
        if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.GPUCsvStatsEnabled")))
        {
            PreviousGpuCsv = CVar->GetInt();
            CVar->SetWithCurrentPriority(1);
        }
        const FString Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Profiling/CSV"));
        IFileManager::Get().MakeDirectory(*Folder, true);
        FCsvProfiler::Get()->BeginCapture(-1, Folder, TEXT("CustomerFlow"));
        bProfiling = true;
        UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_CSV_START viewport=%dx%d firstVisitWarmup=1"), Size.X, Size.Y);
        return true;
    }

    void EndProfile()
    {
        CsvFile = FCsvProfiler::Get()->EndCapture();
        bProfiling = false;
        if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.GPUCsvStatsEnabled")))
            CVar->SetWithCurrentPriority(PreviousGpuCsv);
    }
#endif

    bool Finish(bool Success, const TCHAR* Reason)
    {
#if CSV_PROFILER
        if (bProfiling) EndProfile();
#endif
        if (auto* S = Spawner.Get())
        {
            S->BaseSpawnInterval = PreviousInterval;
            S->MaxConcurrentCustomers = PreviousLimit;
        }
        if (Success)
        {
            UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_PASS restitution=1 ticket=1 prix=%d sac=1 sorties=2"), SecondPrice);
        }
        else
        {
            auto* C = Customer.Get();
            auto* M = GM.Get();
            UE_LOG(LogTemp, Error, TEXT("MARKET_CUSTOMER_FLOW_FAIL phase=%d %s client=%d position=%s stock=%d ISM=%d file=%d magasin=%s"),
                int32(Step), Reason, C ? int32(C->AIState) : -1, C ? *C->GetActorLocation().ToCompactString() : TEXT("absent"),
                M ? M->DisplayedStock(Cereal) : -1, Articles.IsValid() ? Articles->GetInstanceCount() : -1,
                M ? M->QueueCount() : -1, M ? *M->Message() : TEXT("absent"));
        }
        return false;
    }

    void Advance(EVisitStep Next)
    {
        Step = Next;
        Deadline = GM->GetWorld()->GetTimeSeconds() + 55.;
        UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_STEP %d"), int32(Step));
    }

    const TCHAR* Spawn()
    {
        Customer = Spawner->SpawnCustomerNow();
        if (!Customer.IsValid()) return TEXT("SpawnCustomerNow a refusé le client");
        if (!Customer->Id) return TEXT("Client absent du registre du magasin");
        if (GM->ActiveCustomers() != 1) return TEXT("Nombre de clients actifs différent de un après arrivée");
        Customer->MaxQueuePatienceSeconds = 120.f;
        bSawOutside = false;
        return Spawner->SpawnCustomerNow() ? TEXT("Plafond du spawner dépassé") : nullptr;
    }

    const TCHAR* Prepare(AMarketCharacter& Player)
    {
        auto* M = GM.Get();
        if (M->Economy().Get().Shelf || Articles->GetInstanceCount()) return TEXT("Rayon déjà approvisionné avant la commande");
        if (M->Economy().HasCartonInHands()) return TEXT("Carton déjà tenu avant la commande");
        if (M->Economy().PendingCartons()) return TEXT("Une livraison attend déjà avant la commande");
        if (M->IsCashierAssigned(*Till)) return TEXT("Caisse déjà opérée par un salarié");
        Market::BasketContents Order{};
        Order[Market::Index(Cereal)] = 1;
        if (!M->SubmitTerminalOrder(Order)) return TEXT("Commande de céréales refusée au terminal");
        M->UseStation(EMarketStation::Delivery);
        if (!M->Economy().Get().Carried || M->Economy().Get().CarriedProduct != Cereal) return TEXT("Carton de céréales absent après réception");
        const int32 At = M->RestockSlot(*Shelf, 0);
        if (At != 0) return TEXT("Premier emplacement de céréales indisponible");
        if (!M->RestockAt(*Shelf, 0, At)) return TEXT("Transfert carton vers rayon refusé");
        if (Articles->GetInstanceCount() != 1) return TEXT("L’ISM du maillage de céréales ne contient pas l’article posé");
        if (!M->SetProductPrice(Cereal, FirstPrice)) return TEXT("Prix initial refusé");
        // Keep the remaining carton out of the employee's storage and the way of the customer.
        const FVector Carton = Player.GetActorLocation() + Player.GetActorForwardVector() * 65.;
        if (!M->TryDropCarton(Player, FTransform(Player.GetActorRotation(), Carton), 0.f)) return TEXT("Impossible de poser le carton entamé");
        const auto& State = M->Economy().Get();
        Cash = State.Cash; Revenue = State.GrossSales; Receipts = State.CheckoutReceipts; Sold = State.Sold; Reputation = State.Reputation;
        M->ToggleStore();
        return M->StoreOpen() ? Spawn() : TEXT("Le magasin ne s’est pas ouvert");
    }

    void FramePhoto(APlayerController& PC, AMarketCharacter& Pawn, FVector View, const FVector& Target) const
    {
        View.Z = Pawn.GetActorLocation().Z;
        Pawn.SetActorLocation(View, false, nullptr, ETeleportType::TeleportPhysics);
        const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
        const FVector Eyes = Camera ? Camera->GetComponentLocation() : View + FVector(0.,0.,66.);
        PC.SetControlRotation((Target - Eyes).Rotation());
    }

    bool FramePickup(APlayerController& PC, AMarketCharacter& Pawn, AStoreCustomerCharacter& C) const
    {
        const auto* Item = FindObjectFast<UStaticMeshComponent>(&C, TEXT("ShoppingArticle"));
        if (!Item || !Item->IsVisible()) return false;
        const FVector Body = C.GetActorLocation();
        const FVector View = Body - C.GetActorForwardVector() * 46. - C.GetActorRightVector() * 153.;
        const FVector Target = FMath::Lerp(Body + FVector(0,0,105.), Item->Bounds.Origin, .75);
        FramePhoto(PC, Pawn, View, Target);
        return true;
    }

    bool Settle(const FCheckoutSession& Session)
    {
        auto* M = GM.Get();
        if (Session.Items.Num() != 1 || Session.Items[0].PriceCents != SecondPrice ||
            !M->ScanCheckoutItem(*Till, 0) || M->ScanCheckoutItem(*Till, 0) ||
            Session.TotalCents != SecondPrice || !M->AcceptCheckoutPayment(*Till)) return false;
        if (Session.State == ECheckoutState::CardProcessing) return M->SubmitCheckoutCard(*Till, SecondPrice);
        if (Session.State != ECheckoutState::CashChange) return false;
        int32 Left = Session.RequiredChangeCents;
        for (const int32 Value : FCheckoutSession::Denominations)
            while (Left >= Value)
            {
                if (!M->ChangeCheckoutCash(*Till, Value, false)) return false;
                Left -= Value;
            }
        return M->ConfirmCheckoutCash(*Till);
    }

    bool Tick(float)
    {
        auto* M = GM.Get();
        if (!M || !Spawner.IsValid() || !Shelf.IsValid() || !Till.IsValid() || !Articles.IsValid()) return Finish(false, TEXT("Monde ou mobilier indisponible"));
#if CSV_PROFILER
        if (CsvFile.IsValid())
        {
            if (!CsvFile.IsReady()) return M->GetWorld()->GetTimeSeconds() <= Deadline || Finish(false, TEXT("Écriture CSV expirée"));
            const FString File = CsvFile.Get();
            if (IFileManager::Get().FileSize(*File) <= 0) return Finish(false, TEXT("CSV vide ou absent"));
            UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_CSV_WRITTEN %s"), *File);
            return Finish(true, TEXT("Parcours et mesures enregistrés"));
        }
        if (bProfiling && FCsvProfiler::IsCapturing())
        {
            const double Clock = FPlatformTime::Seconds();
            if (Clock - LastMemorySample >= .5)
            {
                LastMemorySample = Clock;
                ProcessMiB = float(FPlatformMemory::GetStats().UsedPhysical / (1024. * 1024.));
            }
            CSV_CUSTOM_STAT_GLOBAL(CustomerFlowProcessMiB, ProcessMiB, ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT_GLOBAL(CustomerFlowVisitStep, int32(Step), ECsvCustomStatOp::Set);
        }
#endif
        auto* PC = M->GetWorld()->GetFirstPlayerController();
        auto* Player = PC ? Cast<AMarketCharacter>(PC->GetPawn()) : nullptr;
        if (!Player || M->GetWorld()->GetTimeSeconds() > Deadline) return Finish(false, TEXT("Délai ou joueur indisponible"));
        auto* C = Customer.Get();
        const auto& State = M->Economy().Get();
        const auto* Session = M->CheckoutSession(*Till);
        if (!C && Step != EVisitStep::Drain && Step != EVisitStep::FirstExit && Step != EVisitStep::FinalExit)
            return Finish(false, TEXT("Visite interrompue"));
        if (Step == EVisitStep::Drain)
        {
            if (M->ActiveCustomers() || M->QueueCount()) return true;
            if (const TCHAR* Error = Prepare(*Player)) return Finish(false, Error);
            FirstID = Customer->Id;
            Advance(EVisitStep::FirstPickup);
        }
        else if (Step == EVisitStep::FirstPickup || Step == EVisitStep::SecondPickup)
        {
            if (C->BasketItems.IsEmpty()) return true;
            const bool First = Step == EVisitStep::FirstPickup;
            const auto& Unit = C->BasketItems[0];
            if (C->BasketItems.Num() != 1 || Unit.ProductID != int32(Cereal) || !Unit.ProductMesh || Unit.FrozenPriceCents != (First ? FirstPrice : SecondPrice) ||
                Articles->GetInstanceCount() != 0 || M->DisplayedStock(Cereal) != 0 || M->Economy().ShelfCount(Cereal) != 1)
                return Finish(false, TEXT("Prise ISM, référence, prix figé ou réservation incohérents"));
            if (!M->SetProductPrice(Cereal, First ? SecondPrice : ChangedPrice)) return Finish(false, TEXT("Étiquette non modifiable"));
            if (First && !FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
            {
                if (!FramePickup(*PC, *Player, *C)) return Finish(false, TEXT("Paquet absent de la main au décollage"));
                PickupPhotoAt = M->GetWorld()->GetTimeSeconds() + .24;
            }
            Advance(First ? EVisitStep::FirstQueue : EVisitStep::SecondQueue);
        }
        else if (Step == EVisitStep::FirstQueue || Step == EVisitStep::SecondQueue)
        {
            if (PickupPhotoAt > 0.)
            {
                if (!FramePickup(*PC, *Player, *C)) return Finish(false, TEXT("Paquet masqué avant la photo du geste"));
                if (M->GetWorld()->GetTimeSeconds() < PickupPhotoAt) return true;
                MarketPlayQA::Screenshot(TEXT("CustomerFlow-Prise-Rayon"));
                PickupPhotoAt = 0.;
            }
            if (!Session || Session->State != ECheckoutState::Scanning) return true;
            const bool First = Step == EVisitStep::FirstQueue;
            if (Session->CustomerId != C->Id || M->CheckoutCustomer(*Till) != C || M->CheckoutQueueIndex(*Till, C) != 0 ||
                M->CheckoutQueueCount(*Till) != 1 || Session->Items.Num() != 1 || Session->Items[0].PriceCents != (First ? FirstPrice : SecondPrice) ||
                Player->IsOperatingCheckout() || M->IsCashierAssigned(*Till)) return Finish(false, TEXT("File, caisse libre ou prix du ticket incorrect"));
            if (First) C->MaxQueuePatienceSeconds = C->CurrentQueueWaitSeconds + .65f;
            else M->UseCheckout(*Till);
            Advance(First ? EVisitStep::FirstAbandon : EVisitStep::Pay);
        }
        else if (Step == EVisitStep::FirstAbandon)
        {
            if (C->AIState != ECustomerAIState::LeavingStore) return true;
            if (!C->BasketItems.IsEmpty() || C->CarriedBagMesh->IsVisible() || Articles->GetInstanceCount() != 1 || M->DisplayedStock(Cereal) != 1 ||
                M->QueueCount() || Session || State.Cash != Cash || State.Sold != Sold || State.CheckoutReceipts != Receipts ||
                State.Reputation != FMath::Max<int64>(0, Reputation - 5)) return Finish(false, TEXT("Abandon : restitution, réputation ou encaissement incorrect"));
            Advance(EVisitStep::FirstExit);
        }
        else if (Step == EVisitStep::Pay)
        {
            if (!Player->IsOperatingCheckout(Till.Get()) || !Session || !Settle(*Session)) return Finish(false, TEXT("Paiement de la session refusé"));
            if (C->AIState != ECustomerAIState::LeavingStore || State.CheckoutReceipts != Receipts + 1 || State.Cash != Cash + SecondPrice ||
                State.GrossSales != Revenue + SecondPrice || State.Sold != Sold + 1 || M->Economy().ShelfCount(Cereal) || M->QueueCount() ||
                M->SubmitCheckoutCard(*Till, SecondPrice) || M->ConfirmCheckoutCash(*Till)) return Finish(false, TEXT("Ticket unique, stock ou montant encaissé incorrect"));
            if (bBagPhoto)
            {
                MarketPlayQA::Key(EKeys::Escape);
                if (Player->IsOperatingCheckout()) return Finish(false, TEXT("Échap n’a pas rendu la vue joueur à la sortie de caisse"));
            }
            Advance(EVisitStep::Bag);
        }
        else if (Step == EVisitStep::Bag)
        {
            if (!C->CarriedBagMesh->IsVisible()) return true;
            if (!C->CarriedBagMesh->GetStaticMesh()) return Finish(false, TEXT("Sac sans maillage"));
            if (bBagPhoto)
            {
                const double Now = M->GetWorld()->GetTimeSeconds();
                if (BagPhotoAt == 0.) BagPhotoAt = Now + .35;
                const FVector Body = C->GetActorLocation();
                const FVector ToExit = (C->ExitLocation() - Body).GetSafeNormal2D();
                const FVector Side = FVector::CrossProduct(FVector::UpVector, ToExit);
                const FVector View = Body + ToExit * 65. + Side * 165.;
                FramePhoto(*PC, *Player, View, FMath::Lerp(Body + FVector(0,0,102.), C->CarriedBagMesh->Bounds.Origin, .4));
                if (Now < BagPhotoAt) return true;
                MarketPlayQA::Screenshot(TEXT("CustomerFlow-Sortie-Sac"));
            }
            Advance(EVisitStep::FinalExit);
        }
        else
        {
            if (C)
            {
                bSawOutside |= FVector::DistSquared2D(C->GetActorLocation(), C->ExitLocation()) < FMath::Square(115.);
                return true;
            }
            if (!bSawOutside || M->ActiveCustomers() || M->QueueCount()) return Finish(false, TEXT("Sortie physique ou libération du spawner incomplète"));
            if (Step == EVisitStep::FirstExit)
            {
#if CSV_PROFILER
                if (!BeginProfile(*M->GetWorld())) return Finish(false, TEXT("Profil CSV concurrent ou résolution demandée indisponible"));
#endif
                if (const TCHAR* Error = Spawn()) return Finish(false, Error);
                if (Customer->Id == FirstID) return Finish(false, TEXT("La deuxième visite réutilise le premier identifiant"));
                Advance(EVisitStep::SecondPickup);
            }
            else
            {
                if (State.CheckoutReceipts != Receipts + 1 || State.Reputation != FMath::Min<int64>(100, FMath::Max<int64>(0, Reputation - 5) + 2))
                    return Finish(false, TEXT("Bilan final"));
#if CSV_PROFILER
                if (bProfiling)
                {
                    if (!FCsvProfiler::IsCapturing()) return Finish(false, TEXT("Mesure CSV interrompue"));
                    EndProfile();
                    Deadline = M->GetWorld()->GetTimeSeconds() + 40.;
                    return CsvFile.IsValid() || Finish(false, TEXT("Écriture CSV indisponible"));
                }
#endif
                return Finish(true, TEXT("Bilan final"));
            }
        }
        return true;
    }
};

TWeakPtr<FCustomerFlowRun> CustomerFlowActive;
void StartCustomerFlowQA(const TArray<FString>&, UWorld* W)
{
    FString Suffix;
    auto* M = W ? W->GetAuthGameMode<AMarketGameMode>() : nullptr;
    if (!M || !W->IsGameWorld() || !W->GetMapName().Contains(TEXT("StoreV02")) || !M->IsStore() || !M->TransactionsAllowed() || CustomerFlowActive.IsValid() ||
        !FParse::Param(FCommandLine::Get(), TEXT("MarketReassortQA")) || !FParse::Value(FCommandLine::Get(), TEXT("saveddirsuffix="), Suffix) ||
        !Suffix.StartsWith(TEXT("ReassortQA")) || !FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA")))
    {
        UE_LOG(LogTemp, Error, TEXT("MARKET_CUSTOMER_FLOW_FAIL StoreV02 et sauvegarde de recette isolée requis"));
        return;
    }
    auto Run = MakeShared<FCustomerFlowRun>();
    Run->GM = M;
    Run->bBagPhoto = W->WorldType == EWorldType::PIE && FParse::Param(FCommandLine::Get(), TEXT("MarketCustomerFlowPhotos"))
        && !FParse::Param(FCommandLine::Get(), TEXT("nullrhi"));
    for (TActorIterator<AStoreCustomerSpawner> It(W); It; ++It) { Run->Spawner = *It; break; }
    for (TActorIterator<AMarketFixture> It(W); It; ++It)
    {
        if (It->Station() == EMarketStation::Shelf && !Run->Shelf.IsValid()) Run->Shelf = *It;
        if (It->Station() == EMarketStation::Checkout && !Run->Till.IsValid()) Run->Till = *It;
    }
    FCheckoutProductData CerealData;
    if (Run->Shelf.IsValid() && FCheckoutProductData::TryCaptureCatalog(Cereal, FirstPrice, CerealData))
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Run->Shelf.Get());
        for (auto* Component : Components)
        {
            if (Component->GetStaticMesh() != CerealData.ProductMesh) continue;
            Run->Articles = Component;
            UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_ISM rayon=%s composant=%s maillage=%s"),
                *Run->Shelf->GetName(), *Component->GetName(), *Component->GetStaticMesh()->GetName());
            break;
        }
    }
    if (!Run->Spawner.IsValid() || !Run->Shelf.IsValid() || !Run->Till.IsValid() || !Run->Articles.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("MARKET_CUSTOMER_FLOW_FAIL mobilier ou spawner introuvable"));
        return;
    }
    Run->PreviousInterval = Run->Spawner->BaseSpawnInterval;
    Run->PreviousLimit = Run->Spawner->MaxConcurrentCustomers;
    const int32 Minutes = M->StoreClockMinutes();
    const int32 Hour = Minutes / 60 % 24;
    UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_SPAWNER maximum=%d intervalleBase=%.2f intervalleEffectif=%.2f heure=%02d:%02d période=%s affluence=%d"),
        Run->PreviousLimit, Run->PreviousInterval, Run->Spawner->SpawnIntervalForHour(Hour), Hour, Minutes % 60,
        Hour < 12 ? TEXT("matin") : TEXT("après-midi"), int32(Run->Spawner->IsRushAtHour(Hour)));
    Run->Spawner->BaseSpawnInterval = 3600.f;
    Run->Spawner->MaxConcurrentCustomers = 1;
    UE_LOG(LogTemp, Display, TEXT("MARKET_CUSTOMER_FLOW_TEST_SPAWNER maximum=1 intervalleEffectif=%.2f arrivées=2 manuelles"), Run->Spawner->SpawnIntervalForHour(Hour));
    if (M->StoreOpen()) M->ToggleStore();
    Run->Advance(EVisitStep::Drain);
    CustomerFlowActive = Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Dt) { return Run->Tick(Dt); }), .025f);
}
FAutoConsoleCommandWithWorldAndArgs CustomerFlowCommand(TEXT("Market.QA.CustomerFlow"), TEXT("Recette isolée de deux visites en magasin."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartCustomerFlowQA));
}
#endif
