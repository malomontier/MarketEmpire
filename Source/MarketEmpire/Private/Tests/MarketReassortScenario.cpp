#include "MarketCharacter.h"
#include "MarketCustomer.h"
#include "MarketDroppedCarton.h"
#include "MarketFixture.h"
#include "MarketOakDisplays.h"
#include "MarketGameMode.h"

#if WITH_EDITOR
#include "Tests/MarketPlayInteraction.h"
#include "Tests/MarketTerminalFixture.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
struct FReassortScenario
{
    enum class EPhase
    {
        Order, Pickup, StartOpening, WatchOpening, WatchThrow, PushDropped, FocusDropped, PickDropped,
        RejectFullBin, DiscardEmptyPack, InspectPack, Resume, FillCereals, SelectCola, OrderCola, PickupCola, RejectDryCola, RejectClosedCold, OpenCold, FillCola, WithdrawCold, RestoreCold, PriceTag, CloseCold, HoldFullShelf, AwaitCheckout, PhotographBasket, VerifyCheckout
    };

    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AMarketGameMode> GM;
    TWeakObjectPtr<AMarketCharacter> Player;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<AMarketFixture> Stations[6];
    EPhase Phase=EPhase::Order;
    double NextAt=0.0, Deadline=0.0, ReleaseAt=-1.0;
    FVector GroundBeforePush=FVector::ZeroVector;
    int64 Pack=0;
    int32 PackOrdersSent=0;
    int32 StoragePhase=0;
    bool bStorageQA=false;
    bool bTerminalQA=false;
    bool bSaleQA=false;
    enum class ESale { CloseForStock,Desk,Add,Submit,LeaveDesk,Receive,Stock,Open,AwaitCustomer,Pay,Close,Finish };
    ESale Sale=ESale::CloseForStock;
    Market::State TerminalStart;
    int32 TerminalPhase=0;
    bool bStorageReload=false;
    Market::State StorageStart;
    Market::State BeforeSale;
    int32 BasketCereals=0, BasketCola=0, SalesTested=0, Selections=0;
    Market::Product ColdSKU=Market::Product::Cola;
    const TCHAR* ColdShortName() const
    {
        switch(ColdSKU)
        {
            case Market::Product::Orange: return TEXT("ORANGE");
            case Market::Product::CitronVert: return TEXT("CITRON VERT");
            case Market::Product::EauSource: return TEXT("EAU SOURCE");
            case Market::Product::ThePeche: return TEXT("TH\u00C9 P\u00CACHE");
            case Market::Product::EauMinerale: return TEXT("EAU MIN\u00C9RALE");
            default: return TEXT("COLA");
        }
    }
    double ShelfCaptureLimit=0.0;
    bool bSawOpenFlight=false, bSawThrow=false, bSawCola=false, bSentInteraction=false, bClosedForTest=false, bCapturedShelf=false, bCapturedBasket=false;
    FKey PressedKey=EKeys::E;

    bool Fail(const TCHAR* Reason)
    {
        if(bSaleQA)
        {
            MarketPlayQA::Screenshot(TEXT("VenteTerminal-Echec"));
            UE_LOG(LogTemp,Error,TEXT("MARKET_SALE_QA_FAIL step=%d %s"),int32(Sale),Reason);
        }
        if(auto* PC=Controller.Get(); PC && ReleaseAt>=0.0) Key(*PC,PressedKey,IE_Released);
        if(const auto* M=GM.Get())
        {
            const auto& S=M->Economy().Get();
            UE_LOG(LogTemp,Error,TEXT("MARKET_REASSORT_QA FAIL phase=%d %s orders=%lld pending=%lld carton=%lld shelf=%lld status=%s"),
                int32(Phase),Reason,static_cast<long long>(S.Orders),static_cast<long long>(S.Pending),
                static_cast<long long>(S.Carried),static_cast<long long>(S.Shelf),*M->Message());
        }
        else UE_LOG(LogTemp,Error,TEXT("MARKET_REASSORT_QA FAIL %s"),Reason);
        return false;
    }

