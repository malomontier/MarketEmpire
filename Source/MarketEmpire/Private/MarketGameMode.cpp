#include "MarketGameMode.h"
#include "MarketCharacter.h"
#include "MarketCustomer.h"
#include "MarketReserveRack.h"
#include "MarketReserveWorker.h"
#include "MarketDoor.h"
#include "MarketCartonLabel.h"
#include "MarketCartonDeposit.h"
#include "MarketDroppedCarton.h"
#include "MarketHUD.h"
#include "MarketTuning.h"
#include "MarketGameInstance.h"
#include "MarketReserveSave.h"
#include "MarketVisuals.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/RectLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonReader.h"
#include "TimerManager.h"

namespace
{
FString Money(Market::Amount Cents) { return FString::Printf(TEXT("%lld,%02lld €"),static_cast<long long>(Cents/100),static_cast<long long>(Cents%100)); }
const TCHAR* ProductName(Market::Product P)
{
    return Market::Definition(P).Name;
}
const TCHAR* ErrorText(Market::Result R)
{
    using Market::Result;
    switch(R)
    {
        case Result::InvalidRules: return TEXT("Les paramètres économiques sont invalides.");
        case Result::InsufficientFunds: return TEXT("Fonds insuffisants.");
        case Result::DeliveryWaiting: return TEXT("Palette pleine. R\u00E9cup\u00E9rez au moins un carton avant de recommander.");
        case Result::HandsFull: return TEXT("Vous transportez déjà un carton.");
        case Result::NoDelivery: return TEXT("Aucune livraison : passez une commande.");
        case Result::ShelfFull: return TEXT("Le rayon est plein.");
        case Result::EmptyHands: return TEXT("Récupérez d'abord un carton.");
        case Result::NoStock: return TEXT("Le rayon est vide.");
        case Result::AlreadyUpgraded: return TEXT("Le rayon est déjà agrandi.");
        case Result::KeepOrderReserve: return TEXT("Gardez de quoi commander le prochain carton. Vendez d’abord quelques articles.");
        case Result::LicenseLocked: return TEXT("Licence ou niveau requis.");
        case Result::LimitReached: return TEXT("Limite de progression atteinte.");
        case Result::GroundOccupied: return TEXT("Trop de cartons au sol. Ramassez-en un.");
        case Result::NoGroundCarton: return TEXT("Aucun carton au sol.");
        default: return TEXT("OK");
    }
}
bool LegacyReassortWorld()
{
#if WITH_EDITOR
    return FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) && !FParse::Param(FCommandLine::Get(),TEXT("MarketTerminalQA"));
#else
    return false;
#endif
}
const FVector OutsideEntry(-1010,-65,0),InsideEntry(-550,-65,0),BrowsePoint(115,-65,0);
const FVector QueueApproach(145,300,0),CheckoutPosition(-360,310,0);
const FVector ExitInside(-550,65,0),ExitOutside(-1010,65,0);
FVector QueuePoint(int32 Slot) { return FVector(-230+Slot*125,300,0); }
}
AMarketGameMode::AMarketGameMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AMarketCharacter::StaticClass();
    HUDClass=AMarketHUD::StaticClass();
}
bool AMarketGameMode::IsStore() const { return GetWorld() && (GetWorld()->GetMapName().EndsWith(TEXT("StoreV02")) || GetWorld()->GetMapName().EndsWith(TEXT("StorePrototype"))); }
bool AMarketGameMode::IsMenu() const { return GetWorld() && (GetWorld()->GetMapName().EndsWith(TEXT("MainMenuV02")) || GetWorld()->GetMapName().EndsWith(TEXT("MainMenu"))); }
float AMarketGameMode::Range() const { return Tuning?Tuning->InteractionRange:350.f; }
float AMarketGameMode::WalkSpeed() const { return Tuning?Tuning->WalkSpeed:400.f; }
void AMarketGameMode::StartPlay()
{
    Tuning=LoadObject<UMarketTuning>(nullptr,TEXT("/Game/MarketEmpire/Data/DA_MarketTuning.DA_MarketTuning"));
    if(!Tuning) Tuning=GetMutableDefault<UMarketTuning>();
    Ledger=Market::Ledger(Tuning->Rules());
    const bool bRoomReady=(!IsStore()&&!IsMenu())||BuildRoom();
    bTransactionsAllowed=Tuning->Rules().Valid()&&bRoomReady;
    if(IsStore())
    {
        const UMarketGameInstance* GI=Cast<UMarketGameInstance>(GetWorld()->GetGameInstance());
        const bool bContinue=(GI&&GI->bStartedFromMenu)?GI->bContinueSession:HasSave();
        if(!bRoomReady) Status=TEXT("Le magasin est incomplet. Relancez le script d'initialisation.");
        else if(!bTransactionsAllowed) Status=TEXT("Paramètres invalides. Transactions désactivées.");
        else if(bContinue)
        {
            bool bRecovered=false;
            bTransactionsAllowed=LoadSessionAt(SavePath(),bRecovered);
            Status=!bTransactionsAllowed?TEXT("Sauvegardes illisibles. Les fichiers sont conservés."):
                (bRecovered?TEXT("Copie de secours chargée. F5 pour la réenregistrer."):TEXT("Commerce repris. Bonne journée !"));
            if(bTransactionsAllowed&&Ledger.UndoBlockedOpeningUpgrade())
                Status=TEXT("Agrandissement prématuré remboursé. Commandez au bureau vert.");
        }
        else
        {
            Status=TEXT("Bienvenue ! Commandez votre premier carton au bureau vert.");
            bSavePending=!SaveSession();
            if(bSavePending) Status=TEXT("Échec de sauvegarde. F5 pour réessayer.");
        }
        if(bTransactionsAllowed && Ledger.HasCartonOnGround())
        {
            DroppedCarton=SpawnDropped(DroppedLocation,DroppedYaw);
            if(DroppedCarton) DroppedCarton->SetContents(Ledger.Get().DroppedProduct,int32(Ledger.Get().Dropped));
            const auto& S=Ledger.Get();
            for(int32 I=0;I<AdditionalGround.Num();++I)
            {
                auto& Box=AdditionalGround[I];
                Box.Actor=SpawnDropped(Box.Location,Box.Yaw);
                if(Box.Actor.IsValid()) Box.Actor->SetContents(S.GroundTail[I].SKU,int32(S.GroundTail[I].Count));
                else Status=TEXT("Un carton au sol n'a pas pu \u00EAtre recr\u00E9\u00E9.");
            }
            if(!DroppedCarton) Status=TEXT("Le carton au sol n'a pas pu être recréé ; votre sauvegarde est conservée.");
        }
        bExpansionDemand=Ledger.Get().ExpansionLicense;
        Refresh();
    }
    else if(IsMenu()&&Shelf)
    {
        Shelf->SetUnitSalePrice(Ledger.GetRules().UnitPrice);
        Shelf->SetDeckStock({0,12,0,0},24);
    }
    Super::StartPlay();
    if(IsStore()&&bTransactionsAllowed)
    {
        GetWorldTimerManager().SetTimer(CustomerTimer,this,&AMarketGameMode::SpawnCustomer,FMath::Clamp(Tuning->CustomerInterval,.5f,60.f),true,.5f);
        PlayCue(TEXT("S_Ambiance"),.13f);
    }
    if(GetWorld()->GetMapName().EndsWith(TEXT("Boot")))
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this](){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/MarketEmpire/Maps/MainMenuV02")));}));
}
void AMarketGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(IsStore()&&bTransactionsAllowed) UpdateCustomers(DeltaSeconds);
    if(Employee && bTransactionsAllowed && !bSavePending) Employee->UpdateWork(*this,DeltaSeconds);
}
AStaticMeshActor* AMarketGameMode::Block(const FVector& Location,const FVector& Size,const TCHAR* Material,bool bCollision,const TCHAR* Shape,const FRotator& Rotation)
{
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=GetWorld()->SpawnActor<AStaticMeshActor>(Location,Rotation,Params);
    if(!Actor) return nullptr;
    auto* Mesh=Actor->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(MarketVisuals::Shape(Shape));
    Mesh->SetCollisionProfileName(bCollision?TEXT("BlockAll"):TEXT("NoCollision"));
    Actor->SetActorScale3D(Size/100.0);
    MarketVisuals::Paint(Mesh,Material);
    return Actor;
}
void AMarketGameMode::RoomLight(const FVector& Location,float Intensity,float Width,float Height,float Radius)
{
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(auto* Light=GetWorld()->SpawnActor<ARectLight>(Location,FRotator(-90,0,0),Params))
        if(auto* Comp=Cast<URectLightComponent>(Light->GetLightComponent()))
        {
            Comp->SetMobility(EComponentMobility::Movable); Comp->SetIntensity(Intensity); Comp->SetSourceWidth(Width); Comp->SetSourceHeight(Height);
            Comp->SetLightColor(FLinearColor(1.f,.94f,.85f)); Comp->SetAttenuationRadius(Radius);
        }
}
bool AMarketGameMode::RegisterFixture(AMarketFixture* Actor)
{
    if(!IsValid(Actor)) return false;
    switch(Actor->Station())
    {
        case EMarketStation::Order: if(OrderDesk) return false; OrderDesk=Actor; break;
        case EMarketStation::Delivery: if(Delivery) return false; Delivery=Actor; break;
        case EMarketStation::Shelf: if(Shelf) return false; Shelf=Actor; break;
        case EMarketStation::Chiller: if(Chiller) return false; Chiller=Actor; break;
        case EMarketStation::Freezer: if(Freezer) return false; Freezer=Actor; break;
        case EMarketStation::Checkout: if(Checkout) return false; Checkout=Actor; break;
        case EMarketStation::Upgrade: if(Upgrade) return false; Upgrade=Actor; break;
        default: return false;
    }
    if(const auto Type=Actor->StorageType(); Type.IsSet()) NativeFurniture[int32(*Type)]=Actor->FurniturePose();
    return true;
}
AMarketFixture* AMarketGameMode::Fixture(EMarketStation Kind,const FVector& Location)
{
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=GetWorld()->SpawnActor<AMarketFixture>(Location,FRotator::ZeroRotator,Params);
    if(Actor) { Actor->ConfigureStation(static_cast<int32>(Kind)); RegisterFixture(Actor); }
    return Actor;
}
bool AMarketGameMode::BuildRoom()
{
    int32 Existing=0; bool bUnique=true;
    for(TActorIterator<AMarketFixture> It(GetWorld());It;++It)
    {
        ++Existing;
        auto* Actor=*It;
        bUnique=RegisterFixture(Actor)&&bUnique;
        Actor->ConfigureStation(static_cast<int32>(Actor->Station()));
    }
    const bool bNewMap=GetWorld()->GetMapName().EndsWith(TEXT("V02"));
    if(!Existing&&!bNewMap)
    {
#include "MarketLayout.inl"
    }
    if(IsStore() && Shelf && !Chiller)
        Fixture(EMarketStation::Chiller,Shelf->GetActorLocation()-Shelf->GetActorRightVector()*254.);
    if(IsStore() && Delivery && bNewMap && !LegacyReassortWorld())
        Delivery->SetActorLocation(FVector(-856.,350.,2.));
    if (IsStore())
    {
        TArray<AActor*> Bins;
        UGameplayStatics::GetAllActorsWithTag(this, TEXT("MarketRecycleBin"), Bins);
        for (AActor* Bin : Bins) UMarketCartonDeposit::Install(*Bin);
        if(!Bins.IsEmpty()) RecyclingBin=Bins[0];
        ReserveRack=GetWorld()->SpawnActor<AMarketReserveRack>(FVector(-145,-431,0),FRotator(0,-90,0));
        if(ReserveRack)
        {
            Employee=GetWorld()->SpawnActor<AMarketReserveWorker>(ReserveRack->Approach(1),FRotator(0,90,0));
            if(Employee) Employee->Setup();
        }
    }
    return bUnique&&OrderDesk&&Delivery&&Shelf&&Checkout&&(!IsStore()||Chiller);
}
int32 AMarketGameMode::AvailableStock(Market::Product Product) const
{
    int32 Reserved=0;
    for(const auto& P:Reservations) Reserved+=int32(P.Value.Contents[Market::Index(Product)]);
    return FMath::Max(0,int32(Ledger.ShelfCount(Product))-Reserved);
}
int32 AMarketGameMode::AvailableStock() const
{
    int32 Total=0; for(auto SKU:Market::Catalog) Total+=AvailableStock(SKU); return Total;
}
int32 AMarketGameMode::SlotIndex(const AMarketFixture& Fixture,int32 Slot) const
{
    if(Slot<0||Slot>=Market::SlotsPerFixture || Fixture.IsFurniturePacked()) return INDEX_NONE;
    const auto Type=Fixture.StorageType();
    return Type.IsSet() && FixtureFor(*Type)==&Fixture ? int32(*Type)*Market::SlotsPerFixture+Slot : INDEX_NONE;
}
AMarketFixture* AMarketGameMode::FixtureFor(Market::Storage Storage) const
{
    switch(Storage)
    {
        case Market::Storage::Shelf: return Shelf.Get();
        case Market::Storage::Fridge: return Chiller.Get();
        case Market::Storage::Freezer: return Freezer.Get();
    }
    return nullptr;
}
int32 AMarketGameMode::DeckStock(Market::Product SKU,int32 Deck) const
{
    int32 Total=0;
    if(Deck<0||Deck>=Market::Decks) return Total;
    const int32 Offset=int32(Market::Definition(SKU).StorageType)*Market::SlotsPerFixture+Deck*Market::Lanes;
    for(int32 I=0;I<Market::Lanes;++I) if(PhysicalStock.Items[Offset+I].AssignedProductID==int32(SKU)) Total+=PhysicalStock.Items[Offset+I].Count;
    return Total;
}
int32 AMarketGameMode::VisibleInSlot(int32 Index) const
{
    int32 Taken=0;
    for(const auto& P:Reservations) Taken+=P.Value.Lifted[Index];
    return FMath::Max(0,PhysicalStock.Items[Index].Count-Taken);
}
bool AMarketGameMode::SlotPicking(int32 Index,uint64 Except) const
{
    for(const auto& P:Reservations)
        if(P.Key!=Except && P.Value.bTransferring && P.Value.ActiveSlot==Index) return true;
    return false;
}
int32 AMarketGameMode::DisplayedStock(Market::Product Product) const
{
    int32 Total=0;
    for(int32 I=0;I<UE_ARRAY_COUNT(PhysicalStock.Items);++I)
        if(PhysicalStock.Items[I].AssignedProductID==int32(Product)) Total+=VisibleInSlot(I);
    return Total;
}
void AMarketGameMode::Refresh()
{
    const auto& S=Ledger.Get();
    if(ReserveRack) ReserveRack->Display(S.Reserve);
    auto Display=[&](Market::Storage Type,const TCHAR* Caption)
    {
        auto* F=FixtureFor(Type);
        if(!F) return;
        int32 Shown=0;
        for(auto Product:Market::Catalog)
            if(F->Compatible(Product)) Shown+=DisplayedStock(Product);
        F->SetLabel(FString::Printf(TEXT("%s  %d"),Caption,Shown));
        TArray<Market::ShelfSlot> Slots;
        const int32 Offset=int32(Type)*Market::SlotsPerFixture;
        for(int32 I=0;I<Market::SlotsPerFixture;++I)
        {
            auto Slot=PhysicalStock.Items[Offset+I];
            Slot.Count=VisibleInSlot(Offset+I);
            Slots.Add(Slot);
        }
        F->DisplaySlots(Slots,Ledger);
    };
    Display(Market::Storage::Shelf,TEXT("ÉPICERIE"));
    Display(Market::Storage::Fridge,TEXT("BOISSONS FRAÎCHES"));
    Display(Market::Storage::Freezer,TEXT("SURGELÉS"));
    if(Delivery)
    {
        Delivery->SetLabel(S.Pending?FString::Printf(TEXT("LIVRAISONS : %d / %d"),int32(Ledger.PendingCartons()),int32(Market::DeliveryLimit)):TEXT("LIVRAISONS"));
        Delivery->SetDeliveryCartons(int32(Ledger.PendingCartons()));
        MarketCartonLabel::Update(*Delivery,Delivery->GetRootComponent(),S.PendingProduct,int32(S.Pending),AMarketFixture::DeliveryCartonOffset(0));
    }
    if(OrderDesk) OrderDesk->SetLabel(FString::Printf(TEXT("COMMANDES : %s"),ProductName(SelectedProduct)));
    if(Checkout) Checkout->SetLabel(bCustomerReady?TEXT("CLIENT PRÊT"):TEXT("CAISSE 01"));
    if(Upgrade) Upgrade->SetLabel(S.Upgraded?TEXT("RAYON AGRANDI"):TEXT("AGRANDISSEMENT"));
}
void AMarketGameMode::SpawnCustomer()
{
    if(!bStoreOpen||!bTransactionsAllowed||bSavePending||Customers.Num()>=FMath::Clamp(Tuning->MaxCustomers,1,6)) return;
    for(const auto& C:Customers)
        if(IsValid(C.Get())&&(C->Stage==EMarketCustomerStage::Entering||C->Stage==EMarketCustomerStage::Browsing||C->Stage==EMarketCustomerStage::Picking||FVector::DistSquared(C->GetActorLocation(),OutsideEntry)<140.0*140.0)) return;
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(auto* C=GetWorld()->SpawnActor<AMarketCustomer>(OutsideEntry,FRotator::ZeroRotator,Params))
    {
        const uint64 Id=NextCustomerId++;
        C->Initialize(Id,Tuning->CustomerWalkSpeed,static_cast<int32>(Id%15));
        C->SetPath({InsideEntry,FVector(-200,-65,0),BrowsePoint});
        Customers.Add(C);
        PlayCue(TEXT("S_Porte"),.2f);
    }
}
AMarketCustomer* AMarketGameMode::FindCustomer(uint64 Id) const
{
    if(!Id) return nullptr;
    for(const auto& C:Customers) if(IsValid(C.Get())&&C->Id==Id) return C.Get();
    return nullptr;
}
void AMarketGameMode::BeginExit(AMarketCustomer* C,bool bPurchased)
{
    if(!IsValid(C)) return;
    Queue.Remove(C->Id);
    if(const auto* Held=Reservations.Find(C->Id); Held && Held->ColdLease.IsValid())
        Held->ColdLease->SetCustomerColdAccess(false);
    Reservations.Remove(C->Id);
    C->Stage=EMarketCustomerStage::Leaving;
    if(!bPurchased) C->SetBasketProducts(0,0);
    if(C->GetActorLocation().Y>180)
        C->SetPath({FVector(C->GetActorLocation().X,150,0),FVector(-490,150,0),ExitInside,ExitOutside});
    else C->SetPath({FVector(80,65,0),ExitInside,ExitOutside});
}
void AMarketGameMode::UpdateCustomers(float DeltaSeconds)
{
    bool bChanged=false;
    for(int32 I=Customers.Num()-1;I>=0;--I)
    {
        auto* C=Customers[I].Get();
        if(!IsValid(C)) { Customers.RemoveAtSwap(I); bChanged=true; continue; }
        switch(C->Stage)
        {
            case EMarketCustomerStage::Entering:
                if(C->ReachedDestination()) { C->Stage=EMarketCustomerStage::Browsing; C->BrowseRemaining=FMath::Clamp(Tuning->CustomerBrowseSeconds,.25f,10.f); C->Face(FVector(250,-20,0)); }
                break;
            case EMarketCustomerStage::Browsing:
                C->BrowseRemaining-=DeltaSeconds;
                if(C->BrowseRemaining<=0)
                {
                    Market::BasketContents Availability{};
                    int32 OnDisplay=0;
                    for(auto SKU:Market::Catalog)
                    {
                        const AMarketFixture* F=FixtureFor(Market::Definition(SKU).StorageType);
                        const int32 Units=F && !F->IsFurniturePacked()?AvailableStock(SKU):0;
                        Availability[Market::Index(SKU)]=Units;
                        OnDisplay+=Units;
                    }
                    const int32 TargetCount=FMath::Min(OnDisplay,1+int32(C->Id%3));
                    FBasket Basket;
                    bool bPriceRejected=false;
                    auto Add=[&](Market::Product SKU)
                    {
                        const auto I=Market::Index(SKU);
                        if(Availability[I]<=0 || (I>2 && !bExpansionDemand && !LegacyReassortWorld())) return false;
                        if((Market::IsSixPack(SKU) && Basket.Count()>0) || (Basket.Count()>0 && Market::IsSixPack(Basket.List[0]))) return false;
                        if(!Ledger.AcceptsMarketPrice(SKU)) { bPriceRejected=true; return false; }
                        Basket.List.Add(SKU); ++Basket.Contents[I]; --Availability[I]; return true;
                    };
                    if(TargetCount>=2)
                    {
                        for(std::size_t Index=0;Index<Market::ProductCount && Basket.Count()<TargetCount;++Index)
                            Add(Market::Catalog[(Index+(C->Id-1)%Market::ProductCount)%Market::ProductCount]);
                    }
                    while(Basket.Count()<TargetCount)
                    {
                        bool bAdded=false;
                        for(std::size_t Index=0;Index<Market::ProductCount;++Index)
                            if(Add(Market::Catalog[(Index+(C->Id+Basket.Count())%Market::ProductCount)%Market::ProductCount]))
                            { bAdded=true; break; }
                        if(!bAdded) break;
                    }
                    if(Basket.Count()>0 && Queue.Reserve(C->Id,Ledger.Get().Shelf))
                    {
                        Reservations.Add(C->Id,Basket);
                        C->PrepareBasketPickup(Basket.List);
                        C->Stage=EMarketCustomerStage::Picking;
                    }
                    else BeginExit(C,false);
                    if(bPriceRejected) Status=TEXT("Trop cher : un client a refus\u00E9 un produit.");
                    bChanged=true;
                }
                break;
            case EMarketCustomerStage::Picking:
            {
                auto* Basket=Reservations.Find(C->Id);
                if(!Basket) { BeginExit(C,false); bChanged=true; break; }
                if(C->PickedItems()>=Basket->Count())
                {
                    if(Basket->ColdLease.IsValid())
                    {
                        Basket->ColdLease->SetCustomerColdAccess(false);
                        Basket->ColdLease.Reset();
                    }
                    C->Stage=EMarketCustomerStage::QueueTransit;
                    C->WaitRemaining=FMath::Clamp(Tuning->CustomerPatienceSeconds,10.f,180.f);
                    const FVector At=C->GetActorLocation();
                    C->SetPath({FVector(140,At.Y,At.Z),QueueApproach,QueuePoint(Queue.Index(C->Id))});
                    break;
                }
                const auto SKU=Basket->List[C->PickedItems()];
                const auto Storage=Market::Definition(SKU).StorageType;
                const bool bCold=Storage!=Market::Storage::Shelf;
                auto* Rack=FixtureFor(Storage);
                if(!IsValid(Rack)) { BeginExit(C,false); bChanged=true; break; }
                if(Rack->IsFurniturePacked() || (!Basket->bTransferring && !Ledger.AcceptsMarketPrice(SKU)))
                {
                    if(!Rack->IsFurniturePacked()) Status=TEXT("Trop cher : un client a reposé son panier.");
                    BeginExit(C,false); bChanged=true; break;
                }
                if(Basket->ColdLease.IsValid() && Basket->ColdLease.Get()!=Rack)
                {
                    Basket->ColdLease->SetCustomerColdAccess(false);
                    Basket->ColdLease.Reset();
                }
                if(!Basket->bTransferring)
                {
                    if(!C->ReachedDestination()) break;
                    int32 Slot=INDEX_NONE;
                    const int32 Offset=int32(Storage)*Market::SlotsPerFixture;
                    bool bWaiting=false;
                    for(const int32 Deck:{1,2,0,3})
                    {
                        for(int32 Lane=0;Lane<Market::Lanes;++Lane)
                        {
                            const int32 Candidate=Deck*Market::Lanes+Lane;
                            const int32 Index=Offset+Candidate;
                            if(PhysicalStock.Items[Index].AssignedProductID!=int32(SKU)||VisibleInSlot(Index)==0) continue;
                            if(SlotPicking(Index,C->Id)){bWaiting=true; continue;}
                            Slot=Candidate;
                            break;
                        }
                        if(Slot!=INDEX_NONE) break;
                    }
                    if(Slot==INDEX_NONE)
                    {
                        if(!bWaiting){BeginExit(C,false); bChanged=true;}
                        break;
                    }
                    Basket->ActiveSlot=Offset+Slot;
                    const FVector Source=Rack->SlotItemTarget(Slot,VisibleInSlot(Offset+Slot)-1,SKU);
                    FVector Stand=Source-Rack->GetActorForwardVector()*(Source.Z<90.?49.:55.);
                    Stand.Z=C->GetActorLocation().Z;
                    if(FVector::DistSquared2D(C->GetActorLocation(),Stand)>4.0)
                    {
                        C->SetPath({Stand});
                        break;
                    }
                    C->Face(Source);
                    if(bCold)
                    {
                        if(!Basket->ColdLease.IsValid())
                        {
                            Rack->SetCustomerColdAccess(true);
                            Basket->ColdLease=Rack;
                        }
                        if(!Rack->HasColdAccess()) break;
                    }
                    if(!C->StartShelfPickup(Source,Rack->StockPlacementRotation()))
                    {
                        BeginExit(C,false); bChanged=true; break;
                    }
                    Basket->bTransferring=true;
                }
                bool bLifted=false;
                const bool bFinished=C->AdvanceShelfPickup(DeltaSeconds,bLifted);
                if(bLifted)
                {
                    ++Basket->Lifted[Basket->ActiveSlot];
                    bChanged=true;
                    UE_LOG(LogTemp,Verbose,TEXT("MARKET_PICKUP lift customer=%llu sku=%d"),
                        static_cast<unsigned long long>(C->Id),int32(SKU));
                }
                if(bFinished) Basket->bTransferring=false;
                break;
            }
            case EMarketCustomerStage::QueueTransit:
            case EMarketCustomerStage::QueueWaiting:
            {
                const int32 Slot=Queue.Index(C->Id);
                if(Slot<0) { BeginExit(C,false); bChanged=true; break; }
                if(C->ReachedDestination())
                {
                    const FVector Target=QueuePoint(Slot);
                    if(FVector::DistSquared(C->GetActorLocation(),Target)>4.0)
                    {
                        C->Stage=EMarketCustomerStage::QueueTransit; C->SetPath({Target});
                    }
                    else
                    {
                        C->Stage=EMarketCustomerStage::QueueWaiting; C->Face(CheckoutPosition);
                        if(Slot==0)
                        {
                            C->WaitRemaining-=DeltaSeconds;
                            if(C->WaitRemaining<=0)
                            {
                                BeginExit(C,false); Status=TEXT("Un client impatient est parti sans acheter."); bChanged=true;
                            }
                        }
                    }
                }
                break;
            }
            case EMarketCustomerStage::Leaving:
                if(C->ReachedDestination()) { C->Destroy(); Customers.RemoveAtSwap(I); bChanged=true; }
                break;
        }
    }
    for(int32 I=QueueCount()-1;I>=0;--I)
    {
        const uint64 Id=Queue.At(static_cast<std::size_t>(I));
        if(!FindCustomer(Id)&&Queue.Remove(Id))
        {
            if(const auto* Held=Reservations.Find(Id); Held && Held->ColdLease.IsValid())
                Held->ColdLease->SetCustomerColdAccess(false);
            Reservations.Remove(Id); bChanged=true;
        }
    }
    const auto* Front=FindCustomer(Queue.Front());
    const bool bReady=Front&&Front->Stage==EMarketCustomerStage::QueueWaiting&&Front->ReachedDestination()&&FVector::DistSquared(Front->GetActorLocation(),QueuePoint(0))<=4.0;
    if(bReady!=bCustomerReady) { bCustomerReady=bReady; bChanged=true; }
    if(bChanged) Refresh();
}
void AMarketGameMode::PlayCue(const TCHAR* Name,float Volume) const
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Generated/Audio/%s.%s"),Name,Name);
    if(auto* Sound=LoadObject<USoundBase>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet)) UGameplayStatics::PlaySound2D(this,Sound,Volume);
}
bool AMarketGameMode::CanRestockShelf() const
{
    return IsStore() && bTransactionsAllowed && !bSavePending
        && Ledger.Get().Carried > 0;
}
ADroppedMarketCarton* AMarketGameMode::SpawnDropped(const FVector& Location,float Yaw)
{
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=GetWorld()->SpawnActor<ADroppedMarketCarton>(Location,FRotator(0,Yaw,0),Params);
    if(Actor)
    {
        Actor->PlaceOnFloor(Location,Yaw);
        Actor->OnSettled.AddWeakLambda(this,[this,Actor]()
        {
            if(!bTransactionsAllowed || bSavePending) return;
            if(Actor==DroppedCarton)
            {
                DroppedLocation=Actor->GetCartonBase();
                DroppedYaw=Actor->GetActorRotation().Yaw;
            }
            else
            {
                auto* Entry=AdditionalGround.FindByPredicate([Actor](const FGroundBox& Box){ return Box.Actor.Get()==Actor; });
                if(!Entry) return;
                Entry->Location=Actor->GetCartonBase();
                Entry->Yaw=Actor->GetActorRotation().Yaw;
            }
            bSavePending=!SaveSession();
            if(bSavePending) Status=TEXT("Échec de sauvegarde. F5 pour réessayer.");
        });
    }
    return Actor;
}

