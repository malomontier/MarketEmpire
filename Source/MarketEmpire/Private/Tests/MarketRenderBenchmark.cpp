#include "CoreMinimal.h"
#include "ProfilingDebugging/CsvProfiler.h"

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST && CSV_PROFILER
#include "MarketCustomer.h"
#include "MarketFixture.h"
#include "MarketGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
constexpr double CircuitSeconds = 24.;
constexpr double WarmupSeconds = 48.;
constexpr double MeasureSeconds = 72.;
constexpr Market::Product ColdProducts[] = {Market::Product::Cola, Market::Product::Orange,
    Market::Product::CitronVert, Market::Product::EauSource, Market::Product::ThePeche, Market::Product::EauMinerale};

struct FRenderBenchmark
{
    TWeakObjectPtr<UWorld> World;
    AMarketFixture* Shelf = nullptr;
    AMarketFixture* Fridge = nullptr;
    AActor* Bin = nullptr;
    ACameraActor* Camera = nullptr;
    APlayerController* Player = nullptr;
    FString Folder;
    int32 Expected[Market::ProductCount]{};
    FVector BottleTarget, PackTarget;
    double Started = 0., ProofStarted = 0.;
    bool bCsvStarted = false;
    bool bClosedFridge = false;
    TSharedFuture<FString> CsvFile;
    int32 Shot = 0;
    int32 Frames = 0;