    static void Key(APlayerController& PC,const FKey& Input,EInputEvent Event)
    {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(Input,Event,Event==IE_Pressed?1.f:0.f,
            -1,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()));
    }

    void Aim(APlayerController& PC, AMarketCharacter& Pawn, const AMarketFixture& Fixture,float Height,float Distance=151.f,float Across=0.f)
    {
        const FVector Station=Fixture.GetActorLocation();
        const FVector Shift=Fixture.GetActorRightVector()*Across;
        const FVector At=Station+Shift-Fixture.GetActorForwardVector()*Distance+FVector(0,0,89.f);
        Pawn.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        const FVector Eye=Camera?Camera->GetComponentLocation():At+FVector(0,0,66.f);
        const double FaceX=Fixture.StorageType().IsSet()?MarketOakDisplays::PricePosition(Fixture.Station(),0,0).X:0.;
        const FVector Target=Station+Shift+FVector(0,0,Height)+Fixture.GetActorForwardVector()*FaceX;
        PC.SetControlRotation((Target-Eye).Rotation());
    }

    void AimSlot(APlayerController& PC, AMarketCharacter& Pawn, const AMarketFixture& Fixture,int32 Slot,float Distance,bool bPrice=false)
    {
        const int32 Row=Slot/Market::Lanes;
        const auto Price=MarketOakDisplays::PricePosition(Fixture.Station(),Row,Slot%Market::Lanes);
        Aim(PC,Pawn,Fixture,bPrice?Price.Z:MarketOakDisplays::Level(Fixture.Station(),Row)+12.,Distance,Price.Y);
    }

    bool Interact(APlayerController& PC, AMarketCharacter& Pawn, const AMarketFixture& Fixture,float Height,double Now)
    {
        if(bSentInteraction) return true;
        if(Pawn.FocusedFixture()!=&Fixture)
        {
            Aim(PC,Pawn,Fixture,Height,Fixture.Accepts(true)?110.f:151.f);
            return false;
        }
        Tap(PC,EKeys::E,Now);
        bSentInteraction=true;
        return true;
    }

    void Refill(APlayerController& PC, AMarketCharacter& Pawn, const AMarketFixture& Fixture, AMarketGameMode& M,
        int32 Deck,double Now)
    {
        if(Pawn.IsRestocking()||ReleaseAt>=0.||Now<NextAt) return;
        for(int32 Lane=0;Lane<Market::Lanes;++Lane)
        {
            const int32 Slot=Deck*Market::Lanes+Lane;
            if(M.RestockSlot(Fixture,Slot)==INDEX_NONE) continue;
            AimSlot(PC,Pawn,Fixture,Slot,Fixture.Accepts(true)?110.f:151.f);
            if(Pawn.FocusedFixture()==&Fixture && Pawn.FocusedShelfSlot()==Slot)
            {
                if(Fixture.Accepts(true))
                {
                    Tap(PC,EKeys::LeftMouseButton,Now);
                    ReleaseAt=Now+.60;
                }
                else Tap(PC,EKeys::E,Now);
                NextAt=Now+.25;
            }
            return;
        }
    }

    void Tap(APlayerController& PC,const FKey& InKey,double Now)
    {
        PressedKey=InKey;
        Key(PC,PressedKey,IE_Pressed);
        ReleaseAt=Now+.10;
    }

    static ADroppedMarketCarton* FindDropped(UWorld* W)
    {
        for(TActorIterator<ADroppedMarketCarton> It(W);It;++It) return *It;
        return nullptr;
    }

    static void AimDropped(APlayerController& PC,const AMarketCharacter& Pawn,const ADroppedMarketCarton& Actor)
    {
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        if(Camera) PC.SetControlRotation((Actor.GetActorLocation()-Camera->GetComponentLocation()).Rotation());
    }
    void To(EPhase NewPhase,double Now,double Hold=.13)
    {
        Phase=NewPhase;
        bSentInteraction=false;
        NextAt=Now+Hold;
        Deadline=Now+FMath::Max(10.0,Hold+6.0);
    }

    static int VisibleParts(const AActor& Pawn,const TCHAR* Prefix,bool bMustBeRotated=false,const TCHAR* Asset=nullptr)
    {
        TArray<UStaticMeshComponent*> Pieces;
        Pawn.GetComponents<UStaticMeshComponent>(Pieces);
        int32 Count=0;
        for(const auto* Mesh:Pieces)
        {
            if(Mesh && Mesh->GetName().StartsWith(Prefix) && Mesh->GetStaticMesh() && Mesh->IsVisible()
                && (!Asset || Mesh->GetStaticMesh()->GetName().Equals(Asset))
                && (!bMustBeRotated || !Mesh->GetRelativeRotation().IsNearlyZero(10.f))) ++Count;
        }
        return Count;
    }

    bool bCapturedPickup=false;

    bool HasCartonLabel(AActor& Actor,const TCHAR* Word,int32 Remaining)
    {
        TArray<UTextRenderComponent*> Labels;
        Actor.GetComponents(Labels);
        for(const auto* Label:Labels)
            if(Label&&Label->IsVisible()&&Label->GetName().StartsWith(TEXT("ContenuCarton_Texte"))
                &&Label->Text.ToString().Contains(Word)&&Label->Text.ToString().Contains(FString::Printf(TEXT("%d RESTANT"),Remaining)))
                return true;
        return false;
    }


    void AimAtBin(APlayerController& PC,AMarketCharacter& Pawn,const AActor& Bin)
    {
        const FVector At=Bin.GetActorLocation()+Bin.GetActorForwardVector()*238.+FVector(0,0,89);
        Pawn.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        if(Camera) PC.SetControlRotation((Bin.GetActorLocation()+FVector(0,0,90)-Camera->GetComponentLocation()).Rotation());
    }

    bool TickAmbientPack(AMarketGameMode& M, AMarketCharacter& Pawn,APlayerController& PC,AMarketFixture& Order,
        AMarketFixture& Delivery,AMarketFixture& Shelf,AMarketFixture& Cold,AMarketFixture& Checkout,double Now)
    {
        const auto SKU=ColdSKU;
        const int32 TargetOrders=FParse::Param(FCommandLine::Get(),TEXT("MarketBatchQA"))?3:1;
        auto PalletInstances=[&Delivery]()
        {
            TArray<UInstancedStaticMeshComponent*> Instances;
            Delivery.GetComponents(Instances);
            for(const auto* C:Instances) if(C->GetStaticMesh() && C->GetStaticMesh()->GetFName()==TEXT("SM_ME_CartonLivraison_Archive")) return C->GetInstanceCount();
            return 0;
        };
        const auto& L=M.Economy();
        const auto& S=L.Get();
        switch(Phase)
        {
        case EPhase::Order:
            if(!bClosedForTest)
            {
                if(M.StoreOpen()) M.ToggleStore();
                bClosedForTest=true; Deadline=Now+25.;
            }
            if(M.ActiveCustomers()) break;
            if(Pawn.FocusedFixture()!=&Order) { Aim(PC,Pawn,Order,105.f); break; }
            if(Selections<int32(SKU)) { Tap(PC,EKeys::R,Now); ++Selections; NextAt=Now+.24; break; }
            if(PackOrdersSent<TargetOrders && S.Orders==PackOrdersSent && ReleaseAt<0.)
            {
                Tap(PC,EKeys::E,Now); ++PackOrdersSent; NextAt=Now+.25; break;
            }
            if(S.Orders==TargetOrders)
            {
                if(S.Pending!=1||S.PendingProduct!=SKU||S.Cash!=L.GetRules().InitialCash-TargetOrders*L.OrderCost(SKU)
                    || L.PendingCartons()!=std::size_t(TargetOrders) || PalletInstances()!=TargetOrders)
                    return Fail(TEXT("Expected all warehouse orders paid and visible as separate cartons"));
                if(TargetOrders>1) UE_LOG(LogTemp,Display,TEXT("ME_PALLET_MULTI_VISUAL_OK %d"),PalletInstances());
                To(EPhase::Pickup,Now);
            }
            break;
        case EPhase::Pickup:
            if(TargetOrders>1 && !bCapturedPickup)
            {
                Aim(PC,Pawn,Delivery,67.f,170.f);
                if(GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now+1.<Deadline) break;
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Palette-Trois-Cartons.png")),true,false,false,FIntRect(),true);
                bCapturedPickup=true; NextAt=Now+.5; break;
            }
            if(Interact(PC,Pawn,Delivery,42.f,Now)&&S.Carried==1&&S.CarriedProduct==SKU)
            {
                if(L.PendingCartons()!=std::size_t(TargetOrders-1) || PalletInstances()!=TargetOrders-1) return Fail(TEXT("Pickup must remove only one carton"));
                if(!HasCartonLabel(Pawn,SKU==Market::Product::EauMineralePack6?TEXT("PACK MINERAL"):TEXT("PACK EAU"),1)) return Fail(TEXT("Parcel label must show a six-pack"));
                To(EPhase::RejectFullBin,Now);
            }
            break;
        case EPhase::RejectFullBin:
        {
            auto* W=World.Get();
            const AActor* Bin=nullptr;
            for(TActorIterator<AActor> It(W);It;++It) if(It->ActorHasTag(TEXT("MarketRecycleBin"))) { Bin=*It; break; }
            if(!Bin || Bin->GetActorLocation().X>=-718) return Fail(TEXT("Exterior recycling station not found"));
            if(!bSentInteraction)
            {
                AimAtBin(PC,Pawn,*Bin);
                if(Pawn.FocusedRecycleBin()!=Bin) break;
                Tap(PC,EKeys::E,Now); bSentInteraction=true; NextAt=Now+.25; break;
            }
            if(S.Carried!=1 || S.CarriedProduct!=SKU) return Fail(TEXT("Bin must reject loaded box"));
            UE_LOG(LogTemp,Display,TEXT("ME_BIN_REJECTS_STOCK"));
            To(EPhase::RejectClosedCold,Now);
            break;
        }
        case EPhase::RejectClosedCold:
            Aim(PC,Pawn,Cold,114.f,135.f,-23.f);
            if(Pawn.FocusedFixture()!=&Cold) break;
            if(!bSentInteraction) { Tap(PC,EKeys::F,Now); bSentInteraction=true; break; }
            if(Cold.HasColdAccess()) To(EPhase::RejectDryCola,Now);
            break;
        case EPhase::RejectDryCola:
            if(!bSentInteraction) { Tap(PC,EKeys::LeftMouseButton,Now); bSentInteraction=true; break; }
            if(M.RestockSlot(Cold,Pawn.FocusedShelfSlot())!=INDEX_NONE || Pawn.IsRestocking() || S.Carried!=1)
                return Fail(TEXT("Even open fridge must refuse an ambient pack"));
            To(EPhase::FillCereals,Now);
            break;
        case EPhase::FillCereals:
            if(!bSentInteraction)
            {
                AimSlot(PC,Pawn,Shelf,2*Market::Lanes,142.f);
                if(Pawn.FocusedFixture()!=&Shelf || Pawn.FocusedShelfSlot()!=2*Market::Lanes) break;
                Tap(PC,EKeys::LeftMouseButton,Now);
                bSentInteraction=true;
                break;
            }
            if(L.ShelfCount(SKU)==1)
            {
                if(S.Carried || !S.EmptyCarriedCarton || M.DeckStock(SKU,2)!=1 || L.ShelfCount(Market::Product::EauSource))
                    return Fail(TEXT("Exactly one pack placed on dry shelf; singles unchanged"));
                TArray<UInstancedStaticMeshComponent*> Instances;
                Shelf.GetComponents(Instances);
                const FString ExpectedMesh = Market::Definition(SKU).Mesh;
                const FName Primary(*FString::Printf(TEXT("Articles_%d"), int32(SKU) + 2));
                if(!Instances.ContainsByPredicate([&](const auto* C){return C->GetFName()==Primary && C->GetStaticMesh()
                    && (C->GetStaticMesh()->GetName()==ExpectedMesh || C->GetStaticMesh()->GetName()==ExpectedMesh+TEXT("_CorpsRayon")) && C->GetInstanceCount()==1;}))
                    return Fail(TEXT("Expected one rendered six-pack instance on the actual dry fixture"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_EAU_PACK_QA DRY_ONLY"));
                To(EPhase::HoldFullShelf,Now,2.0);
            }
            break;
        case EPhase::HoldFullShelf:
            if(!bSentInteraction) { Tap(PC,EKeys::C,Now); bSentInteraction=true; NextAt=Now+1.35; break; }
            To(EPhase::DiscardEmptyPack,Now);
            break;
        case EPhase::DiscardEmptyPack:
        {
            if(!bSentInteraction)
            {
                auto* W=World.Get();
                const AActor* Bin=nullptr;
                for(TActorIterator<AActor> It(W);It;++It) if(It->ActorHasTag(TEXT("MarketRecycleBin"))) { Bin=*It; break; }
                if(!Bin) return Fail(TEXT("Expected recycling station"));
                AimAtBin(PC,Pawn,*Bin);
                if(Pawn.FocusedRecycleBin()!=Bin) break;
                if(GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now+1.<Deadline) break;
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Benne-Exterieure.png")),true,false,false,FIntRect(),true);
                Tap(PC,EKeys::G,Now); bSentInteraction=true; NextAt=Now+.85; break;
            }
            if(L.HasCartonInHands() || L.HasCartonOnGround() || L.ShelfCount(SKU)!=1 || FindDropped(World.Get()))
                return Fail(TEXT("One closed empty carton goes into bin; stock unaffected"));
            UE_LOG(LogTemp,Display,TEXT("ME_BIN_RECYCLED_EMPTY"));
            Aim(PC,Pawn,Shelf,107.f,132.f,-23.f);
            const FVector Offset=Shelf.GetActorRightVector()*42.;
            Pawn.SetActorLocation(Pawn.GetActorLocation()+Offset,false,nullptr,ETeleportType::TeleportPhysics);
            const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
            if(Camera) PC.SetControlRotation((Shelf.SlotItemTarget(2*Market::Lanes,0,SKU)-Camera->GetComponentLocation()).Rotation());
            To(EPhase::InspectPack,Now,1.2);
            Deadline=Now+30.;
            break;
        }
        case EPhase::InspectPack:
            if(GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now+1.<Deadline) break;
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Pack-En-Rayon.png")),true,false,false,FIntRect(),true);
            To(EPhase::AwaitCheckout,Now,1.3);
            Deadline=Now+55.;
            break;
        case EPhase::AwaitCheckout:
            if(!M.StoreOpen()) M.ToggleStore();
            if(!S.Sold && M.CustomerReady()) Interact(PC,Pawn,Checkout,100.f,Now);
            if(S.Sold)
            {
                if(S.Sold!=1 || L.ShelfCount(SKU)!=0||S.Cash!=L.GetRules().InitialCash-TargetOrders*L.OrderCost(SKU)+L.Price(SKU))
                    return Fail(TEXT("One domestic ambient pack sold at its own price"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_EAU_PACK_QA PASS one packed SKU, ambient, one sale, prices distinct"));
                return false;
            }
            break;
        default: return Fail(TEXT("Unexpected pack stage"));
        }
        return true;
    }

    bool TickStorage(AMarketGameMode& M,AMarketCharacter& Pawn,APlayerController& PC,AMarketFixture& Shelf,AMarketFixture& Cold,double Now)
    {
        const auto& L=M.Economy();
        const auto& S=L.Get();
        if(Now>Deadline) return Fail(TEXT("Storage scenario timed out"));
        if(Now<NextAt) return true;
        if(bStorageReload)
        {
            int32 GroundActors=0;
            for(TActorIterator<ADroppedMarketCarton> It(World.Get());It;++It) if(It->IsReadyToPickUp()) ++GroundActors;
            if(S.Shelf!=49 || L.GroundCartons()!=2 || GroundActors!=2 || L.HasCartonInHands())
                return Fail(TEXT("Expected 49 on shelf and two cartons recreated on reload"));
            UE_LOG(LogTemp,Display,TEXT("ME_STORAGE_REOPEN_OK shelf=49 ground=2"));
            return false;
        }
        if(StoragePhase==0)
        {
            if(M.StoreOpen()) M.ToggleStore();
            if(M.ActiveCustomers()) return true;
            if(S.Shelf!=48 || !S.Carried || L.GroundCartons()!=1) return Fail(TEXT("Storage test state must start at 48 with a carton already down"));
            StorageStart=S;
            auto& Target=Shelf.Compatible(S.CarriedProduct)?Shelf:Cold;
            if(!Target.Compatible(S.CarriedProduct) || !Target.HasColdAccess()) return Fail(TEXT("Expected compatible open shelf"));
            for(int32 I=0;I<Market::SlotsPerFixture;++I)
            {
                if(M.RestockSlot(Target,I)==INDEX_NONE) continue;
                AimSlot(PC,Pawn,Target,I,145.f);
                if(Pawn.FocusedFixture()!=&Target || Pawn.FocusedShelfSlot()!=I || Pawn.FocusedPriceTag()!=INDEX_NONE) continue;
                Tap(PC,EKeys::LeftMouseButton,Now);
                StoragePhase=1;
                return true;
            }
            return true;
        }
        if(StoragePhase==1)
        {
            if(S.Shelf==48) return true;
            if(S.Shelf!=49 || S.Carried!=StorageStart.Carried-1 || S.Cash!=StorageStart.Cash)
                return Fail(TEXT("Exactly one item moved from carton to shelf"));
            UE_LOG(LogTemp,Display,TEXT("ME_STORAGE_SLOT_49_OK"));
            Pawn.SetActorLocation(FVector(-470.,-125.,89.),false,nullptr,ETeleportType::TeleportPhysics);
            PC.SetControlRotation(FRotator(-10.,0.,0.));
            StoragePhase=2; NextAt=Now+.25;
            return true;
        }
        if(StoragePhase==2)
        {
            if(ReleaseAt>=0.) return true;
            Tap(PC,EKeys::G,Now);
            StoragePhase=3; NextAt=Now+1.;
            return true;
        }
        if(L.GroundCartons()!=2 || L.HasCartonInHands() || S.Dropped!=StorageStart.Dropped ||
            S.GroundTailCount!=1 || S.GroundTail[0].Count!=StorageStart.Carried-1 || S.GroundTail[0].SKU!=StorageStart.CarriedProduct)
            return Fail(TEXT("Both cartons should keep contents, and hands should be empty"));
        UE_LOG(LogTemp,Display,TEXT("ME_STORAGE_SECOND_CARTON_OK shelf=49 ground=2"));
        return false;
    }

    bool TickTerminal(AMarketGameMode& M,AMarketCharacter& Pawn,APlayerController& PC,AMarketFixture& Desk,AMarketFixture& Delivery,double Now)
    {
        const auto& L=M.Economy();
        const auto& S=L.Get();
        const bool bBatch=FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalBatchQA"));
        const int32 Ordered=bBatch?10:2;
        const int32 Already=bBatch?3:0;
        if(TerminalPhase==0 || TerminalPhase==4)
        {
            Aim(PC,Pawn,Desk,138.f,133.f);
            if(Pawn.FocusedFixture()!=&Desk || !Pawn.IsAimingAtMonitor(Desk)) return true;
            Tap(PC,EKeys::E,Now); ++TerminalPhase; NextAt=Now+.5;
            return true;
        }
        if(TerminalPhase==1)
        {
            if(!Pawn.IsTerminalOpen()) return true;
            TerminalStart=S;
            if(L.PendingCartons()!=std::size_t(Already)) return Fail(TEXT("Missing initial delivery count"));
            if(!PC.bShowMouseCursor || !PC.IsMoveInputIgnored() || !PC.IsLookInputIgnored() || PC.GetViewTarget()==&Pawn || !Pawn.DriveTerminalQA(0))
                return Fail(TEXT("Expected computer camera, cursor and input lock"));
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("MarketEmpire-Terminal.png")),true,false,false,FIntRect(),true);
            TerminalPhase=2; NextAt=Now+.5;
            return true;
        }
        if(TerminalPhase==2)
        {
            if(!Pawn.DriveTerminalQA(1) || L.PendingCartons()!=std::size_t(Ordered+Already) || S.Orders!=TerminalStart.Orders+Ordered ||
                S.Cash!=TerminalStart.Cash-(Ordered-(bBatch?4:1))*L.OrderCost(Market::Product::Cereals)-(bBatch?4:1)*L.OrderCost(Market::Product::Cola)-Ordered*M.DeliveryFeePerCarton())
                return Fail(TEXT("Double click must create two boxes once and debit one fee"));
            TArray<UInstancedStaticMeshComponent*> Instances;
            Delivery.GetComponents(Instances);
            if(!Instances.ContainsByPredicate([&](const auto* C){return C->GetStaticMesh() && C->GetStaticMesh()->GetFName()==TEXT("SM_ME_CartonLivraison_Archive") && C->GetInstanceCount()==Ordered+Already;}))
                return Fail(TEXT("Actual outdoor pallet must show the exact number of cartons"));
            UE_LOG(LogTemp,Display,TEXT("ME_TERMINAL_PHYSICAL_PILE %d"),Ordered+Already);
            if(!Pawn.DriveTerminalQA(2) || Pawn.IsTerminalOpen() || PC.bShowMouseCursor || PC.IsMoveInputIgnored() ||
                PC.IsLookInputIgnored() || PC.GetViewTarget()!=&Pawn)
                return Fail(TEXT("Escape must restore the FPS controls"));
            TerminalPhase=4; NextAt=Now+.2;
            return true;
        }
        if(TerminalPhase==5)
        {
            if(!Pawn.IsTerminalOpen()) return true;
            if(!Pawn.DriveTerminalQA(3) || Pawn.IsTerminalOpen() || PC.bShowMouseCursor || PC.IsMoveInputIgnored())
                return Fail(TEXT("X must restore the FPS controls"));
            if(Delivery.GetActorLocation().X>=-718) return Fail(TEXT("Delivery must spawn outside"));
            TerminalPhase=6; NextAt=Now+.15;
            return true;
        }
        if(S.Carried)
        {
            if(S.CarriedProduct!=(bBatch?Market::Product::Orange:Market::Product::Cereals) || L.PendingCartons()!=std::size_t(Ordered+Already-1) || S.PendingProduct!=Market::Product::Cola)
                return Fail(TEXT("Physical pickup retrieves the first carton only"));
            UE_LOG(LogTemp,Display,TEXT("ME_TERMINAL_PATH_OK UI+cart+single-debit+escape+X+outdoor-pickup"));
            return false;
        }
        Interact(PC,Pawn,Delivery,42.f,Now);
        return true;
    }

    void SaleStep(ESale Step,double Now)
    {
        Sale=Step; bSentInteraction=false; NextAt=Now+.20; Deadline=Now+85.;
        UE_LOG(LogTemp,Display,TEXT("MARKET_SALE_QA_STEP %d"),int32(Step));
    }

    bool TickSale(AMarketGameMode& M,AMarketCharacter& Pawn,APlayerController& PC,AMarketFixture& Desk,
        AMarketFixture& Delivery,AMarketFixture& Shelf,AMarketFixture& Till,double Now)
    {
        const auto& L=M.Economy();
        const auto& S=L.Get();
        constexpr auto SKU=Market::Product::Cereals;
        const auto DeliveryCash=L.GetRules().InitialCash-L.OrderCost(SKU)-M.DeliveryFeePerCarton();
        constexpr int32 Slot=2*Market::Lanes;
        const auto Click=[&](const TCHAR* Name)
        {
            return MarketPlayQA::ClickWidget(MarketPlayQA::Tagged(Pawn.TerminalWidgetForQA(),FName(Name)));
        };
        switch(Sale)
        {
            case ESale::CloseForStock:
                if(M.StoreOpen()) {Tap(PC,EKeys::O,Now);NextAt=Now+.3;break;}
                if(!M.ActiveCustomers()) SaleStep(ESale::Desk,Now);
                break;
            case ESale::Desk:
                if(Pawn.IsTerminalOpen()) {SaleStep(ESale::Add,Now);break;}
                Aim(PC,Pawn,Desk,138.f,155.f);
                if(Pawn.FocusedFixture()==&Desk && Pawn.IsAimingAtMonitor(Desk)) Tap(PC,EKeys::E,Now);
                break;
            case ESale::Add:
                if(Click(TEXT("Terminal.Add.0"))) SaleStep(ESale::Submit,Now);
                break;
            case ESale::Submit:
                if(Click(TEXT("Terminal.Cart.Submit"))) SaleStep(ESale::LeaveDesk,Now);
                break;
            case ESale::LeaveDesk:
                if(S.Orders!=1 || S.Pending!=Pack || S.Cash!=DeliveryCash) return Fail(TEXT("Facture terminal incorrecte"));
                if(Pawn.IsTerminalOpen()) {MarketPlayQA::Key(EKeys::Escape);break;}
                SaleStep(ESale::Receive,Now);
                break;
            case ESale::Receive:
                if(S.Carried==Pack && !S.Pending) {SaleStep(ESale::Stock,Now);break;}
                Interact(PC,Pawn,Delivery,42.f,Now);
                break;
            case ESale::Stock:
                if(S.Shelf && !Pawn.IsRestocking())
                {
                    if(S.Shelf!=1 || S.Carried!=Pack-1 || !M.ProductAt(Shelf,Slot).IsSet())
                        return Fail(TEXT("Un seul article doit être au rayon"));
                    SaleStep(ESale::Open,Now);
                    break;
                }
                AimSlot(PC,Pawn,Shelf,Slot,225.f);
                if(!bSentInteraction && Pawn.FocusedFixture()==&Shelf && Pawn.FocusedShelfSlot()==Slot &&
                    Pawn.FocusedPriceTag()==INDEX_NONE && !Pawn.IsRestocking())
                {
                    Tap(PC,EKeys::LeftMouseButton,Now);
                    bSentInteraction=true;
                }
                break;
            case ESale::Open:
                if(M.StoreOpen()) {SaleStep(ESale::AwaitCustomer,Now);break;}
                Tap(PC,EKeys::O,Now);
                break;
            case ESale::AwaitCustomer:
                if(!M.CustomerReady()) break;
                if(S.Sold || M.DisplayedStock(SKU)!=0 || S.Shelf!=1 || !M.StationHint(Till.Station(),&Till).Contains(TEXT("1,80")))
                    return Fail(TEXT("La prise doit réserver un article à 1,80 € avant paiement"));
                for(TActorIterator<AMarketCustomer> It(M.GetWorld());It;++It)
                    if(It->Stage==EMarketCustomerStage::QueueWaiting && VisibleParts(**It,TEXT("BasketItem"),false,Market::Definition(SKU).Mesh)==1)
                    {
                        const auto Target=It->GetActorLocation()+FVector(0,0,85);
                        const auto Stand=It->GetActorLocation()+It->GetActorForwardVector()*55.+It->GetActorRightVector()*115.;
                        Pawn.SetActorLocation(Stand+FVector(0,0,89),false,nullptr,ETeleportType::TeleportPhysics);
                        if(const auto* Cam=Pawn.FindComponentByClass<UCameraComponent>()) PC.SetControlRotation((Target-Cam->GetComponentLocation()).Rotation());
                        SaleStep(ESale::Pay,Now);
                        break;
                    }
                break;
            case ESale::Pay:
                if(!bCapturedBasket)
                {
                    MarketPlayQA::Screenshot(TEXT("VenteTerminal-Panier"));
                    bCapturedBasket=true;NextAt=Now+.5;
                    break;
                }
                if(S.Sold==1) {SaleStep(ESale::Close,Now);break;}
                Interact(PC,Pawn,Till,105.f,Now);
                break;
            case ESale::Close:
                if(M.StoreOpen()) {Tap(PC,EKeys::O,Now);break;}
                if(!M.ActiveCustomers()) SaleStep(ESale::Finish,Now);
                break;
            case ESale::Finish:
                if(S.Sold!=1 || S.Shelf || S.Carried!=Pack-1 || S.Cash!=DeliveryCash+180 || S.GrossSales!=180 ||
                    M.StoreOpen() || M.QueueCount() || !FMarketTerminalFixture::SaveIsCurrent(M))
                    return Fail(TEXT("Clôture : stock, chiffre d’affaires, solde ou sauvegarde incorrects"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_SALE_QA_PASS sold=1 gross=180 cash=%lld carried=%lld closed=1 customers=0"),S.Cash,S.Carried);
                return false;
        }
        return true;
    }

    bool Tick(float)
    {
        auto* W=World.Get();
        auto* M=GM.Get();
        auto* Pawn=Player.Get();
        auto* PC=Controller.Get();
        auto* Order=Stations[0].Get();
        auto* Delivery=Stations[1].Get();
        auto* Shelf=Stations[2].Get();
        auto* Checkout=Stations[3].Get();
        auto* Cold=Stations[5].Get();
        if(!W || !M || !Pawn || !PC || !Order || !Delivery || !Shelf || !Checkout || !Cold) return Fail(TEXT("PIE world or fixtures invalidated"));
        const double Now=W->GetTimeSeconds();
        if(ReleaseAt>=0.0 && Now>=ReleaseAt)
        {
            Key(*PC,PressedKey,IE_Released);
            ReleaseAt=-1.0;
        }
        if(Now>Deadline) return Fail(TEXT("Timed out waiting for real player interaction or presentation"));
        if(Now<NextAt || (ReleaseAt>=0.0 && Phase!=EPhase::FillCola)) return true;
        const auto& S=M->Economy().Get();
        if(bSaleQA) return TickSale(*M,*Pawn,*PC,*Order,*Delivery,*Shelf,*Checkout,Now);
        if(bTerminalQA) return TickTerminal(*M,*Pawn,*PC,*Order,*Delivery,Now);
        if(bStorageQA) return TickStorage(*M,*Pawn,*PC,*Shelf,*Cold,Now);
        if(Market::IsSixPack(ColdSKU)) return TickAmbientPack(*M,*Pawn,*PC,*Order,*Delivery,*Shelf,*Cold,*Checkout,Now);
        switch(Phase)
        {
        case EPhase::Order:
            if(!bClosedForTest)
            {
                if(M->StoreOpen()) M->ToggleStore();
                bClosedForTest=true;
                Deadline=Now+25.0;
            }
            if(M->ActiveCustomers()>0 || !Interact(*PC,*Pawn,*Order,105.f,Now)) break;
            if(S.Orders==1 && S.Pending==Pack)
            {
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA ORDER_OK"));
                To(EPhase::Pickup,Now);
            }
            break;
        case EPhase::Pickup:
            if(!Interact(*PC,*Pawn,*Delivery,42.f,Now)) break;
            if(S.Carried==Pack && !S.Pending)
            {
                if(VisibleParts(*Pawn,TEXT("CarryMesh"),false,TEXT("SM_ME_CartonLivraison_Archive"))!=1 || VisibleParts(*Pawn,TEXT("CarryRabat_"))!=0)
                    return Fail(TEXT("The imported closed shell should hide the four hinged meshes"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA CARTON_OK carton=%lld"),static_cast<long long>(S.Carried));
                To(EPhase::StartOpening,Now,.55);
            }
            break;
        case EPhase::StartOpening:
            if(Pawn->FocusedFixture()!=Shelf)
            {
                Aim(*PC,*Pawn,*Shelf,114.f,225.f);
                break;
            }
            Tap(*PC,EKeys::LeftMouseButton,Now);
            To(EPhase::WatchOpening,Now,0.0);
            break;
        case EPhase::WatchOpening:
            if(S.Shelf>1) return Fail(TEXT("More than one item committed before throw"));
            if(!bSawOpenFlight && VisibleParts(*Pawn,TEXT("RestockArticle"))==1)
            {
                if(S.Shelf!=0 || S.Carried!=Pack || VisibleParts(*Pawn,TEXT("CarryRabat_"),true)!=4
                    || VisibleParts(*Pawn,TEXT("CarryArticle_"),false,TEXT("SM_ME_Cereales"))!=Pack-1)
                    return Fail(TEXT("Cereal carton must open and remain pure; flight must not pre-commit"));
                bSawOpenFlight=true;
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA CEREAL_FLIGHT_BEFORE_COMMIT_OK"));
            }
            if(S.Shelf==1)
            {
                if(!bSawOpenFlight || S.Carried!=Pack-1) return Fail(TEXT("First landing must commit exactly one item"));
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Reassort-Carton.png")),true,false,false,FIntRect(),true);
                Tap(*PC,EKeys::G,Now);
                To(EPhase::WatchThrow,Now,0.0);
            }
            break;
        case EPhase::WatchThrow:
        {
            auto* Ground=FindDropped(W);
            if(!Ground) break;
            if(!HasCartonLabel(*Ground,TEXT("CÉRÉALES"),Pack-1) || S.Carried!=0 || S.Dropped!=Pack-1 || S.Shelf!=1 || S.DroppedProduct!=Market::Product::Cereals || Pawn->IsRestocking())
                return Fail(TEXT("Throw must keep the eleven remaining cereal items and interrupt refill"));
            if(!Ground->IsReadyToPickUp() && !bSawThrow)
            {
                if(Pawn->FocusedDroppedCarton()) return Fail(TEXT("Airborne carton cannot be picked up"));
                bSawThrow=true;
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA THROW_IN_FLIGHT_OK"));
            }
            if(Ground->IsReadyToPickUp())
            {
                if(!bSawThrow) return Fail(TEXT("Expected airborne throw animation before landing"));
                AimDropped(*PC,*Pawn,*Ground);
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA GROUNDED carton=%lld"),static_cast<long long>(S.Dropped));
                To(EPhase::PushDropped,Now,.35);
            }
            break;
        }
        case EPhase::PushDropped:
        {
            auto* Ground=FindDropped(W);
            if(!Ground || !Ground->IsReadyToPickUp()) return Fail(TEXT("Expected grounded carton before walking into it"));
            if(!bSentInteraction)
            {
                GroundBeforePush=Ground->GetActorLocation();
                FVector Behind=GroundBeforePush-Ground->GetActorForwardVector()*85.f;
                Behind.Z=Pawn->GetActorLocation().Z;
                Pawn->SetActorLocation(Behind,false,nullptr,ETeleportType::TeleportPhysics);
                AimDropped(*PC,*Pawn,*Ground);
                Tap(*PC,EKeys::W,Now);
                ReleaseAt=Now+.62;
                bSentInteraction=true;
                break;
            }
            if(FVector::DistSquared2D(GroundBeforePush,Ground->GetActorLocation())<4. || S.Dropped!=Pack-1 || S.Carried)
                return Fail(TEXT("Walk into the carton must push it without changing stock"));
            const FVector Pause=Ground->GetActorLocation()-Ground->GetActorForwardVector()*85.f;
            Pawn->SetActorLocation(FVector(Pause.X,Pause.Y,Pawn->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            AimDropped(*PC,*Pawn,*Ground);
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA WALK_PUSH_LABEL_OK"));
            To(EPhase::FocusDropped,Now,.32);
            break;
        }
        case EPhase::FocusDropped:
        {
            auto* Ground=FindDropped(W);
            if(!Ground) return Fail(TEXT("Landed carton disappeared before pickup"));
            if(Pawn->FocusedDroppedCarton()!=Ground)
            {
                AimDropped(*PC,*Pawn,*Ground);
                break;
            }
            if(!bSentInteraction)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Reassort-Carton-Sol.png")),true,false,false,FIntRect(),true);
                bSentInteraction=true;
                NextAt=Now+.45;
                break;
            }
            Tap(*PC,EKeys::E,Now);
            To(EPhase::PickDropped,Now);
            break;
        }
        case EPhase::PickDropped:
            if(S.Carried==Pack-1)
            {
                if(S.Dropped || FindDropped(W) || S.CarriedProduct!=Market::Product::Cereals || S.Shelf!=1)
                    return Fail(TEXT("Re-pick must transfer the same SKU once and destroy the floor actor"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA PICKED_UP_ONCE carton=%lld"),static_cast<long long>(S.Carried));
                To(EPhase::Resume,Now);
            }
            break;
        case EPhase::Resume:
            To(EPhase::FillCereals,Now);
            Deadline=Now+20.;
            break;
        case EPhase::FillCereals:
            if(S.Carried>0) Refill(*PC,*Pawn,*Shelf,*M,2,Now);
            if(S.Carried==0)
            {
                if(S.Shelf!=Pack || M->DeckStock(Market::Product::Cereals,2)!=Pack || S.Pending || !M->TransactionsAllowed() || Pawn->IsRestocking()
                    || M->AvailableStock(Market::Product::Cereals)!=Pack || M->AvailableStock(ColdSKU)!=0)
                    return Fail(TEXT("First carton must land as twelve cereals only"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA CEREALS_FILLED=12"));
                To(EPhase::SelectCola,Now);
            }
            break;
        case EPhase::SelectCola:
            if(Pawn->FocusedFixture()!=Order)
            {
                Aim(*PC,*Pawn,*Order,105.f);
                break;
            }
            if(ReleaseAt>=0.) break;
            Tap(*PC,EKeys::R,Now);
            if(++Selections==int32(ColdSKU)) To(EPhase::OrderCola,Now);
            else NextAt=Now+.28;
            break;
        case EPhase::OrderCola:
            if(!Interact(*PC,*Pawn,*Order,105.f,Now)) break;
            if(S.Orders==2 && S.Pending==Pack) To(EPhase::PickupCola,Now);
            break;
        case EPhase::PickupCola:
            if(!Interact(*PC,*Pawn,*Delivery,42.f,Now)) break;
            if(S.Carried==Pack && !S.Pending)
            {
                if(S.CarriedProduct!=ColdSKU || !HasCartonLabel(*Pawn,ColdShortName(),Pack))
                    return Fail(*FString::Printf(TEXT("Second carton expected SKU %d, actual %d"),int32(ColdSKU),int32(S.CarriedProduct)));
                To(EPhase::RejectDryCola,Now);
            }
            break;
        case EPhase::RejectDryCola:
            if(!bSentInteraction) { Interact(*PC,*Pawn,*Shelf,34.f,Now); break; }
            if(Pawn->IsRestocking() || S.Carried!=Pack || M->Economy().ShelfCount(ColdSKU)!=0)
                return Fail(TEXT("Dry shelf must refuse cola, even on an empty deck"));
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA DRY_REFUSED_COLA_OK"));
            To(EPhase::RejectClosedCold,Now);
            break;
        case EPhase::RejectClosedCold:
            if(!bSentInteraction) { Interact(*PC,*Pawn,*Cold,24.f,Now); break; }
            if(Cold->HasColdAccess() || Pawn->IsRestocking() || S.Carried!=Pack || M->Economy().ShelfCount(ColdSKU)!=0)
                return Fail(TEXT("Closed refrigerated doors must refuse stock"));
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA CLOSED_DOORS_REFUSED_OK"));
            To(EPhase::OpenCold,Now);
            break;
        case EPhase::OpenCold:
            if(Pawn->FocusedFixture()!=Cold) { Aim(*PC,*Pawn,*Cold,24.f,110.f); break; }
            if(!bSentInteraction)
            {
                Tap(*PC,EKeys::F,Now);
                bSentInteraction=true;
                break;
            }
            if(!Cold->HasColdAccess()) break;
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA GLASS_DOORS_OPEN_OK"));
            To(EPhase::FillCola,Now);
            Deadline=Now+20.;
            break;
        case EPhase::FillCola:
            if(S.Carried>0) Refill(*PC,*Pawn,*Cold,*M,0,Now);
            if(!bSawCola && VisibleParts(*Pawn,TEXT("RestockArticle"))==1)
            {
                if(VisibleParts(*Pawn,TEXT("RestockArticle"),false,Market::Definition(ColdSKU).Mesh)!=1 ||
                    VisibleParts(*Pawn,TEXT("CarryArticle_"),false,Market::Definition(ColdSKU).Mesh)!=S.Carried-1)
                    return Fail(TEXT("Second carton and flight must contain cola only"));
                bSawCola=true;
            }
            if(S.Carried==0)
            {
                Market::Ledger Verify(M->Economy().GetRules());
                if(!bSawCola || M->DeckStock(ColdSKU,0)!=Pack || S.Shelf!=2*Pack || S.Pending || S.Dropped || S.Sold || Pawn->IsRestocking() ||
                    M->AvailableStock(Market::Product::Cereals)!=Pack || M->AvailableStock(ColdSKU)!=Pack || !Verify.Restore(S))
                    return Fail(TEXT("Both product stocks must be preserved and validated"));
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA COLA_FILLED=12"));
                To(EPhase::WithdrawCold,Now);
            }
            break;
        case EPhase::WithdrawCold:
        {
            const int32 Slot=(Pack-1)/AMarketFixture::SlotCapacity(ColdSKU);
            AimSlot(*PC,*Pawn,*Cold,Slot,135.f);
            if(Pawn->FocusedFixture()!=Cold || Pawn->FocusedShelfSlot()!=Slot) break;
            if(!bSentInteraction) { Tap(*PC,EKeys::RightMouseButton,Now); bSentInteraction=true; break; }
            if(S.Carried!=1 || S.CarriedProduct!=ColdSKU || M->DeckStock(ColdSKU,0)!=Pack-1 || S.Shelf!=2*Pack-1)
                return Fail(TEXT("Right click must withdraw exactly one unit into the empty carton"));
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA MOUSE_WITHDRAW_OK"));
            To(EPhase::RestoreCold,Now);
            break;
        }
        case EPhase::RestoreCold:
            if(!bSentInteraction) { Tap(*PC,EKeys::LeftMouseButton,Now); bSentInteraction=true; break; }
            if(S.Carried==0 && M->DeckStock(ColdSKU,0)==Pack && S.EmptyCarriedCarton) To(EPhase::PriceTag,Now);
            break;
        case EPhase::PriceTag:
            if(!bSentInteraction)
            {
                AimSlot(*PC,*Pawn,*Cold,0,135.f,true);
                if(Pawn->FocusedFixture()!=Cold || Pawn->FocusedPriceTag()!=0) break;
                Tap(*PC,EKeys::E,Now);
                bSentInteraction=true;
                NextAt=Now+.40;
                break;
            }
            if(Pawn->IsEditingPrice())
            {
                auto& Slate=FSlateApplication::Get();
                for(TCHAR C:FString(TEXT("1,90"))) Slate.ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),0u,false));
                Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Enter,FModifierKeysState(),0u,false,0,0));
                if(Pawn->IsEditingPrice()) return Fail(TEXT("Price modal did not accept direct input"));
            }
            if(M->Economy().Price(ColdSKU)!=M->Economy().GetRules().UnitPrice+10 || ReleaseAt>=0.) break;
            if(M->RemoveShelfLabel(*Cold,0)) return Fail(TEXT("An occupied tag must refuse removal"));
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA PRICE_MODAL_OK"));
            To(EPhase::CloseCold,Now);
            break;
        case EPhase::CloseCold:
            if(Pawn->FocusedFixture()!=Cold) { Aim(*PC,*Pawn,*Cold,114.f,110.f); break; }
            if(!bSentInteraction)
            {
                Tap(*PC,EKeys::F,Now);
                bSentInteraction=true;
                break;
            }
            if(Cold->HasColdAccess() || Cold->PlayerOpenedColdDoors()) break;
            Aim(*PC,*Pawn,*Cold,135.f,260.f);
            To(EPhase::HoldFullShelf,Now,6.0);
            ShelfCaptureLimit=Now+20.0;
            Deadline=Now+25.0;
            break;
        case EPhase::HoldFullShelf:
            if(!bCapturedShelf && GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && Now<ShelfCaptureLimit) break;
            if(!bCapturedShelf)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Reassort-Frigo-Portes-Vitrees.png")),true,false,false,FIntRect(),true);
                bCapturedShelf=true;
                NextAt=Now+.65;
                break;
            }
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA STOCKED cereals=12 cola=12 shelf=24 throw=1 pickup=1 remaining=0"));
            if(!M->StoreOpen()) M->ToggleStore();
            To(EPhase::AwaitCheckout,Now);
            Deadline=Now+50.0;
            break;
        case EPhase::AwaitCheckout:
        {
            if(!bCapturedPickup)
            {
                for(TActorIterator<AMarketCustomer> It(W);It;++It)
                {
                    if(It->Stage!=EMarketCustomerStage::Picking || !VisibleParts(**It,TEXT("ShoppingArticle"))) continue;
                    if(S.Sold || M->DisplayedStock(Market::Product::Cereals)+M->DisplayedStock(ColdSKU)>=S.Shelf)
                        return Fail(TEXT("Lifted product must leave display without a sale"));
                    const FVector At=It->GetActorLocation()-It->GetActorForwardVector()*105.-It->GetActorRightVector()*110.+FVector(0,0,89);
                    Pawn->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
                    const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
                    const FVector Target=It->GetActorLocation()+It->GetActorForwardVector()*34.+FVector(0,0,109);
                    PC->SetControlRotation((Target-(Camera?Camera->GetComponentLocation():At+FVector(0,0,66))).Rotation());
                    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Client-Prise-Rayon.png")),true,false,false,FIntRect(),true);
                    bCapturedPickup=true;
                    NextAt=Now+.28;
                    UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA ANIMATED_PICKUP_VISIBLE"));
                    break;
                }
                if(!bCapturedPickup&&M->CustomerReady()) return Fail(TEXT("Customer skipped the on-shelf pickup"));
                break;
            }
            if(Pawn->FocusedFixture()!=Checkout)
            {
                Aim(*PC,*Pawn,*Checkout,105.f);
                break;
            }
            if(!M->CustomerReady()) break;
            AMarketCustomer* Front=nullptr;
            double Distance=TNumericLimits<double>::Max();
            for(TActorIterator<AMarketCustomer> It(W);It;++It)
            {
                if(It->Stage!=EMarketCustomerStage::QueueWaiting) continue;
                const double At=FVector::DistSquared(It->GetActorLocation(),Checkout->GetActorLocation());
                if(At<Distance) { Distance=At; Front=*It; }
            }
            if(!Front) return Fail(TEXT("No front customer was found at the ready checkout"));
            BasketCereals=VisibleParts(*Front,TEXT("BasketItem"),false,TEXT("SM_ME_Cereales"));
            BasketCola=VisibleParts(*Front,TEXT("BasketItem"),false,Market::Definition(ColdSKU).Mesh);
            if(BasketCereals+BasketCola<1 || BasketCereals+BasketCola>3)
                return Fail(TEXT("Checkout basket must show canonical SKUs"));
            if(BasketCereals && BasketCola && !bCapturedBasket)
            {
                const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
                TArray<UStaticMeshComponent*> Pieces;
                Front->GetComponents<UStaticMeshComponent>(Pieces);
                FVector BasketAt=Front->GetActorLocation()+FVector(0,0,85);
                for(const auto* Part:Pieces)
                    if(Part && Part->GetFName()==TEXT("Basket")) { BasketAt=Part->Bounds.Origin+FVector(0,0,8); break; }
                const FVector At=Front->GetActorLocation()+Front->GetActorForwardVector()*45.f+Front->GetActorRightVector()*81.f+FVector(0,0,89.f);
                Pawn->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation((BasketAt-(Camera?Camera->GetComponentLocation():At+FVector(0,0,66))).Rotation());
                To(EPhase::PhotographBasket,Now,.65);
                break;
            }
            BeforeSale=S;
            if(Interact(*PC,*Pawn,*Checkout,105.f,Now)) To(EPhase::VerifyCheckout,Now);
            break;
        }
        case EPhase::PhotographBasket:
            if(!M->CustomerReady()) return Fail(TEXT("Front customer left before basket capture"));
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Reassort-Panier-Client.png")),true,false,false,FIntRect(),true);
            bCapturedBasket=true;
            To(EPhase::AwaitCheckout,Now,.75);
            break;
        case EPhase::VerifyCheckout:
        {
            if(S.Sold==BeforeSale.Sold) break;
            const int32 Count=BasketCereals+BasketCola;
            const int64 Cash=BeforeSale.Cash+BasketCereals*M->Economy().Price(Market::Product::Cereals)+BasketCola*M->Economy().Price(ColdSKU);
            const auto SalesFor=[&](const Market::State& At){return ColdSKU==Market::Product::Cola?At.ColaSold:At.Extra[Market::Index(ColdSKU)-2].Sold;};
            if(S.Sold!=BeforeSale.Sold+Count || S.Cash!=Cash || SalesFor(S)!=SalesFor(BeforeSale)+BasketCola
                || S.Shelf!=BeforeSale.Shelf-Count || (ColdSKU==Market::Product::Cola?S.ColaShelf:S.Extra[Market::Index(ColdSKU)-2].Shelf)!=(ColdSKU==Market::Product::Cola?BeforeSale.ColaShelf:BeforeSale.Extra[Market::Index(ColdSKU)-2].Shelf)-BasketCola)
                return Fail(TEXT("Atomic checkout must exactly match all articles in the visible basket"));
            ++SalesTested;
            UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA CHECKOUT_OK cereals=%d cola=%d cash=%lld"),
                BasketCereals,BasketCola,static_cast<long long>(S.Cash));
            if(BasketCereals && BasketCola)
            {
                UE_LOG(LogTemp,Display,TEXT("MARKET_REASSORT_QA PASS cereals=12 cold=12 throw=1 pickup=1 mixed_sale=%d sku=%d"),Count,int32(ColdSKU));
                return false;
            }
            if(SalesTested>=2) return Fail(TEXT("Expected a mixed two- or three-product sale"));
            To(EPhase::AwaitCheckout,Now);
            Deadline=Now+40.0;
            break;
        }
        }
        return true;
    }
};

TWeakPtr<FReassortScenario> Active;

void StartReassortScenario(const TArray<FString>&,UWorld* World)
{
    FString SavedSuffix;
    const bool bIsolated=FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),SavedSuffix) &&
        SavedSuffix.StartsWith(TEXT("ReassortQA")) && FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA"));
    if(!FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) || !bIsolated)
    {
        UE_LOG(LogTemp,Warning,TEXT("MARKET_REASSORT_QA Refused: requires isolated launch with -MarketReassortQA -saveddirsuffix=ReassortQA..."));
        return;
    }
    if(!World || (World->WorldType!=EWorldType::PIE && World->WorldType!=EWorldType::Game) || Active.IsValid())
    {
        UE_LOG(LogTemp,Warning,TEXT("MARKET_REASSORT_QA Refused: requires a single isolated play session"));
        return;
    }
    auto* M=World->GetAuthGameMode<AMarketGameMode>();
    auto* PC=World->GetFirstPlayerController();
    auto* Pawn=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
    if(!M || !PC || !Pawn || !M->IsStore() || !M->TransactionsAllowed())
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_REASSORT_QA FAIL missing playable store context"));
        return;
    }
    const auto& State=M->Economy().Get();
    const auto& Rules=M->Economy().GetRules();
    const bool bStorageQA=FParse::Param(FCommandLine::Get(),TEXT("MarketStorageQA"));
    if(!bStorageQA && !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalBatchQA")) && (State.Orders || State.Pending || State.Carried || State.Dropped || State.Shelf || State.Sold || State.Upgraded
        || State.Cash!=Rules.InitialCash || Rules.InitialCash<2*Rules.PackCost
        || 2*Rules.PackSize!=Rules.BaseCapacity || Rules.PackSize!=12))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_REASSORT_QA FAIL expected fresh isolated test store with default twelve-item carton"));
        return;
    }
    auto Run=MakeShared<FReassortScenario>();
    int32 Requested=1;
    if(FParse::Value(FCommandLine::Get(),TEXT("MarketSodaSKU="),Requested) && Requested>=1 && Requested<int32(Market::ProductCount))
        Run->ColdSKU=static_cast<Market::Product>(Requested);
    Run->World=World;
    Run->GM=M;
    Run->Player=Pawn;
    Run->Controller=PC;
    Run->Pack=Rules.PackSize;
    Run->bStorageQA=bStorageQA;
    Run->bTerminalQA=FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA"));
    Run->bSaleQA=FParse::Param(FCommandLine::Get(),TEXT("MarketSaleQA"));
    if(Run->bSaleQA && (!Run->bTerminalQA || bStorageQA || FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalBatchQA"))))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_SALE_QA_FAIL requires -MarketTerminalQA and a fresh isolated store"));return;
    }
    Run->bStorageReload=FParse::Param(FCommandLine::Get(),TEXT("MarketStorageReload"));
    for(TActorIterator<AMarketFixture> It(World);It;++It)
    {
        const int32 Slot=static_cast<int32>(It->Station());
        if(Slot>=0 && Slot<6) Run->Stations[Slot]=*It;
    }
    Run->To(FReassortScenario::EPhase::Order,World->GetTimeSeconds(),.2);
    if(Run->bSaleQA) Run->SaleStep(FReassortScenario::ESale::CloseForStock,World->GetTimeSeconds());
    Active=Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Delta){ return Run->Tick(Delta); }),.02f);
}

FAutoConsoleCommandWithWorldAndArgs ReassortScenarioCommand(
    TEXT("Market.QA.Reassort"),TEXT("Run the interactive carton qualification in an isolated MarketReassortQA process."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartReassortScenario));
}
#endif