bool AMarketGameMode::TryDropCarton(AMarketCharacter& Player,const FTransform& VisualStart,float LidAlpha)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Ledger.HasCartonInHands()) return false;
    const auto* Bin=Player.FocusedRecycleBin();
    const bool bEmpty=Ledger.Get().EmptyCarriedCarton;
    if(Bin && !bEmpty) { Status=TEXT("La benne accepte seulement les cartons vides."); return false; }
    if(Bin && bEmpty && LidAlpha>.025f) { Status=TEXT("Fermez le carton avec C avant de le jeter."); return false; }
    if(!Bin && Ledger.GroundCartons()>=Market::GroundLimit) { Status=ErrorText(Market::Result::GroundOccupied); return false; }
    const float Yaw=Player.GetControlRotation().Yaw;
    const FVector Heading=FRotator(0,Yaw,0).Vector();
    const FVector PawnAt=Player.GetActorLocation();
    const FQuat Rotation=FRotator(0,Yaw,0).Quaternion();
    const FVector BoxHalf(24,18,19);
    const auto Box=FCollisionShape::MakeBox(BoxHalf);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketCartonDrop),false,&Player);
    FVector Landing=FVector::ZeroVector;
    bool bFound=false;
    auto* Deposit = Bin ? Bin->FindComponentByClass<UMarketCartonDeposit>() : nullptr;
    if(Bin)
    {
        const auto* Camera = Player.FindComponentByClass<UCameraComponent>();
        if (!Camera || !Deposit || !Deposit->FindLanding(Camera->GetComponentLocation(),
                Camera->GetComponentLocation() + Camera->GetForwardVector() * Range(), Yaw, Landing))
        {
            Status = TEXT("Visez l’intérieur de la benne.");
            return false;
        }
        bFound=true;
    }
    for(const double Offset : {0.,42.,-42.,85.,-85.,155.,-155.})
    for(const double Dist : {122.,96.,145.})
    {
        if(bFound) break;
        const FVector At=PawnAt+Heading.RotateAngleAxis(Offset,FVector::UpVector)*Dist;
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByChannel(Floor,At+FVector(0,0,45),At-FVector(0,0,137),ECC_Visibility,Query)
            || Floor.ImpactNormal.Z<.85 || Floor.ImpactPoint.Z>PawnAt.Z-60 || FMath::Abs(Floor.ImpactPoint.Z)>95) continue;
        const FVector Base=Floor.ImpactPoint+FVector(0,0,1.0);
        if(!ADroppedMarketCarton::IsPlayableFloorPoint(Base)) continue;
        const auto CloseTo=[&](const ADroppedMarketCarton* Parcel,const FVector& Saved)
        {
            const FVector At=IsValid(Parcel)&&Parcel->IsReadyToPickUp()?Parcel->GetCartonBase():Saved;
            return FVector::DistSquared2D(At,Base)<FMath::Square(52.);
        };
        if(Ledger.HasCartonOnGround() && CloseTo(DroppedCarton,DroppedLocation)) continue;
        if(AdditionalGround.ContainsByPredicate([&](const auto& Entry){return CloseTo(Entry.Actor.Get(),Entry.Location);})) continue;
        const FVector Center=Base+FVector(0,0,BoxHalf.Z+.5);
        if(GetWorld()->OverlapBlockingTestByChannel(Center,Rotation,ECC_Pawn,Box,Query)) continue;
        FHitResult Path;
        if(GetWorld()->LineTraceSingleByChannel(Path,PawnAt+FVector(0,0,26),Center,ECC_Visibility,Query)) continue;
        Landing=Base; bFound=true; break;
    }
    if(Bin)
    {
        auto* Visual=SpawnDropped(Landing,Yaw);
        if(!Visual) return false;
        if (!Ledger.RecycleEmptyCarton())
        {
            Visual->Destroy();
            return false;
        }
        Visual->AnimateDiscard(VisualStart,Landing,Yaw,Deposit);
        Status=TEXT("Carton vide recyclé.");
        bSavePending=!SaveSession();
        if(bSavePending) Status+=TEXT(" F5 pour r\u00E9essayer la sauvegarde.");
        return true;
    }
    if(!bFound) { Status=TEXT("Pas de place au sol. Éloignez-vous du meuble."); return false; }
    auto* Actor=SpawnDropped(Landing,Yaw);
    if(!Actor) return false;
    const auto SKU=Ledger.Get().CarriedProduct;
    const auto Count=Ledger.Get().Carried;
    const bool bExisting=Ledger.HasCartonOnGround();
    if(Ledger.Drop()!=Market::Result::Ok) { Actor->Destroy(); return false; }
    if(bExisting) AdditionalGround.Add(FGroundBox{Actor,Landing,Yaw});
    else { DroppedCarton=Actor; DroppedLocation=Landing; DroppedYaw=Yaw; }
    Actor->SetContents(SKU,int32(Count));
    Actor->AnimateThrow(VisualStart,Landing,Yaw,LidAlpha);
    Status=TEXT("Carton au sol. Visez-le et appuyez sur E pour le reprendre.");
    bSavePending=!SaveSession();
    if(bSavePending) Status+=TEXT(" F5 pour réessayer la sauvegarde.");
    return true;
}