    bool Finish(bool Success, const TCHAR* Message)
    {
        if (Success)
        {
            UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_PASS %s"), Message);
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("MARKET_RENDER_BENCH_FAIL %s"), Message);
        }
        if (World->WorldType == EWorldType::PIE)
        {
            if (Player) Player->ConsoleCommand(TEXT("quit"));
        }
        else FPlatformMisc::RequestExitWithStatus(false, Success ? 0 : 1, TEXT("MarketRenderBench"));
        return false;
    }

    void Fill(AMarketFixture& Fixture, bool Cold, const Market::Ledger& Ledger)
    {
        TArray<Market::ShelfSlot> Slots;
        Slots.SetNum(Market::SlotsPerFixture);
        for (int32 I = 0; I < Slots.Num(); ++I)
        {
            const auto SKU = Cold ? ColdProducts[I % UE_ARRAY_COUNT(ColdProducts)] :
                (I % 2 ? Market::Product::EauSourcePack6 : Market::Product::EauMineralePack6);
            const int32 Count = FMath::Min(Cold ? 32 : 5, AMarketFixture::SlotCapacity(SKU));
            Slots[I] = {int32(SKU), Count};
            Expected[Market::Index(SKU)] += Count;
            if (I == 2 * Market::Lanes + 1)
            {
                FVector& Target = Cold ? BottleTarget : PackTarget;
                Target = Fixture.SlotItemTarget(I, Cold ? Count - 1 : 0, SKU);
            }
        }
        Fixture.DisplaySlots(Slots, Ledger);
    }

    bool CheckInstances(bool LogCounts) const
    {
        int32 Counts[Market::ProductCount]{};
        for (auto* Fixture : {Shelf, Fridge})
        {
            TArray<UInstancedStaticMeshComponent*> Components;
            Fixture->GetComponents(Components);
            for (const auto* C : Components)
            {
                if (!C->IsRegistered() || !C->IsVisible() || !C->GetStaticMesh()) continue;
                for (auto SKU : Market::Catalog)
                {
                    const int32 Primary = SKU == Market::Product::Cola ? 0 : SKU == Market::Product::Cereals ? 1 : int32(SKU) + 2;
                    if (C->GetFName() != FName(*FString::Printf(TEXT("Articles_%d"), Primary))) continue;
                    const FString Mesh = Market::Definition(SKU).Mesh;
                    const FString Actual = C->GetStaticMesh()->GetName();
                    if (Actual == Mesh || Actual == Mesh + TEXT("_CorpsRayon"))
                        Counts[Market::Index(SKU)] += C->GetInstanceCount();
                }
            }
        }
        int32 Bottles = 0, Packs = 0;
        for (auto SKU : Market::Catalog)
        {
            const int32 I = Market::Index(SKU);
            if (LogCounts) UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_SKU sku=%d mesh=%s expected=%d instances=%d"),
                I, Market::Definition(SKU).Mesh, Expected[I], Counts[I]);
            if (Counts[I] != Expected[I] || (SKU != Market::Product::Cereals && Counts[I] == 0)) return false;
            if (Market::IsSixPack(SKU)) Packs += Counts[I]; else Bottles += Counts[I];
        }
        if (LogCounts) UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_LOAD bottles=%d packs=%d customers=2"), Bottles, Packs);
        return Bottles >= 400 && Packs >= 48;
    }

    bool Prepare()
    {
        auto* W = World.Get();
        auto* Mode = W->GetAuthGameMode<AMarketGameMode>();
        if (!Mode || !Mode->IsStore() || !Mode->TransactionsAllowed() || Mode->Economy().Get().Orders)
            return Finish(false, TEXT("Magasin neuf isolé requis"));
        for (TActorIterator<AMarketFixture> It(W); It; ++It)
        {
            if (It->Station() == EMarketStation::Shelf) Shelf = *It;
            if (It->Station() == EMarketStation::Chiller) Fridge = *It;
        }
        for (TActorIterator<AActor> It(W); It; ++It) if (It->ActorHasTag(TEXT("MarketRecycleBin"))) { Bin = *It; break; }
        if (!Shelf || !Fridge || !Bin) return Finish(false, TEXT("Mobilier de mesure introuvable"));
        Folder = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RenderBench")));
        if (IFileManager::Get().DirectoryExists(*Folder) || !IFileManager::Get().MakeDirectory(*Folder, true))
            return Finish(false, TEXT("Choisir un nouveau suffixe de mesure"));
        if (Mode->StoreOpen()) Mode->ToggleStore();
        Fill(*Shelf, false, Mode->Economy());
        Fill(*Fridge, true, Mode->Economy());
        bClosedFridge = FParse::Param(FCommandLine::Get(), TEXT("MarketBenchClosedFridge"));
        if (!bClosedFridge) Fridge->ToggleColdDoors();
        int32 Index = 0;
        for (auto* Fixture : {Shelf, Fridge})
        {
            const FVector At = Fixture->GetActorTransform().TransformPosition(FVector(-107, Index ? -105 : 105, 0));
            auto* Customer = W->SpawnActor<AMarketCustomer>(At, FRotator::ZeroRotator);
            if (!Customer) return Finish(false, TEXT("Client de mesure introuvable"));
            ++Index;
            Customer->Initialize(100 + Index, 110, Index);
            Customer->Face(Fixture->GetActorLocation());
            Customer->SetBasketFilled(true, Index == 1);
        }
        if (!CheckInstances(true)) return Finish(false, TEXT("Charge des instances insuffisante"));
        Camera = W->SpawnActor<ACameraActor>();
        if (!Camera) return Finish(false, TEXT("Caméra de mesure indisponible"));
        Camera->GetCameraComponent()->SetFieldOfView(67.f);
        Camera->GetCameraComponent()->bConstrainAspectRatio = false;
        Player->SetViewTarget(Camera);
        if (auto* HUD = Player->GetHUD()) HUD->bShowHUD = false;
        if (auto* Settings = UGameUserSettings::GetGameUserSettings()) Settings->SetVSyncEnabled(false);
        for (const auto& Setting : {TPair<const TCHAR*, int32>(TEXT("t.MaxFPS"), 0),
            TPair<const TCHAR*, int32>(TEXT("r.VSync"), 0), TPair<const TCHAR*, int32>(TEXT("r.GPUCsvStatsEnabled"), 1)})
        {
            auto* Var = IConsoleManager::Get().FindConsoleVariable(Setting.Key);
            if (!Var) return Finish(false, Setting.Key);
            Var->Set(Setting.Value, ECVF_SetByConsole);
            if (Var->GetInt() != Setting.Value) return Finish(false, Setting.Key);
        }
        int32 X, Y;
        Player->GetViewportSize(X, Y);
        const auto* ViewportClient = W->GetGameViewport();
        if (!ViewportClient || !ViewportClient->Viewport) return Finish(false, TEXT("Viewport indisponible"));
        const auto Size = ViewportClient->Viewport->GetSizeXY();
        UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_VIEWPORT player=%dx%d viewport=%dx%d vsync=0 maxfps=0 gpucsv=1 folder=%s"),
            X, Y, Size.X, Size.Y, *Folder);
        int32 RequestedX = 0, RequestedY = 0;
        if (!FParse::Value(FCommandLine::Get(), TEXT("ResX="), RequestedX) ||
            !FParse::Value(FCommandLine::Get(), TEXT("ResY="), RequestedY) ||
            !((RequestedX == 1920 && RequestedY == 1080) || (RequestedX == 2560 && RequestedY == 1440)) ||
            Size.X != RequestedX || Size.Y != RequestedY || X != RequestedX || Y != RequestedY)
            return Finish(false, TEXT("Le viewport doit correspondre à -ResX/-ResY en 1080p ou 1440p"));
        Started = FPlatformTime::Seconds();
        return true;
    }

    void SetCamera(int32 Section, double Travel)
    {
        FVector Eye, Target;
        if (Section == 0)
        {
            Target = (Fridge->GetActorLocation() + Shelf->GetActorLocation()) * .5 + FVector(0, 0, 105);
            Eye = Target + Shelf->GetActorTransform().TransformVectorNoScale(FVector(-345., FMath::Lerp(-78., 78., Travel), 48.));
        }
        else if (Section == 3)
        {
            Target = Bin->GetActorTransform().TransformPosition(FVector(0, 0, 90));
            Eye = Bin->GetActorTransform().TransformPosition(FVector(191, FMath::Lerp(-85., 25., Travel), 165));
        }
        else
        {
            const auto* Fixture = Section == 1 ? Fridge : Shelf;
            Target = Section == 1 ? BottleTarget : PackTarget;
            const auto Shift = FVector(Section == 1 ? -78. : -122., FMath::Lerp(-61., 0., Travel), Section == 1 ? 4. : 17.);
            Eye = Target + Fixture->GetActorTransform().TransformVectorNoScale(Shift);
        }
        Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
    }

    void Circuit(double Time)
    {
        const double Phase = FMath::Fmod(Time, CircuitSeconds);
        const int32 Section = FMath::Clamp(int32(Phase / 6.), 0, 3);
        SetCamera(Section, FMath::Clamp((Phase - Section * 6.) / 4., 0., 1.));
        CSV_CUSTOM_STAT_GLOBAL(MarketBenchSection, Section, ECsvCustomStatOp::Set);
    }

    bool Proof()
    {
        static const TCHAR* Names[] = {TEXT("Ensemble"), TEXT("Packs"), TEXT("Etiquette-Mouvement"), TEXT("Etiquette-Arret"), TEXT("Etiquette-FixeA"),
            TEXT("Etiquette-FixeB"), TEXT("Benne-Arret"), TEXT("Benne-FixeA"), TEXT("Benne-FixeB")};
        static constexpr double Times[] = {3., 6., 9., 11., 14., 15., 21., 24., 25.};
        const double T = FPlatformTime::Seconds() - ProofStarted;
        if (Shot == UE_ARRAY_COUNT(Names))
        {
            if (FScreenshotRequest::IsScreenshotRequested()) return true;
            for (auto* Name : Names)
                if (IFileManager::Get().FileSize(*FPaths::Combine(Folder, FString(Name) + TEXT(".png"))) <= 0)
                    return Finish(false, TEXT("Capture manquante"));
            return Finish(CheckInstances(false), TEXT("CSV et neuf captures terminés"));
        }
        const int32 Section = Shot == 0 ? 0 : Shot == 1 ? 2 : Shot < 6 ? 1 : 3;
        const double Travel = Section == 1 ? (T - 7.) / 4. : Section == 3 ? (T - 17.) / 4. : 1.;
        SetCamera(Section, FMath::Clamp(Travel, 0., 1.));
        if (T >= Times[Shot] && !FScreenshotRequest::IsScreenshotRequested())
        {
            const FString Path = FPaths::Combine(Folder, FString(Names[Shot]) + TEXT(".png"));
            if (Player->PlayerCameraManager) Player->PlayerCameraManager->UpdateCamera(0.f);
            FScreenshotRequest::RequestScreenshot(Path, false, false, false, FIntRect(), true);
            UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_SHOT name=%s eye=%s rot=%s"), Names[Shot],
                *Camera->GetActorLocation().ToString(), *Camera->GetActorRotation().ToString());
            ++Shot;
        }
        return true;
    }

    bool Tick(float)
    {
        if (!World.IsValid()) return false;
        if (!World->HasBegunPlay()) return true;
        if (!Camera)
        {
            Player = World->GetFirstPlayerController();
            if (!Player || !Player->GetPawn() || !World->GetGameViewport()) return true;
            if (!Prepare()) return false;
        }
        if (CsvFile.IsValid())
        {
            if (!CsvFile.IsReady()) return true;
            if (!ProofStarted)
            {
                const FString Filename = CsvFile.Get();
                if (IFileManager::Get().FileSize(*Filename) <= 0) return Finish(false, TEXT("CSV introuvable"));
                UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_CSV frames=%d file=%s"), Frames, *Filename);
                ProofStarted = FPlatformTime::Seconds();
            }
            return Proof();
        }
        const double Elapsed = FPlatformTime::Seconds() - Started;
        if (!bCsvStarted && Elapsed >= WarmupSeconds)
        {
            if (!CheckInstances(false)) return Finish(false, TEXT("Charge modifiée pendant la chauffe"));
            if (Fridge->HasColdAccess() == bClosedFridge) return Finish(false, TEXT("Position des portes inattendue"));
            UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_FRIDGE closed=%d"), bClosedFridge);
            if (FCsvProfiler::IsCapturing()) return Finish(false, TEXT("Profil CSV concurrent"));
            for (const TCHAR* Key : {TEXT("r.ScreenPercentage"), TEXT("r.DynamicRes.OperationMode"),
                TEXT("r.Lumen.HardwareRayTracing.LightingMode"), TEXT("r.MegaLights.DownsampleMode"),
                TEXT("r.MegaLights.NumSamplesPerPixel"), TEXT("r.Lumen.Reflections.ScreenTraces"),
                TEXT("r.LumenScene.SurfaceCache.CardCapturesPerFrame"), TEXT("me.Optics.OpaqueShelfLiquids"),
                TEXT("me.Optics.ShelfSecondaryRayTracing")})
            {
                if (const auto* Var = IConsoleManager::Get().FindConsoleVariable(Key))
                    UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_SETTING %s=%s"), Key, *Var->GetString());
            }
            FCsvProfiler::Get()->BeginCapture(-1, Folder, TEXT("RenderBench"));
            bCsvStarted = true;
            Started = FPlatformTime::Seconds();
            UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_MEASURE warmup=48 duration=72"));
            Circuit(0.);
            return true;
        }
        if (bCsvStarted && Elapsed >= MeasureSeconds)
        {
            if (!FCsvProfiler::IsCapturing() || !CheckInstances(false) || Fridge->HasColdAccess() == bClosedFridge)
                return Finish(false, TEXT("Mesure interrompue"));
            CsvFile = FCsvProfiler::Get()->EndCapture();
            if (!CsvFile.IsValid()) return Finish(false, TEXT("Écriture du profil indisponible"));
        }
        else
        {
            Circuit(Elapsed);
            if (bCsvStarted) ++Frames;
        }
        return true;
    }
};

void StartBenchmark(const FActorsInitializedParams& Params)
{
    auto* W = Params.World;
    if (!FParse::Param(FCommandLine::Get(), TEXT("MarketRenderBench")) || !W ||
        (W->WorldType != EWorldType::Game && W->WorldType != EWorldType::PIE) || !W->GetMapName().EndsWith(TEXT("StoreV02"))) return;
    FString Suffix;
    if (!FParse::Value(FCommandLine::Get(), TEXT("saveddirsuffix="), Suffix) || !Suffix.StartsWith(TEXT("RenderBench"))
        || !FPaths::ProjectSavedDir().Contains(TEXT("Saved_") + Suffix + TEXT("/")))
    {
        UE_LOG(LogTemp, Error, TEXT("MARKET_RENDER_BENCH_FAIL suffixe isolé RenderBench requis"));
        return;
    }
    auto Run = MakeShared<FRenderBenchmark>();
    Run->World = W;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Dt) { return Run->Tick(Dt); }));
    UE_LOG(LogTemp, Display, TEXT("MARKET_RENDER_BENCH_ARMED %s"), *Suffix);
}

const FDelegateHandle BenchRegistration = FWorldDelegates::OnWorldInitializedActors.AddStatic(&StartBenchmark);
}
#endif