bool AMarketGameMode::TryPickUpCarton(ADroppedMarketCarton& Actor)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Actor.IsReadyToPickUp()) return false;
    const int32 TailIndex=AdditionalGround.IndexOfByPredicate([&](const auto& Entry){return Entry.Actor.Get()==&Actor;});
    const bool bHead=DroppedCarton==&Actor;
    if(!bHead && TailIndex==INDEX_NONE) return false;
    const auto R=Ledger.PickupDropped(bHead?0:std::size_t(TailIndex+1));
    if(R!=Market::Result::Ok) { Status=ErrorText(R); return false; }
    if(bHead)
    {
        if(AdditionalGround.IsEmpty()) { DroppedCarton=nullptr; DroppedLocation=FVector::ZeroVector; DroppedYaw=0; }
        else
        {
            const auto& Head=AdditionalGround[0];
            DroppedCarton=Head.Actor.Get(); DroppedLocation=Head.Location; DroppedYaw=Head.Yaw;
            AdditionalGround.RemoveAt(0);
        }
    }
    else AdditionalGround.RemoveAt(TailIndex);
    Actor.Destroy();
    Status=TEXT("Carton repris sans perte.");
    bSavePending=!SaveSession();
    if(bSavePending) Status+=TEXT(" F5 pour réessayer la sauvegarde.");
    return true;
}

int64 AMarketGameMode::DeliveryFeePerCarton() const
{
    return Tuning?FMath::Clamp(Tuning->DeliveryFeePerCartonCents,0,1000000):20;
}

FText AMarketGameMode::TerminalClock() const
{
    const int32 T=int32(GetWorld()->GetTimeSeconds())+8*60;
    return FText::FromString(FString::Printf(TEXT("JOUR %d  /  %02d:%02d"),1+T/1440,(T/60)%24,T%60));
}

bool AMarketGameMode::SubmitTerminalOrder(const Market::BasketContents& Items)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Delivery) return false;
    const auto Before=Ledger;
    const auto Result=Ledger.OrderBatch(Items,DeliveryFeePerCarton());
    if(Result!=Market::Result::Ok) { Status=ErrorText(Result); return false; }
    if(!SaveSession()) { Ledger=Before; Status=TEXT("Commande annul\u00E9e : sauvegarde impossible."); return false; }
    Status=TEXT("Commande livr\u00E9e. La palette est devant le magasin.");
    Refresh(); PlayCue(TEXT("S_Validation"),.42f);
    return true;
}

bool AMarketGameMode::PurchaseProductLicense()
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending) return false;
    const auto Before=Ledger;
    const auto Result=Ledger.BuyExpansion();
    if(Result!=Market::Result::Ok) { Status=ErrorText(Result); return false; }
    if(!SaveSession()) { Ledger=Before; Status=TEXT("Licence non achet\u00E9e : sauvegarde impossible."); return false; }
    Status=TEXT("Licence acquise. Les clients demanderont les nouveaux produits \u00E0 la prochaine ouverture.");
    Refresh(); PlayCue(TEXT("S_Validation"),.42f);
    return true;
}

void AMarketGameMode::ChooseOrderProduct()
{
    if(!IsStore() || !bTransactionsAllowed) return;
    SelectedProduct=Market::Catalog[(Market::Index(SelectedProduct)+1)%Market::ProductCount];
    Refresh();
    Status=FString::Printf(TEXT("Commande sélectionnée : %s."),ProductName(SelectedProduct));
}

int32 AMarketGameMode::RestockSlot(const AMarketFixture& Fixture,int32 Slot) const
{
    const auto SKU=Ledger.Get().CarriedProduct;
    const int32 I=SlotIndex(Fixture,Slot), Capacity=AMarketFixture::SlotCapacity(SKU);
    if(!CanRestockShelf() || I==INDEX_NONE || !Fixture.Compatible(SKU) || !Fixture.HasColdAccess()
        || !PhysicalStock.Items[I].Accepts(SKU) || PhysicalStock.Items[I].Count>=Capacity || SlotPicking(I)) return INDEX_NONE;
    // Keep space for lifted articles until payment or an unpaid exit restores them.
    return VisibleInSlot(I);
}
FString AMarketGameMode::StockTargetHint(const AMarketFixture& Fixture,int32 Slot) const
{
    const int32 I=SlotIndex(Fixture,Slot);
    if(!Fixture.HasColdAccess())
        return I!=INDEX_NONE && PhysicalStock.Items[I].Assigned()?TEXT("F  Ouvrir  |  Flèches : prix  |  Suppr si vide"):TEXT("F  Ouvrir les portes");
    if(I==INDEX_NONE) return TEXT("Visez un emplacement de rayon");
    const auto& Cell=PhysicalStock.Items[I];
    if(!Ledger.Get().Carried)
    {
        if(Cell.Count>0 && Ledger.HasCartonInHands()) return TEXT("Clic droit : remettre un article dans le carton");
        if(!Cell.Assigned()) return TEXT("Emplacement libre : apportez un carton");
        const auto SKU=static_cast<Market::Product>(Cell.AssignedProductID);
        return FString::Printf(TEXT("%s  %s  (marché %s)  |  ↑↓ Prix%s"),Market::Definition(SKU).Name,*Money(Ledger.Price(SKU)),
            *Money(Ledger.ReferencePrice(SKU)),Cell.Count==0?TEXT("  |  Rupture"):TEXT(""));
    }
    const auto SKU=Ledger.Get().CarriedProduct;
    if(!Fixture.Compatible(SKU)) return TEXT("Produit incompatible avec ce meuble");
    if(!Cell.Accepts(SKU)) return Cell.Count==0?TEXT("Emplacement réservé. Suppr pour retirer l'étiquette."):TEXT("Emplacement réservé à un autre produit");
    if(Cell.Count>=AMarketFixture::SlotCapacity(SKU)) return TEXT("Emplacement plein : visez-en un autre");
    if(!bTransactionsAllowed) return TEXT("Transactions d\u00E9sactiv\u00E9es");
    if(bSavePending) return TEXT("Sauvegarde en attente. Appuyez sur F5.");
    if(SlotPicking(I)) return TEXT("Un client prend un article");
    return FString::Printf(TEXT("E  Remplir  |  Étagère %d / emplacement %d"),Slot/Market::Lanes+1,Slot%Market::Lanes+1);
}
bool AMarketGameMode::RestockAt(AMarketFixture& Fixture,int32 Slot,int32 ExpectedItem)
{
    if(ExpectedItem==INDEX_NONE || RestockSlot(Fixture,Slot)!=ExpectedItem) return false;
    const auto SKU=Ledger.Get().CarriedProduct;
    auto& Current=PhysicalStock.Items[SlotIndex(Fixture,Slot)];
    auto Next=Current;
    if(!Next.Place(SKU,AMarketFixture::SlotCapacity(SKU))||Ledger.RestockOne(true)!=Market::Result::Ok) return false;
    Current=Next;
    Status=Ledger.Get().Carried?TEXT("Article posé."):TEXT("Carton vide.");
    PlayCue(TEXT("S_Carton"),.42f);
    SavePlayerAction();
    return true;
}
void AMarketGameMode::RejectShelfPlacement(const AMarketFixture& Fixture,int32 Slot)
{
    if(!Ledger.HasCartonInHands() || Fixture.IsFurniturePacked()) return;
    Status=StockTargetHint(Fixture,Slot);
    if(!Fixture.Compatible(Ledger.Get().CarriedProduct)) PlayCue(TEXT("S_Carton"),.25f);
}
bool AMarketGameMode::CanHandleFurniture(const AMarketFixture& Fixture)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || Ledger.HasCartonInHands() ||
        (!Fixture.StorageType().IsSet() || FixtureFor(*Fixture.StorageType())!=&Fixture)) return false;
    bool bBusy=EmployeeUsingFurniture(Fixture);
    for(const auto& Pair:Reservations)
        for(const auto SKU:Market::Catalog)
            if(Fixture.Compatible(SKU) && Pair.Value.Contents[Market::Index(SKU)]>0) bBusy=true;
    if(bBusy) Status=TEXT("Ce meuble est utilisé. Attendez la fin du passage en rayon.");
    return !bBusy;
}
bool AMarketGameMode::ToggleFurniturePacking(AMarketFixture& Fixture)
{
    if(!CanHandleFurniture(Fixture)) return false;
    if(!Fixture.SetFurniturePacked(!Fixture.IsFurniturePacked()))
    {
        Status=TEXT("Libérez l’espace pour déballer le meuble.");
        return false;
    }
    Status=Fixture.IsFurniturePacked()?TEXT("Meuble emballé avec son contenu."):TEXT("Meuble déballé.");
    SaveFurnitureAction(Fixture);
    return true;
}
bool AMarketGameMode::PlaceFurniture(AMarketFixture& Fixture,const FHitResult& Floor,double Yaw)
{
    if(!CanHandleFurniture(Fixture)) return false;
    if(!Fixture.TryPlaceFurniture(Floor,Yaw))
    {
        Status=TEXT("Visez un sol libre à l’intérieur du magasin.");
        return false;
    }
    Status=TEXT("Meuble déplacé.");
    SaveFurnitureAction(Fixture);
    return true;
}
void AMarketGameMode::SaveFurnitureAction(const AMarketFixture& Fixture)
{
    PhysicalStock.Furniture[int32(*Fixture.StorageType())]=Fixture.FurniturePose();
    SavePlayerAction();
}
void AMarketGameMode::SavePlayerAction()
{
    Refresh();
    bSavePending=!SaveSession();
    if(bSavePending) Status+=TEXT(" F5 pour réessayer la sauvegarde.");
}
bool AMarketGameMode::WithdrawAt(const AMarketFixture& Fixture,int32 Slot)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Fixture.HasColdAccess()) return false;
    const int32 I=SlotIndex(Fixture,Slot);
    if(I==INDEX_NONE || SlotPicking(I) || !PhysicalStock.Items[I].Assigned() || VisibleInSlot(I)==0) return false;
    const auto SKU=static_cast<Market::Product>(PhysicalStock.Items[I].AssignedProductID);
    if(AvailableStock(SKU)<=0) { Status=TEXT("Ces articles sont réservés par les clients."); return false; }
    auto Next=PhysicalStock.Items[I];
    if(!Next.Withdraw()) return false;
    const auto R=Ledger.WithdrawOne(SKU);
    if(R!=Market::Result::Ok)
    {
        Status=R==Market::Result::WrongProduct?TEXT("Ce carton contient un autre produit."):
            R==Market::Result::CartonFull?TEXT("Ce carton est plein."):TEXT("Prenez un carton pour retirer cet article.");
        return false;
    }
    PhysicalStock.Items[I]=Next;
    Status=TEXT("Article remis dans le carton.");
    PlayCue(TEXT("S_Carton"),.42f);
    SavePlayerAction();
    return true;
}
TOptional<Market::Product> AMarketGameMode::ProductAt(const AMarketFixture& Fixture,int32 Slot) const
{
    const int32 I=SlotIndex(Fixture,Slot);
    if(I==INDEX_NONE || !PhysicalStock.Items[I].Assigned()) return {};
    return static_cast<Market::Product>(PhysicalStock.Items[I].AssignedProductID);
}
bool AMarketGameMode::SetProductPrice(Market::Product SKU,int64 Cents)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Ledger.SetPrice(SKU,Cents)) return false;
    Status=FString::Printf(TEXT("Prix de %s : %s"),Market::Definition(SKU).Name,*Money(Ledger.Price(SKU)));
    SavePlayerAction();
    return true;
}
bool AMarketGameMode::ChangeShelfPrice(const AMarketFixture& Fixture,int32 Slot,int32 Delta)
{
    if(!IsStore()||!bTransactionsAllowed||bSavePending||!Delta) return false;
    const int32 I=SlotIndex(Fixture,Slot);
    if(I==INDEX_NONE||!PhysicalStock.Items[I].Assigned()) return false;
    const auto SKU=static_cast<Market::Product>(PhysicalStock.Items[I].AssignedProductID);
    if(!SetProductPrice(SKU,Ledger.Price(SKU)+Delta))
    {
        Status=TEXT("Limite de prix atteinte.");
        return false;
    }
    return true;
}
bool AMarketGameMode::RemoveShelfLabel(const AMarketFixture& Fixture,int32 Slot)
{
    if(!IsStore()||!bTransactionsAllowed||bSavePending) return false;
    const int32 I=SlotIndex(Fixture,Slot);
    if(I==INDEX_NONE||!PhysicalStock.Items[I].Assigned()) return false;
    if(!PhysicalStock.Items[I].RemoveLabel())
    {
        Status=TEXT("Videz cet emplacement avant de retirer son étiquette.");
        return false;
    }
    Status=TEXT("Étiquette retirée. Emplacement libre.");
    SavePlayerAction();
    return true;
}
FString AMarketGameMode::StationHint(EMarketStation Station) const
{
    if(!bTransactionsAllowed) return TEXT("Transactions désactivées");
    switch(Station)
    {
        case EMarketStation::Order: return TEXT("E / clic gauche : ouvrir le terminal");
        case EMarketStation::Delivery: return Ledger.Get().Pending
            ? FString::Printf(TEXT("E  R\u00E9cup\u00E9rer : %s x%d  |  %d carton(s)"),ProductName(Ledger.Get().PendingProduct),int32(Ledger.Get().Pending),int32(Ledger.PendingCartons()))
            : TEXT("Aucune livraison en attente");
        case EMarketStation::Shelf:
        case EMarketStation::Freezer:
        case EMarketStation::Chiller: return TEXT("Visez une tablette pour le réassort");
        case EMarketStation::Checkout:
        {
            const auto* Basket=Reservations.Find(Queue.Front());
            return bCustomerReady&&Basket
                ? FString::Printf(TEXT("E  Encaisser %d article(s)  + %s"),Basket->Count(),*Money(Ledger.BasketTotal(Basket->Contents)))
                : TEXT("En attente d'un client");
        }
        case EMarketStation::Upgrade:
            return Ledger.Get().Upgraded?TEXT("Rayon d\u00E9j\u00E0 agrandi"):TEXT("Aucun agrandissement disponible pour le moment");
        default: return TEXT("");
    }
}
void AMarketGameMode::UseStation(EMarketStation Station)
{
    if(!IsStore()||!bTransactionsAllowed) return;
    if(bSavePending) { Status=TEXT("Sauvegarde en attente. F5 pour réessayer."); return; }
    using Market::Result;
    Result R=Result::InvalidRules;
    switch(Station)
    {
        case EMarketStation::Order:
            R=Ledger.Order(SelectedProduct);
            Status=FString::Printf(TEXT("%s command\u00E9 : %d/%d cartons sur la palette."),ProductName(SelectedProduct),int32(Ledger.PendingCartons()),int32(Market::DeliveryLimit));
            break;
        case EMarketStation::Delivery:
            R=Ledger.Pickup();
            if(R==Result::Ok && Market::IsSixPack(Ledger.Get().CarriedProduct))
            {
                Status=TEXT("Pack de six bouteilles : placez-le sur le rayon sec, sans frigo.");
                break;
            }
            switch(Market::Definition(Ledger.Get().CarriedProduct).StorageType)
            {
                case Market::Storage::Fridge: Status=TEXT("Apportez le carton au réfrigérateur et ouvrez les portes avec F."); break;
                case Market::Storage::Freezer: Status=TEXT("Apportez le carton au congélateur et ouvrez les portes avec F."); break;
                case Market::Storage::Shelf: Status=TEXT("Apportez le carton au rayon sec."); break;
            }
            break;
        case EMarketStation::Shelf:
        case EMarketStation::Freezer:
        case EMarketStation::Chiller: Status=TEXT("Visez une tablette compatible."); return;
        case EMarketStation::Checkout:
        {
            auto* C=FindCustomer(Queue.Front());
            if(!bCustomerReady||!C||C->Stage!=EMarketCustomerStage::QueueWaiting) { Status=TEXT("Aucun client prêt à payer."); return; }
            const auto* Basket=Reservations.Find(C->Id);
            if(!Basket) { Status=TEXT("Aucun panier à encaisser."); return; }
            R=Ledger.SellBasket(Basket->Contents);
            if(R==Result::Ok)
            {
                for(int32 I=0;I<UE_ARRAY_COUNT(PhysicalStock.Items);++I) PhysicalStock.Items[I].Count-=Basket->Lifted[I];
                Queue.Complete(C->Id); bCustomerReady=false; BeginExit(C,true);
            }
            Status=TEXT("Vente enregistrée. Merci et à bientôt !"); break;
        }
        case EMarketStation::Upgrade: Status=StationHint(Station); return;
    }
    if(R!=Result::Ok) { Status=ErrorText(R); return; }
    if(Station==EMarketStation::Checkout)
    {
        const FString Cue=FString::Printf(TEXT("S_Caisse%02d"),int32(Ledger.Get().Sold%3)+1); PlayCue(*Cue,.6f);
    }
    else PlayCue(Station==EMarketStation::Delivery||Station==EMarketStation::Shelf?TEXT("S_Carton"):TEXT("S_Validation"),.42f);
    Refresh();
    bSavePending=!SaveSession();
    if(bSavePending) Status+=TEXT(" Échec de sauvegarde. F5 pour réessayer.");
}
void AMarketGameMode::ToggleStore()
{
    if(!IsStore()||!bTransactionsAllowed) return;
    bStoreOpen=!bStoreOpen;
    if(bStoreOpen) bExpansionDemand=Ledger.Get().ExpansionLicense;
    Status=bStoreOpen?TEXT("Magasin ouvert : les clients peuvent entrer."):TEXT("Magasin fermé : terminez les clients présents.");
    PlayCue(TEXT("S_Validation"),.35f);
}
void AMarketGameMode::StartSession(bool bContinue)
{
    if(!IsMenu()) return;
    if(bContinue&&!HasSave()) { Status=TEXT("Aucune sauvegarde. Lancez une nouvelle partie."); return; }
    if(auto* GI=Cast<UMarketGameInstance>(GetWorld()->GetGameInstance())) { GI->bContinueSession=bContinue; GI->bStartedFromMenu=true; }
    UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/MarketEmpire/Maps/StoreV02")));
}
void AMarketGameMode::ReturnToMenu()
{
    if(bSavePending) { Status=TEXT("Sauvegarde en attente. F5 pour réessayer."); return; }
    if(IsStore()) UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/MarketEmpire/Maps/MainMenuV02")));
}
void AMarketGameMode::Quit()
{
    if(IsMenu()) UKismetSystemLibrary::QuitGame(this,UGameplayStatics::GetPlayerController(this,0),EQuitPreference::Quit,false);
}
FString AMarketGameMode::SavePath() const
{
    const bool bPIE=GetWorld() && GetWorld()->WorldType==EWorldType::PIE;
    return FPaths::Combine(FPaths::ProjectSavedDir(),bPIE ? TEXT("MarketEmpirePrototype.PIE.json") : TEXT("MarketEmpirePrototype.json"));
}
bool AMarketGameMode::HasSave() const
{
    const FString Path = SavePath();
    return IFileManager::Get().FileExists(*Path) || IFileManager::Get().FileExists(*(Path+TEXT(".bak")));
}
void AMarketGameMode::RetrySave()
{
    if (!IsStore() || !bTransactionsAllowed) return;
    bSavePending = !SaveSession();
    Status = bSavePending ? TEXT("Échec de sauvegarde. F5 pour réessayer.") : TEXT("Partie sauvegardée.");
}
bool AMarketGameMode::SaveSession() const { return SaveSessionAt(SavePath()); }
bool AMarketGameMode::SaveSessionAt(const FString& Path) const
{
    if (!bTransactionsAllowed) return false;
    const auto& S=Ledger.Get();
    const auto& R=Ledger.GetRules();
    auto O=MakeShared<FJsonObject>();
    O->SetNumberField(TEXT("schema"),13);
    MarketReserveSave::Write(*O,S);
    TArray<TSharedPtr<FJsonValue>> Furniture;
    for(const auto& Pose:PhysicalStock.Furniture)
    {
        if(!Pose.IsSet()) { Furniture.Add(MakeShared<FJsonValueNull>()); continue; }
        auto Row=MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("x"),Pose->Location.X);
        Row->SetNumberField(TEXT("y"),Pose->Location.Y);
        Row->SetNumberField(TEXT("z"),Pose->Location.Z);
        Row->SetNumberField(TEXT("yaw"),Pose->Yaw);
        Row->SetBoolField(TEXT("packed"),Pose->bPacked);
        Furniture.Add(MakeShared<FJsonValueObject>(Row));
    }
    O->SetArrayField(TEXT("displayFurniture"),Furniture);
    O->SetNumberField(TEXT("deliveryFeesPaid"),double(S.DeliveryFeesPaid));
    O->SetBoolField(TEXT("expansionLicense"),S.ExpansionLicense);
    O->SetBoolField(TEXT("expansionLicensePaid"),S.ExpansionLicensePaid);
    if(int32(S.GroundTailCount)!=AdditionalGround.Num()) return false;
    TArray<TSharedPtr<FJsonValue>> GroundBoxes;
    for(int32 I=0;I<AdditionalGround.Num();++I)
    {
        const auto& Box=AdditionalGround[I];
        const auto& Stock=S.GroundTail[I];
        const bool bLanded=Box.Actor.IsValid() && Box.Actor->IsReadyToPickUp() && ADroppedMarketCarton::IsPlayableFloorPoint(Box.Actor->GetCartonBase());
        const FVector At=bLanded?Box.Actor->GetCartonBase():Box.Location;
        const auto Row=MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("product"),int32(Stock.SKU));
        Row->SetNumberField(TEXT("count"),double(Stock.Count));
        Row->SetBoolField(TEXT("empty"),Stock.Empty);
        Row->SetNumberField(TEXT("boxCategory"),int32(Stock.Box));
        Row->SetNumberField(TEXT("x"),At.X); Row->SetNumberField(TEXT("y"),At.Y); Row->SetNumberField(TEXT("z"),At.Z);
        Row->SetNumberField(TEXT("yaw"),bLanded?Box.Actor->GetActorRotation().Yaw:Box.Yaw);
        GroundBoxes.Add(MakeShared<FJsonValueObject>(Row));
    }
    O->SetArrayField(TEXT("additionalGroundCartons"),GroundBoxes);
    TArray<TSharedPtr<FJsonValue>> DeliveryQueue;
    for(std::size_t I=0;I<S.PendingTailCount;++I) DeliveryQueue.Add(MakeShared<FJsonValueNumber>(int32(S.PendingTail[I])));
    O->SetArrayField(TEXT("deliveryQueue"),DeliveryQueue);
    O->SetBoolField(TEXT("emptyCarriedCarton"),S.EmptyCarriedCarton);
    O->SetBoolField(TEXT("emptyDroppedCarton"),S.EmptyDroppedCarton);
    O->SetNumberField(TEXT("carriedBoxCategory"),int32(S.CarriedBox));
    O->SetNumberField(TEXT("droppedBoxCategory"),int32(S.DroppedBox));
    TArray<TSharedPtr<FJsonValue>> Position, FrozenPosition;
    for(int32 I=0;I<UE_ARRAY_COUNT(PhysicalStock.Items);++I)
    {
        const auto& Slot=PhysicalStock.Items[I];
        auto Cell=MakeShared<FJsonObject>();
        Cell->SetNumberField(TEXT("product"),Slot.AssignedProductID+1);
        Cell->SetNumberField(TEXT("units"),Slot.Count);
        auto& Cells=I<int32(Market::Storage::Freezer)*Market::SlotsPerFixture?Position:FrozenPosition;
        Cells.Add(MakeShared<FJsonValueObject>(Cell));
    }
    O->SetArrayField(TEXT("shelfSlots"),Position);
    O->SetArrayField(TEXT("freezerSlots"),FrozenPosition);
    O->SetNumberField(TEXT("cerealCartonCapacity"),Ledger.CartonCapacity(Market::Product::Cereals));
    O->SetNumberField(TEXT("colaCartonCapacity"),Ledger.CartonCapacity(Market::Product::Cola));
    O->SetNumberField(TEXT("grossSales"),double(S.GrossSales));
    O->SetNumberField(TEXT("cerealPrice"),double(S.CerealPrice));
    O->SetNumberField(TEXT("colaPrice"),double(S.ColaPrice));
    TArray<TSharedPtr<FJsonValue>> NewProducts;
    for(std::size_t I=2;I<Market::ProductCount;++I)
    {
        const auto SKU=Market::Catalog[I];
        const auto& Data=S.Extra[I-2];
        auto Row=MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("product"),int32(SKU));
        Row->SetNumberField(TEXT("units"),Data.Shelf);
        Row->SetNumberField(TEXT("orders"),Data.Orders);
        Row->SetNumberField(TEXT("sold"),Data.Sold);
        Row->SetNumberField(TEXT("price"),Data.Price);
        Row->SetNumberField(TEXT("carton"),Ledger.CartonCapacity(SKU));
        NewProducts.Add(MakeShared<FJsonValueObject>(Row));
    }
    O->SetArrayField(TEXT("additionalProducts"),NewProducts);
    O->SetNumberField(TEXT("cash"),double(S.Cash)); O->SetNumberField(TEXT("orders"),double(S.Orders));
    O->SetNumberField(TEXT("pending"),double(S.Pending)); O->SetNumberField(TEXT("carried"),double(S.Carried));
    O->SetNumberField(TEXT("shelf"),double(S.Shelf)); O->SetNumberField(TEXT("sold"),double(S.Sold));
    O->SetBoolField(TEXT("upgraded"),S.Upgraded);
    O->SetNumberField(TEXT("dropped"),double(S.Dropped));
    O->SetNumberField(TEXT("colaShelf"),double(S.ColaShelf));
    O->SetNumberField(TEXT("colaOrders"),double(S.ColaOrders));
    O->SetNumberField(TEXT("colaSold"),double(S.ColaSold));
    O->SetNumberField(TEXT("pendingProduct"),int32(S.PendingProduct));
    O->SetNumberField(TEXT("carriedProduct"),int32(S.CarriedProduct));
    O->SetNumberField(TEXT("droppedProduct"),int32(S.DroppedProduct));
    if(Ledger.HasCartonOnGround())
    {
        const bool bOnGround=IsValid(DroppedCarton) && DroppedCarton->IsReadyToPickUp() && ADroppedMarketCarton::IsPlayableFloorPoint(DroppedCarton->GetCartonBase());
        const FVector At=bOnGround?DroppedCarton->GetCartonBase():DroppedLocation;
        const double Yaw=bOnGround?DroppedCarton->GetActorRotation().Yaw:DroppedYaw;
        O->SetNumberField(TEXT("dropX"),At.X);
        O->SetNumberField(TEXT("dropY"),At.Y);
        O->SetNumberField(TEXT("dropZ"),At.Z);
        O->SetNumberField(TEXT("dropYaw"),Yaw);
    }
    O->SetNumberField(TEXT("initialCash"),double(R.InitialCash)); O->SetNumberField(TEXT("packSize"),double(R.PackSize));
    O->SetNumberField(TEXT("packCost"),double(R.PackCost)); O->SetNumberField(TEXT("unitPrice"),double(R.UnitPrice));
    O->SetNumberField(TEXT("baseCapacity"),double(R.BaseCapacity)); O->SetNumberField(TEXT("expandedCapacity"),double(R.ExpandedCapacity)); O->SetNumberField(TEXT("upgradeCost"),double(R.UpgradeCost));
    FString Text;
    auto Writer=TJsonWriterFactory<>::Create(&Text);
    if (!FJsonSerializer::Serialize(O,Writer)) return false;
    IFileManager& Files=IFileManager::Get();
    const FString Temp=Path+TEXT(".tmp"), Backup=Path+TEXT(".bak"), BackupTemp=Backup+TEXT(".tmp");
    Files.MakeDirectory(*FPaths::GetPath(Path),true);
    if (!FFileHelper::SaveStringToFile(Text,*Temp)) return false;
    Market::Ledger Verified(R);
    if (!ReadSessionFile(Temp,Verified)) return false;
    if (Files.FileExists(*Path))
    {
        if (ReadSessionFile(Path,Verified))
        {
            if (Files.Copy(*BackupTemp,*Path,true,true)!=COPY_OK || !ReadSessionFile(BackupTemp,Verified) ||
                !Files.Move(*Backup,*BackupTemp,true,true,false,true)) return false;
        }
    }
    return Files.Move(*Path,*Temp,true,true,false,true);
}
bool AMarketGameMode::LoadSessionAt(const FString& Path, bool& bRecovered)
{
    bRecovered = false;
    if (!ReadSessionFile(Path,Ledger,&DroppedLocation,&DroppedYaw,&PhysicalStock,&AdditionalGround))
    {
        if(!ReadSessionFile(Path+TEXT(".bak"),Ledger,&DroppedLocation,&DroppedYaw,&PhysicalStock,&AdditionalGround)) return false;
        bRecovered=true;
    }
    for(int32 I=0;I<Market::StorageCount;++I)
    {
        const auto& Pose=PhysicalStock.Furniture[I].IsSet()?PhysicalStock.Furniture[I]:NativeFurniture[I];
        if(auto* F=FixtureFor(static_cast<Market::Storage>(I)); F && Pose.IsSet()) F->RestoreFurniturePose(*Pose);
    }
    return true;
}
bool AMarketGameMode::ReadSessionFile(const FString& Path, Market::Ledger& Target,FVector* OutLocation,float* OutYaw,FSlotStock* OutStock,TArray<FGroundBox>* OutGround) const
{
    FString Text; if (!FFileHelper::LoadFileToString(Text,*Path)) return false;
    TSharedPtr<FJsonObject> O;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O) || !O.IsValid()) return false;
    auto Read=[&](const TCHAR* Key, Market::Amount& Out) {
        double N=0; if (!O->TryGetNumberField(Key,N) || !FMath::IsFinite(N) || N<0 || N>1000000000000.0) return false;
        Out=static_cast<Market::Amount>(N); return double(Out)==N;
    };
    Market::State S; Market::Amount Schema=0;
    auto ReadBoxCategory=[](const FJsonObject& Object,const TCHAR* Key,Market::BoxCategory& Out)
    {
        const auto Field=Object.TryGetField(Key);
        if(!Field || Field->Type!=EJson::Number) return false;
        const double Value=Field->AsNumber();
        if(!FMath::IsFinite(Value) || Value<0. ||
            Value>int32(Market::BoxCategory::Large) || Value!=double(int32(Value))) return false;
        Out=static_cast<Market::BoxCategory>(int32(Value));
        return true;
    };
    if (!Read(TEXT("schema"),Schema) || (Schema<1 || Schema>13) || !Read(TEXT("cash"),S.Cash) || !Read(TEXT("orders"),S.Orders) ||
        !Read(TEXT("pending"),S.Pending) || !Read(TEXT("carried"),S.Carried) || !Read(TEXT("shelf"),S.Shelf) ||
        !Read(TEXT("sold"),S.Sold) || !O->TryGetBoolField(TEXT("upgraded"),S.Upgraded)) return false;
    if(Schema>=12)
    {
        if(!Read(TEXT("deliveryFeesPaid"),S.DeliveryFeesPaid) || !O->TryGetBoolField(TEXT("expansionLicense"),S.ExpansionLicense) ||
            !O->TryGetBoolField(TEXT("expansionLicensePaid"),S.ExpansionLicensePaid)) return false;
    }
    else S.ExpansionLicense=true;
    const int32 SavedProductCount=Schema>=9?int32(Market::ProductCount):Schema==8?8:Schema>=6?7:Schema==5?4:2;
    FVector Ground=FVector::ZeroVector;
    double GroundYaw=0.;
    if(Schema>=2)
    {
        auto ReadProduct=[&](const TCHAR* Key,Market::Product& P) {
            Market::Amount N=0; if(!Read(Key,N) || N>=SavedProductCount) return false;
            P=static_cast<Market::Product>(N); return true;
        };
        if(!Read(TEXT("dropped"),S.Dropped) || !Read(TEXT("colaShelf"),S.ColaShelf) ||
            !Read(TEXT("colaOrders"),S.ColaOrders) || !Read(TEXT("colaSold"),S.ColaSold) ||
            !ReadProduct(TEXT("pendingProduct"),S.PendingProduct) || !ReadProduct(TEXT("carriedProduct"),S.CarriedProduct) ||
            !ReadProduct(TEXT("droppedProduct"),S.DroppedProduct)) return false;
        if(Schema>=7 && (!O->TryGetBoolField(TEXT("emptyCarriedCarton"),S.EmptyCarriedCarton)
            || !O->TryGetBoolField(TEXT("emptyDroppedCarton"),S.EmptyDroppedCarton))) return false;
        // Earlier saves retain the SKU of a full carton and anonymize an empty one.
        S.CarriedBox=Market::BoxForProduct(S.CarriedProduct);
        S.DroppedBox=Market::BoxForProduct(S.DroppedProduct);
        if(Schema>=13 && (!ReadBoxCategory(*O,TEXT("carriedBoxCategory"),S.CarriedBox) ||
            !ReadBoxCategory(*O,TEXT("droppedBoxCategory"),S.DroppedBox))) return false;
        if(S.Dropped || S.EmptyDroppedCarton)
        {
            auto Coord=[&](const TCHAR* Key,double& N,double MaxAbs) {
                return O->TryGetNumberField(Key,N)&&FMath::IsFinite(N)&&FMath::Abs(N)<=MaxAbs;
            };
            if(!Coord(TEXT("dropX"),Ground.X,100000) || !Coord(TEXT("dropY"),Ground.Y,100000) ||
                !Coord(TEXT("dropZ"),Ground.Z,100) || !Coord(TEXT("dropYaw"),GroundYaw,360) || !ADroppedMarketCarton::IsPlayableFloorPoint(Ground)) return false;
        }
    }
    if(Schema>=10)
    {
        const TArray<TSharedPtr<FJsonValue>>* QueueValues=nullptr;
        if(!O->TryGetArrayField(TEXT("deliveryQueue"),QueueValues) || !QueueValues || QueueValues->Num()>=int32(Market::DeliveryLimit)) return false;
        for(const auto& Value:*QueueValues)
        {
            double SKU=-1.;
            if(!Value || Value->Type!=EJson::Number || !Value->TryGetNumber(SKU) || !FMath::IsFinite(SKU) || SKU<0. || SKU>=SavedProductCount || double(int32(SKU))!=SKU) return false;
            S.PendingTail[S.PendingTailCount++]=static_cast<Market::Product>(int32(SKU));
        }
    }
    const auto& R=Target.GetRules();
    const TPair<const TCHAR*,Market::Amount> Checks[]={{TEXT("initialCash"),R.InitialCash},{TEXT("packSize"),R.PackSize},{TEXT("packCost"),R.PackCost},{TEXT("unitPrice"),R.UnitPrice},{TEXT("upgradeCost"),R.UpgradeCost}};
    for (const auto& Check: Checks) { Market::Amount Value=0; if (!Read(Check.Key,Value) || Value!=Check.Value) return false; }
    Market::Amount Base=0,Expanded=0;
    if(!Read(TEXT("baseCapacity"),Base) || !Read(TEXT("expandedCapacity"),Expanded)) return false;
    const bool bLiftedLegacy=Schema==1 && Base==12 && Expanded==24 && R.BaseCapacity==24 && R.ExpandedCapacity==48;
    if((!bLiftedLegacy && (Base!=R.BaseCapacity || Expanded!=R.ExpandedCapacity)) ||
        (Schema==1 && S.Shelf>(S.Upgraded?Expanded:Base))) return false;
    FSlotStock Stock;
    if(Schema>=4)
    {
        if(Schema>=5)
        {
            const TArray<TSharedPtr<FJsonValue>>* More=nullptr;
            if(!O->TryGetArrayField(TEXT("additionalProducts"),More)||!More||More->Num()!=SavedProductCount-2) return false;
            for(int32 I=0;I<More->Num();++I)
            {
                const TSharedPtr<FJsonObject>* Row=nullptr;
                if(!(*More)[I]||!(*More)[I]->TryGetObject(Row)||!Row||!Row->IsValid()) return false;
                auto Field=[&](const TCHAR* Key,Market::Amount& Out)
                {
                    double V=0.;
                    if(!(*Row)->TryGetNumberField(Key,V)||!FMath::IsFinite(V)||V<0.||V>Market::Limit||V!=FMath::FloorToDouble(V)) return false;
                    Out=static_cast<Market::Amount>(V); return true;
                };
                auto& Data=S.Extra[I];
                Market::Amount SKU=0,Carton=0;
                if(!Field(TEXT("product"),SKU)||SKU!=I+2||!Field(TEXT("carton"),Carton)||Carton!=Target.CartonCapacity(static_cast<Market::Product>(SKU))
                    ||!Field(TEXT("units"),Data.Shelf)||!Field(TEXT("orders"),Data.Orders)||!Field(TEXT("sold"),Data.Sold)
                    ||!Field(TEXT("price"),Data.Price)) return false;
            }
        }
        Market::Amount CerealBox=0,ColaBox=0;
        if(!Read(TEXT("cerealCartonCapacity"),CerealBox)||CerealBox!=Target.CartonCapacity(Market::Product::Cereals)
            ||!Read(TEXT("colaCartonCapacity"),ColaBox)||ColaBox!=Target.CartonCapacity(Market::Product::Cola)) return false;
        if(!Read(TEXT("grossSales"),S.GrossSales) || !Read(TEXT("cerealPrice"),S.CerealPrice) || !Read(TEXT("colaPrice"),S.ColaPrice)) return false;
        const TArray<TSharedPtr<FJsonValue>>* Data=nullptr;
        if(!O->TryGetArrayField(TEXT("shelfSlots"),Data) || !Data || Data->Num()!=2*Market::SlotsPerFixture) return false;
        TArray<TSharedPtr<FJsonValue>> Cells=*Data;
        if(Schema>=13)
        {
            const TArray<TSharedPtr<FJsonValue>>* Frozen=nullptr;
            if(!O->TryGetArrayField(TEXT("freezerSlots"),Frozen) || !Frozen || Frozen->Num()!=Market::SlotsPerFixture) return false;
            Cells.Append(*Frozen);
        }
        Market::BasketContents Counts={};
        for(int32 I=0;I<Cells.Num();++I)
        {
            const TSharedPtr<FJsonObject>* Cell=nullptr;
            double ID=0., Units=0.;
            if(!Cells[I] || !Cells[I]->TryGetObject(Cell) || !Cell || !Cell->IsValid() ||
                !(*Cell)->TryGetNumberField(TEXT("product"),ID) || !(*Cell)->TryGetNumberField(TEXT("units"),Units) ||
                !FMath::IsFinite(ID) || !FMath::IsFinite(Units) || Units<0. || Units>Market::Limit ||
                ID<0. || ID>SavedProductCount || ID!=FMath::FloorToDouble(ID) || Units!=FMath::FloorToDouble(Units)) return false;
            if(ID==0.)
            {
                if(Units!=0.) return false;
                continue;
            }
            const auto Product=static_cast<Market::Product>(int32(ID)-1);
            const int32 Which=I/Market::SlotsPerFixture;
            if(int32(Market::Definition(Product).StorageType)!=Which
                || Units>AMarketFixture::SlotCapacity(Product)) return false;
            Stock.Items[I]={int32(Product),int32(Units)};
            Counts[int32(Product)]+=int32(Units);
        }
        Market::Amount Total=0;
        for(std::size_t I=0;I<Market::ProductCount;++I)
        {
            if(I>=2 && Counts[I]!=S.Extra[I-2].Shelf) return false;
            Total+=Counts[I];
        }
        if(Total!=S.Shelf || Counts[1]!=S.ColaShelf) return false;
    }
    else
    {
        if(S.Sold>Market::Limit) return false;
        if(R.PackSize!=Target.CartonCapacity(Market::Product::Cereals)||R.PackSize!=Target.CartonCapacity(Market::Product::Cola)) return false;
        S.GrossSales=S.Sold*R.UnitPrice;
        FDeckStock Legacy;
        if(Schema==3)
        {
            const TArray<TSharedPtr<FJsonValue>>* Data=nullptr;
            if(!O->TryGetArrayField(TEXT("deckStock"),Data) || !Data || Data->Num()!=8) return false;
            int32 Counts[2]={};
            for(int32 I=0;I<8;++I)
            {
                double V=0.;
                if(!(*Data)[I] || !(*Data)[I]->TryGetNumber(V) || !FMath::IsFinite(V) || V<0 || V>12 || V!=FMath::FloorToDouble(V)) return false;
                Legacy.Items[I]=int32(V); Counts[I/4]+=int32(V);
            }
            if(Counts[0]+Counts[1]!=S.Shelf || Counts[1]!=S.ColaShelf) return false;
        }
        else
        {
            for(int32 SKU=0;SKU<2;++SKU)
            {
                auto Remaining=SKU?S.ColaShelf:S.Shelf-S.ColaShelf;
                if(Remaining<0||Remaining>48) return false;
                for(const int32 Deck:{1,2,0,3})
                {
                    const int32 N=int32(FMath::Min<Market::Amount>(Remaining,12));
                    Legacy.Items[4*SKU+Deck]=N;
                    Remaining-=N;
                }
            }
        }
        for(int32 I=0;I<8;++I)
        {
            const auto SKU=static_cast<Market::Product>(I/4);
            for(int32 J=0;J<Legacy.Items[I];++J)
                if(!Stock.Items[I*Market::Lanes+J%Market::Lanes].Place(SKU,AMarketFixture::SlotCapacity(SKU))) return false;
        }
    }
    TArray<FGroundBox> GroundTail;
    if(Schema>=11)
    {
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(!O->TryGetArrayField(TEXT("additionalGroundCartons"),Rows) || !Rows || Rows->Num()>=int32(Market::GroundLimit)) return false;
        for(const auto& Value:*Rows)
        {
            const TSharedPtr<FJsonObject>* Row=nullptr;
            if(!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid()) return false;
            double ID=-1., Count=-1., Yaw=0.;
            bool Empty=false;
            FVector At;
            if(!(*Row)->TryGetNumberField(TEXT("product"),ID) || !FMath::IsFinite(ID) || ID<0. || ID>=SavedProductCount || double(int32(ID))!=ID ||
                !(*Row)->TryGetNumberField(TEXT("count"),Count) || !FMath::IsFinite(Count) || Count<0. || Count>24. || double(int32(Count))!=Count ||
                !(*Row)->TryGetBoolField(TEXT("empty"),Empty) ||
                !(*Row)->TryGetNumberField(TEXT("x"),At.X) || !(*Row)->TryGetNumberField(TEXT("y"),At.Y) ||
                !(*Row)->TryGetNumberField(TEXT("z"),At.Z) || !ADroppedMarketCarton::IsPlayableFloorPoint(At) ||
                !(*Row)->TryGetNumberField(TEXT("yaw"),Yaw) || !FMath::IsFinite(Yaw) || FMath::Abs(Yaw)>360.) return false;
            const auto Product=static_cast<Market::Product>(int32(ID));
            auto Category=Market::BoxForProduct(Product);
            if(Schema>=13 && !ReadBoxCategory(**Row,TEXT("boxCategory"),Category)) return false;
            S.GroundTail[S.GroundTailCount++]={Product,Market::Amount(Count),Empty,Category};
            GroundTail.Add(FGroundBox{nullptr,At,float(Yaw)});
        }
    }
    if(Schema>=13)
    {
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(!MarketReserveSave::Read(*O,S) || !O->TryGetArrayField(TEXT("displayFurniture"),Rows) ||
            !Rows || Rows->Num()!=Market::StorageCount) return false;
        for(int32 I=0;I<Rows->Num();++I)
        {
            const auto& Value=(*Rows)[I];
            if(!Value) return false;
            if(Value->IsNull()) continue;
            const TSharedPtr<FJsonObject>* Row=nullptr;
            FMarketFurniturePose Pose;
            if(!Value->TryGetObject(Row) || !Row || !Row->IsValid() ||
                !(*Row)->TryGetNumberField(TEXT("x"),Pose.Location.X) || !(*Row)->TryGetNumberField(TEXT("y"),Pose.Location.Y) ||
                !(*Row)->TryGetNumberField(TEXT("z"),Pose.Location.Z) || !(*Row)->TryGetNumberField(TEXT("yaw"),Pose.Yaw) ||
                !(*Row)->TryGetBoolField(TEXT("packed"),Pose.bPacked) || !Pose.IsValid()) return false;
            Stock.Furniture[I]=Pose;
        }
    }
    if(!Target.Restore(S,Schema>=11)) return false;
    if(OutGround) *OutGround=MoveTemp(GroundTail);
    if(OutStock) *OutStock=Stock;
    if(OutLocation) *OutLocation=Ground;
    if(OutYaw) *OutYaw=static_cast<float>(GroundYaw);
    return true;
}
