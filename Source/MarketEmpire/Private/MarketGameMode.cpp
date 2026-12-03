#include "MarketGameMode.h"
#include "MarketCharacter.h"
#include "MarketCustomer.h"
#include "StoreCustomerCharacter.h"
#include "StoreCustomerSpawner.h"
#include "MarketReserveRack.h"
#include "MarketNavigation.h"
#include "MarketFurnitureSpec.h"
#include "MarketReserveWorker.h"
#include "MarketDoor.h"
#include "MarketCartonLabel.h"
#include "MarketCartonDeposit.h"
#include "MarketOakDisplays.h"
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
TSharedRef<FJsonObject> WriteFurniturePose(const FMarketFurniturePose& Pose)
{
    auto Row=MakeShared<FJsonObject>();
    Row->SetNumberField(TEXT("x"),Pose.Location.X);
    Row->SetNumberField(TEXT("y"),Pose.Location.Y);
    Row->SetNumberField(TEXT("z"),Pose.Location.Z);
    Row->SetNumberField(TEXT("yaw"),Pose.Yaw);
    Row->SetBoolField(TEXT("packed"),Pose.bPacked);
    return Row;
}
bool ReadFurniturePose(const FJsonObject& Row,FMarketFurniturePose& Pose)
{
    return Row.TryGetNumberField(TEXT("x"),Pose.Location.X) && Row.TryGetNumberField(TEXT("y"),Pose.Location.Y) &&
        Row.TryGetNumberField(TEXT("z"),Pose.Location.Z) && Row.TryGetNumberField(TEXT("yaw"),Pose.Yaw) &&
        Row.TryGetBoolField(TEXT("packed"),Pose.bPacked) && Pose.IsValid();
}
TSharedPtr<FJsonValue> WriteShelfCell(const Market::ShelfSlot& Slot)
{
    auto Cell=MakeShared<FJsonObject>();
    Cell->SetNumberField(TEXT("product"),Slot.AssignedProductID+1);
    Cell->SetNumberField(TEXT("units"),Slot.Count);
    return MakeShared<FJsonValueObject>(Cell);
}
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
const FVector ExitOutside(-1010,65,0);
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
        if(GetWorld()->GetMapName().EndsWith(TEXT("StoreV02"))) MarketOakDisplays::PlaceProduceStand(*GetWorld());
        MarketNavigation::PrepareStore(*GetWorld());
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
        StartCustomerFlow();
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
        case EMarketStation::Checkout: if(Checkout) return false; Checkout=Actor; NativeFurniture[int32(Market::Furniture::Checkout)]=Actor->FurniturePose(); break;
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
        MeasureFurnitureDock();
        TArray<AActor*> Bins;
        UGameplayStatics::GetAllActorsWithTag(this, TEXT("MarketRecycleBin"), Bins);
        for (AActor* Bin : Bins) UMarketCartonDeposit::Install(*Bin);
        if(!Bins.IsEmpty()) RecyclingBin=Bins[0];
        ReserveRack=GetWorld()->SpawnActor<AMarketReserveRack>(FVector(-145,-431,0),FRotator(0,-90,0));
        if(ReserveRack)
        {
            NativeFurniture[int32(Market::Furniture::ReserveRack)]=ReserveRack->FurniturePose();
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
    const int32 Group=DisplayIndex(Fixture);
    return Group==INDEX_NONE || Fixture.IsBeingPositioned()?INDEX_NONE:Group*Market::SlotsPerFixture+Slot;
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
    for(int32 Offset=Deck*Market::Lanes;Offset<PhysicalStock.Items.Num();Offset+=Market::SlotsPerFixture)
        for(int32 I=0;I<Market::Lanes;++I)
            if(PhysicalStock.Items[Offset+I].AssignedProductID==int32(SKU)) Total+=PhysicalStock.Items[Offset+I].Count;
    return Total;
}
int32 AMarketGameMode::VisibleInSlot(int32 Index) const
{
    int32 Taken=0;
    for(const auto& P:Reservations) Taken+=P.Value.Lifted.FindRef(Index);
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
    for(int32 I=0;I<PhysicalStock.Items.Num();++I)
        if(PhysicalStock.Items[I].AssignedProductID==int32(Product)) Total+=VisibleInSlot(I);
    return Total;
}
void AMarketGameMode::Refresh()
{
    const auto& S=Ledger.Get();
    RefreshFurnitureParcels();
    if(ReserveRack && !ReserveRack->IsFurniturePacked()) ReserveRack->Display(S.Reserve);
    int32 RackOrdinal=1;
    for(const auto& Actor:Installed)
        if(auto* Rack=Cast<AMarketReserveRack>(Actor.Get()))
        {
            if(!Rack->IsFurniturePacked()) Rack->Display(S.Reserve,RackOrdinal*Market::ReserveBays);
            ++RackOrdinal;
        }
    for(int32 Group=0;Group<PhysicalStock.Items.Num()/Market::SlotsPerFixture;++Group)
    {
        auto* F=DisplayAt(Group);
        if(!F || F->IsFurniturePacked()) continue;
        TArray<Market::ShelfSlot> Slots;
        int32 Shown=0;
        for(int32 I=0;I<Market::SlotsPerFixture;++I)
        {
            const int32 Index=Group*Market::SlotsPerFixture+I;
            auto Slot=PhysicalStock.Items[Index];
            Slot.Count=VisibleInSlot(Index);
            Shown+=Slot.Count;
            Slots.Add(Slot);
        }
        const TCHAR* Caption=F->Station()==EMarketStation::Shelf?TEXT("ÉPICERIE"):
            F->Station()==EMarketStation::Chiller?TEXT("BOISSONS FRAÎCHES"):TEXT("SURGELÉS");
        F->SetLabel(FString::Printf(TEXT("%s  %d"),Caption,Shown));
        F->DisplaySlots(Slots,Ledger);
    }
    if(Delivery)
    {
        Delivery->SetLabel(S.Pending?FString::Printf(TEXT("LIVRAISONS : %d / %d"),int32(Ledger.PendingCartons()),int32(Market::DeliveryLimit)):TEXT("LIVRAISONS"));
        Delivery->SetDeliveryCartons(int32(Ledger.PendingCartons()));
        MarketCartonLabel::Update(*Delivery,Delivery->GetRootComponent(),S.PendingProduct,int32(S.Pending),AMarketFixture::DeliveryCartonOffset(0));
    }
    if(OrderDesk) OrderDesk->SetLabel(FString::Printf(TEXT("COMMANDES : %s"),ProductName(SelectedProduct)));
    auto LabelTill=[&](AMarketFixture* Till)
    {
        if(Till && Till->Station()==EMarketStation::Checkout && !Till->IsFurniturePacked())
            Till->SetLabel(IsCashierAssigned(*Till)?TEXT("CAISSE · PERSONNEL"):
                CheckoutSession(*Till)?TEXT("CLIENT PRÊT"):TEXT("CAISSE"));
    };
    LabelTill(Checkout);
    for(const auto& F:Installed) LabelTill(F.Get());
    if(Upgrade) Upgrade->SetLabel(S.Upgraded?TEXT("RAYON AGRANDI"):TEXT("AGRANDISSEMENT"));
}
void AMarketGameMode::StartCustomerFlow()
{
    for(TActorIterator<AStoreCustomerSpawner> It(GetWorld());It;++It) { CustomerSpawner=*It; break; }
    if(!CustomerSpawner)
    {
        CustomerSpawner=GetWorld()->SpawnActor<AStoreCustomerSpawner>(OutsideEntry,FRotator::ZeroRotator);
        if(!CustomerSpawner) return;
        CustomerSpawner->ExitPoint->SetWorldLocation(ExitOutside);
        CustomerSpawner->BaseSpawnInterval=Tuning->CustomerInterval;
        CustomerSpawner->MaxConcurrentCustomers=Tuning->MaxCustomers;
    }
    CustomerSpawner->StoreReputation=int32(Ledger.Get().Reputation);
}

void AMarketGameMode::RegisterArrivingCustomer(AStoreCustomerCharacter& Customer)
{
    const uint64 Id=NextCustomerId++;
    Customer.Initialize(Id,Tuning->CustomerWalkSpeed,int32(Id%15));
    Customers.Add(&Customer);
    Customer.SetPath({InsideEntry,FVector(-200,-65,0),BrowsePoint},150.);
    PlayCue(TEXT("S_Porte"),.2f);
}

void AMarketGameMode::ApplyCustomerFeedback(int32 Delta,const FText& Reason)
{
    const auto Previous=Ledger.Get().Reputation;
    Ledger.AdjustReputation(Delta);
    Status=FString::Printf(TEXT("%s · Réputation %lld/100"),*Reason.ToString(),Ledger.Get().Reputation);
    if(Delta<0 && Previous!=Ledger.Get().Reputation) SavePlayerAction();
}

AMarketCustomer* AMarketGameMode::FindCustomer(uint64 Id) const
{
    if(!Id) return nullptr;
    for(const auto& C:Customers) if(IsValid(C.Get())&&C->Id==Id) return C.Get();
    return nullptr;
}
void AMarketGameMode::BeginExit(AMarketCustomer* C,bool bPurchased,const TCHAR* Reason,int32 ReputationDelta)
{
    if(!IsValid(C) || C->Stage==EMarketCustomerStage::Leaving) return;
    if(const auto* Held=Reservations.Find(C->Id))
    {
        if(Held->ColdLease.IsValid()) Held->ColdLease->SetCustomerColdAccess(false);
        if(auto* Lane=CheckoutLanes.Find(Held->Till.Get()))
        {
            Lane->Queue.Remove(C->Id);
            if(!bPurchased && Lane->Session.CustomerId==C->Id) Lane->Session={};
        }
    }
    Reservations.Remove(C->Id);
    C->Stage=EMarketCustomerStage::Leaving;
    if(bPurchased) C->TakeCheckoutBag();
    else C->SetBasketProducts(0,0);
    auto* Shopper=Cast<AStoreCustomerCharacter>(C);
    C->SetPath({Shopper?Shopper->ExitLocation():ExitOutside},90.);
    if(bPurchased || (Reason && ReputationDelta))
        ApplyCustomerFeedback(bPurchased?2:ReputationDelta,FText::FromString(bPurchased?TEXT("Client satisfait"):Reason));
    if(Shopper) Shopper->ConcludeVisit(bPurchased,Reason,ReputationDelta);
}
Market::Result AMarketGameMode::PayBasket(AMarketCustomer& Customer,const FBasket& Basket)
{
    Market::BasketContents Lifted{};
    for(const auto& Lift:Basket.Lifted)
    {
        if(!PhysicalStock.Items.IsValidIndex(Lift.Key)) return Market::Result::NoStock;
        const auto& Slot=PhysicalStock.Items[Lift.Key];
        if(!Slot.Assigned() || Lift.Value<=0 || Lift.Value>Slot.Count) return Market::Result::NoStock;
        Lifted[Slot.AssignedProductID]+=Lift.Value;
    }
    if(Lifted!=Basket.Contents) return Market::Result::NoStock;
    const auto Result=Ledger.SellBasket(Basket.Contents,Basket.AcceptedTotal);
    if(Result==Market::Result::Ok)
    {
        for(const auto& Lift:Basket.Lifted) PhysicalStock.Items[Lift.Key].Count-=Lift.Value;
        BeginExit(&Customer,true);
    }
    return Result;
}
void AMarketGameMode::UpdateCustomers(float DeltaSeconds)
{
    bool bChanged=false;
    for(int32 I=Customers.Num()-1;I>=0;--I)
    {
        auto* C=Customers[I].Get();
        if(!IsValid(C)) { Customers.RemoveAtSwap(I); bChanged=true; continue; }
        auto* Shopper=Cast<AStoreCustomerCharacter>(C);
        if(C->IsRouteStalled())
        {
            if(C->Stage==EMarketCustomerStage::Leaving)
            {
                if(Shopper) Shopper->NotifyLeftStore();
                C->Destroy();
                Customers.RemoveAtSwap(I);
            }
            else if(C->Stage==EMarketCustomerStage::QueueTransit || C->Stage==EMarketCustomerStage::QueueWaiting)
                CheckoutAbandoned(C,TEXT("Caisse pleine"));
            else BeginExit(C,false,TEXT("Produit introuvable"),-2);
            bChanged=true;
            continue;
        }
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
                        int32 Hidden=0;
                        for(int32 ItemIndex=0;ItemIndex<PhysicalStock.Items.Num();++ItemIndex)
                            if(PhysicalStock.Items[ItemIndex].AssignedProductID==int32(SKU))
                            {
                                const auto* F=DisplayAt(ItemIndex/Market::SlotsPerFixture);
                                if(!F || F->IsFurniturePacked() || F->IsBeingPositioned()) Hidden+=PhysicalStock.Items[ItemIndex].Count;
                            }
                        const int32 Units=FMath::Max(0,AvailableStock(SKU)-Hidden);
                        Availability[Market::Index(SKU)]=Units;
                        OnDisplay+=Units;
                    }
                    const int32 TargetCount=FMath::Min(OnDisplay,Shopper?Shopper->PlannedItems():1+int32(C->Id%3));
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
                    if(Basket.Count()>0)
                    {
                        Reservations.Add(C->Id,Basket);
                        C->PrepareBasketPickup(Basket.List);
                        C->Stage=EMarketCustomerStage::Picking;
                    }
                    else BeginExit(C,false,bPriceRejected?TEXT("Produit trop cher"):TEXT("Rayons vides"),-2);
                    if(bPriceRejected) Status=TEXT("Trop cher : un client a refus\u00E9 un produit.");
                    bChanged=true;
                }
                break;
            case EMarketCustomerStage::Picking:
            {
                auto* Basket=Reservations.Find(C->Id);
                if(!Basket) { BeginExit(C,false,TEXT("Produit introuvable"),-2); bChanged=true; break; }
                if(C->PickedItems()>=Basket->Count())
                {
                    C->Stage=EMarketCustomerStage::QueueTransit;
                    if(Shopper) Shopper->StartQueueWait();
                    else C->WaitRemaining=FMath::Clamp(Tuning->CustomerPatienceSeconds,10.f,180.f);
                    auto* Till=ShortestQueue(Shopper);
                    if(!Till || !CheckoutLanes.FindOrAdd(Till).Queue.Reserve(C->Id,Ledger.Get().Shelf))
                    {
                        CheckoutAbandoned(C,TEXT("Caisse pleine"));
                        bChanged=true;
                        break;
                    }
                    Basket->Till=Till;
                    C->SetPath({QueuePointFor(C->Id)});
                    break;
                }
                const auto SKU=Basket->List[C->PickedItems()];
                const auto Storage=Market::Definition(SKU).StorageType;
                const bool bCold=Storage!=Market::Storage::Shelf;
                if(!Basket->bTransferring)
                {
                    if(!Ledger.AcceptsMarketPrice(SKU))
                    {
                        Status=TEXT("Trop cher : un client a reposé son panier.");
                        BeginExit(C,false,TEXT("Produit trop cher"),-2); bChanged=true; break;
                    }
                    if(!C->ReachedDestination()) break;
                    bool bWaiting=false;
                    const int32 Index=FindPickingSlot(SKU,C->Id,bWaiting);
                    if(Index==INDEX_NONE)
                    {
                        if(!bWaiting){BeginExit(C,false,TEXT("Produit introuvable"),-2); bChanged=true;}
                        break;
                    }
                    auto* Rack=DisplayAt(Index/Market::SlotsPerFixture);
                    if(Basket->ColdLease.IsValid() && Basket->ColdLease.Get()!=Rack)
                    {
                        Basket->ColdLease->SetCustomerColdAccess(false);
                        Basket->ColdLease.Reset();
                    }
                    Basket->ActiveSlot=Index;
                    const FVector Source=Rack->SlotItemTarget(Index%Market::SlotsPerFixture,VisibleInSlot(Index)-1,SKU);
                    FVector Stand=Rack->SlotApproach(Index%Market::SlotsPerFixture,VisibleInSlot(Index)-1,SKU);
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
                        BeginExit(C,false,TEXT("Produit introuvable"),-2); bChanged=true; break;
                    }
                    if(Shopper) Shopper->AIState=ECustomerAIState::PickingProduct;
                    Basket->bTransferring=true;
                }
                bool bLifted=false;
                const bool bFinished=C->AdvanceShelfPickup(DeltaSeconds,bLifted);
                if(bLifted)
                {
                    if(!Ledger.AcceptsMarketPrice(SKU))
                    {
                        Status=TEXT("Trop cher : un client a reposé son panier.");
                        BeginExit(C,false,TEXT("Produit trop cher"),-2); bChanged=true; break;
                    }
                    FCheckoutProductData Product;
                    if(!FCheckoutProductData::TryCaptureCatalog(SKU,Ledger.Price(SKU),Product))
                    {
                        BeginExit(C,false,TEXT("Produit introuvable"),-2); bChanged=true; break;
                    }
                    Basket->Lines.Add({SKU,Product.FrozenPriceCents,false});
                    Basket->AcceptedTotal+=Product.FrozenPriceCents;
                    if(Shopper) Shopper->BasketItems.Add(Product);
                    ++Basket->Lifted.FindOrAdd(Basket->ActiveSlot);
                    bChanged=true;
                    UE_LOG(LogTemp,Verbose,TEXT("MARKET_PICKUP lift customer=%llu sku=%d"),
                        static_cast<unsigned long long>(C->Id),int32(SKU));
                }
                if(bFinished)
                {
                    if(Shopper) Shopper->AIState=C->PickedItems()<Basket->Count()?ECustomerAIState::MovingToShelf:ECustomerAIState::MovingToCheckout;
                    Basket->bTransferring=false;
                    Basket->ActiveSlot=INDEX_NONE;
                    if(Basket->ColdLease.IsValid()) Basket->ColdLease->SetCustomerColdAccess(false);
                    Basket->ColdLease.Reset();
                }
                break;
            }
            case EMarketCustomerStage::QueueTransit:
            case EMarketCustomerStage::QueueWaiting:
            {
                auto* Till=TillFor(C->Id);
                const auto* Lane=CheckoutLanes.Find(Till);
                const int32 Slot=Lane?Lane->Queue.Index(C->Id):INDEX_NONE;
                if(Slot<0 || !Till) { BeginExit(C,false,TEXT("Caisse pleine"),-4); bChanged=true; break; }
                const auto* PC=GetWorld()->GetFirstPlayerController();
                const auto* Player=PC?Cast<AMarketCharacter>(PC->GetPawn()):nullptr;
                const bool bInService=Lane->Session.CustomerId==C->Id &&
                    (IsCashierAssigned(*Till) || (Player && Player->IsOperatingCheckout(Till)));
                if(Shopper && bInService) Shopper->SetCheckoutActive();
                if(Shopper && !bInService && Shopper->AIState==ECustomerAIState::AtCheckoutActive)
                    Shopper->AIState=ECustomerAIState::WaitingInQueue;
                if(!bInService && !bSavePending)
                {
                    if(!Shopper) C->WaitRemaining-=DeltaSeconds;
                    const bool bTimedOut=Shopper ? !Shopper->AdvanceQueueWait(DeltaSeconds) : C->WaitRemaining<=0.f;
                    if(bTimedOut)
                    {
                        CheckoutAbandoned(C,TEXT("Attente trop longue"));
                        bChanged=true;
                        break;
                    }
                }
                const FVector Target=QueuePointFor(C->Id);
                if(FVector::DistSquared2D(C->GetActorLocation(),Target)>4.)
                {
                    if(!C->IsHeadingTo(Target)) C->SetPath({Target});
                    C->Stage=EMarketCustomerStage::QueueTransit;
                    if(Shopper && !bInService) Shopper->AIState=ECustomerAIState::MovingToCheckout;
                }
                else
                {
                    if(!C->ReachedDestination()) C->SetPath({});
                    C->Stage=EMarketCustomerStage::QueueWaiting;
                    if(Shopper) Shopper->SetWaitingAtTill();
                    C->Face(Till->GetActorTransform().TransformPosition({-35,-26,114}));
                }
                break;
            }
            case EMarketCustomerStage::Leaving:
                if(C->ReachedDestination())
                {
                    if(Shopper) Shopper->NotifyLeftStore();
                    C->Destroy(); Customers.RemoveAtSwap(I); bChanged=true;
                }
                break;
        }
    }
    for(auto It=Reservations.CreateIterator();It;++It)
    {
        if(FindCustomer(It.Key())) continue;
        if(It.Value().ColdLease.IsValid()) It.Value().ColdLease->SetCustomerColdAccess(false);
        if(auto* Lane=CheckoutLanes.Find(It.Value().Till.Get()))
        {
            Lane->Queue.Remove(It.Key());
            if(Lane->Session.CustomerId==It.Key()) Lane->Session={};
        }
        It.RemoveCurrent();
        bChanged=true;
    }
    UpdateCheckouts(DeltaSeconds);
    if(bChanged) Refresh();
}
void AMarketGameMode::PlayCue(const TCHAR* Name,float Volume) const
{
    const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Generated/Audio/%s.%s"),Name,Name);
    if(auto* Sound=LoadObject<USoundBase>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet))
    {
        if(Sound->IsOneShot()) UGameplayStatics::PlaySound2D(this,Sound,Volume);
        else UGameplayStatics::SpawnSound2D(this,Sound,Volume);
    }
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

int32 AMarketGameMode::StoreClockMinutes() const
{
    return int32(GetWorld()->GetTimeSeconds())+8*60;
}

FText AMarketGameMode::TerminalClock() const
{
    const int32 T=StoreClockMinutes();
    return FText::FromString(FString::Printf(TEXT("JOUR %d  /  %02d:%02d"),1+T/1440,(T/60)%24,T%60));
}

bool AMarketGameMode::SubmitTerminalOrder(const Market::BasketContents& Items)
{
    return SubmitTerminalOrder(Items,Market::FurnitureContents{});
}
bool AMarketGameMode::SubmitTerminalOrder(const Market::BasketContents& Items,const Market::FurnitureContents& Furniture)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !Delivery) return false;
    const auto Before=Ledger;
    const auto Result=Ledger.OrderBatch(Items,Furniture,DeliveryFeePerCarton());
    if(Result!=Market::Result::Ok) { Status=ErrorText(Result); return false; }
    if(!SaveSession()) { Ledger=Before; Status=TEXT("Commande annul\u00E9e : sauvegarde impossible."); return false; }
    Status=TEXT("Commande livr\u00E9e. La palette est devant le magasin.");
    Refresh(); PlayCue(TEXT("S_Caisse01"),.42f);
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
FString AMarketGameMode::StationHint(EMarketStation Station,const AMarketFixture* At) const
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
            if(!At) At=Checkout;
            if(At && IsCashierAssigned(*At)) return TEXT("Poste tenu par un caissier");
            const auto* Session=At?CheckoutSession(*At):nullptr;
            const auto* Basket=Session?Reservations.Find(Session->CustomerId):nullptr;
            if(!Basket) return TEXT("E  Prendre la caisse");
            FString Hint=FString::Printf(TEXT("E  Prendre la caisse · %d article(s) · %s"),Basket->Count(),*Money(Basket->AcceptedTotal));
            if(const auto* Shopper=Cast<AStoreCustomerCharacter>(FindCustomer(Session->CustomerId)))
                Hint+=FString::Printf(TEXT(" · Patience %d s"),FMath::CeilToInt(FMath::Max(0.f,Shopper->MaxQueuePatienceSeconds-Shopper->CurrentQueueWaitSeconds)));
            return Hint;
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
        case EMarketStation::Checkout: if(Checkout) UseCheckout(*Checkout); return;
        case EMarketStation::Upgrade: Status=StationHint(Station); return;
    }
    if(R!=Result::Ok) { Status=ErrorText(R); return; }
    PlayCue(Station==EMarketStation::Delivery||Station==EMarketStation::Shelf?TEXT("S_Carton"):TEXT("S_Validation"),.42f);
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
#if WITH_DEV_AUTOMATION_TESTS
    if(!AutomationSavePath.IsEmpty()) return AutomationSavePath;
#endif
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
    O->SetNumberField(TEXT("schema"),16);
    O->SetNumberField(TEXT("checkoutReceipts"),S.CheckoutReceipts);
    O->SetNumberField(TEXT("reputation"),S.Reputation);
    TArray<TSharedPtr<FJsonValue>> CashierPosts;
    for(int32 Post:PhysicalStock.CashierPosts) CashierPosts.Add(MakeShared<FJsonValueNumber>(Post));
    O->SetArrayField(TEXT("cashierPosts"),CashierPosts);
    auto WriteCounts=[&](const TCHAR* Key,const Market::FurnitureContents& Counts)
    {
        TArray<TSharedPtr<FJsonValue>> Values;
        for(auto Count:Counts) Values.Add(MakeShared<FJsonValueNumber>(double(Count)));
        O->SetArrayField(Key,Values);
    };
    WriteCounts(TEXT("furnitureOrders"),S.FurnitureOrders);
    WriteCounts(TEXT("furnitureSold"),S.FurnitureSold);
    WriteCounts(TEXT("nativeFurnitureSold"),S.NativeFurnitureSold);
    TArray<TSharedPtr<FJsonValue>> FurnitureQueue;
    for(std::size_t I=0;I<S.FurnitureQueueCount;++I) FurnitureQueue.Add(MakeShared<FJsonValueNumber>(int32(S.FurnitureQueue[I])));
    O->SetArrayField(TEXT("furnitureDeliveryQueue"),FurnitureQueue);
    MarketReserveSave::Write(*O,S);
    TArray<TSharedPtr<FJsonValue>> Furniture, ServiceFurniture;
    for(int32 I=0;I<int32(Market::FurnitureCatalog.size());++I)
    {
        const auto& Pose=PhysicalStock.Furniture[I];
        auto& NativeRows=I<Market::StorageCount?Furniture:ServiceFurniture;
        if(!Pose.IsSet()) { NativeRows.Add(MakeShared<FJsonValueNull>()); continue; }
        NativeRows.Add(MakeShared<FJsonValueObject>(WriteFurniturePose(*Pose)));
    }
    O->SetArrayField(TEXT("displayFurniture"),Furniture);
    O->SetArrayField(TEXT("serviceFurniture"),ServiceFurniture);
    TArray<TSharedPtr<FJsonValue>> Purchased;
    for(int32 I=0;I<PhysicalStock.Purchased.Num();++I)
    {
        const auto& Record=PhysicalStock.Purchased[I];
        auto Row=WriteFurniturePose(Record.Pose);
        Row->SetNumberField(TEXT("type"),int32(Record.Type));
        TArray<TSharedPtr<FJsonValue>> Slots;
        if(int32(Record.Type)<Market::StorageCount)
            for(int32 J=0;J<Market::SlotsPerFixture;++J)
            {
                const auto& Slot=PhysicalStock.Items[(Market::StorageCount+I)*Market::SlotsPerFixture+J];
                Slots.Add(WriteShelfCell(Slot));
            }
        Row->SetArrayField(TEXT("slots"),Slots);
        Purchased.Add(MakeShared<FJsonValueObject>(Row));
    }
    O->SetArrayField(TEXT("purchasedFurniture"),Purchased);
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
    for(int32 I=0;I<Market::StorageCount*Market::SlotsPerFixture;++I)
    {
        const auto& Slot=PhysicalStock.Items[I];
        auto& Cells=I<int32(Market::Storage::Freezer)*Market::SlotsPerFixture?Position:FrozenPosition;
        Cells.Add(WriteShelfCell(Slot));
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
    for(auto& Reservation:Reservations)
        if(Reservation.Value.ColdLease.IsValid()) Reservation.Value.ColdLease->SetCustomerColdAccess(false);
    for(auto& Lane:CheckoutLanes)
        if(auto* Cashier=Lane.Value.Cashier.Get()) Cashier->Destroy();
    for(auto& Customer:Customers) if(IsValid(Customer.Get())) Customer->Destroy();
    Customers.Reset();
    Reservations.Reset();
    CheckoutLanes.Reset();
    bCustomerReady=false;
    return RestoreFurnishings();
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
    if (!Read(TEXT("schema"),Schema) || (Schema<1 || Schema>16) || !Read(TEXT("cash"),S.Cash) || !Read(TEXT("orders"),S.Orders) ||
        !Read(TEXT("pending"),S.Pending) || !Read(TEXT("carried"),S.Carried) || !Read(TEXT("shelf"),S.Shelf) ||
        !Read(TEXT("sold"),S.Sold) || !O->TryGetBoolField(TEXT("upgraded"),S.Upgraded)) return false;
    if(Schema>=14)
    {
        const TArray<TSharedPtr<FJsonValue>>* Queued=nullptr;
        if(!O->TryGetArrayField(TEXT("furnitureDeliveryQueue"),Queued) || !Queued || Queued->Num()>int32(Market::DeliveryLimit)) return false;
        const int32 TypeCount=Schema==14?3:int32(Market::FurnitureCatalog.size());
        auto Integer=[](const TSharedPtr<FJsonValue>& Value,int32 Upper,int32& Out)
        {
            if(!Value || Value->Type!=EJson::Number) return false;
            const double Number=Value->AsNumber();
            if(!FMath::IsFinite(Number) || Number<0 || Number>Upper || FMath::FloorToDouble(Number)!=Number) return false;
            Out=int32(Number);
            return true;
        };
        auto ReadCounts=[&](const TCHAR* Key,int32 Maximum,Market::FurnitureContents& Counts)
        {
            const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
            if(!O->TryGetArrayField(Key,Values) || !Values || Values->Num()!=TypeCount) return false;
            for(int32 I=0;I<TypeCount;++I)
            {
                int32 Count;
                if(!Integer((*Values)[I],Maximum,Count)) return false;
                Counts[I]=Count;
            }
            return true;
        };
        if(!ReadCounts(TEXT("furnitureOrders"),int32(Market::Limit),S.FurnitureOrders) ||
            (Schema>=15 && (!ReadCounts(TEXT("furnitureSold"),int32(Market::Limit),S.FurnitureSold) ||
                            !ReadCounts(TEXT("nativeFurnitureSold"),1,S.NativeFurnitureSold)))) return false;
        for(const auto& Box:*Queued)
        {
            int32 Kind;
            if(!Integer(Box,TypeCount-1,Kind)) return false;
            S.FurnitureQueue[S.FurnitureQueueCount++]=static_cast<Market::Furniture>(Kind);
        }
    }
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
        if(Schema>=14)
        {
            const TArray<TSharedPtr<FJsonValue>>* Records=nullptr;
            Market::FurnitureContents Expected{};
            Market::Amount Received=0;
            for(auto Type:Market::FurnitureCatalog)
            {
                const Market::Amount N=Market::ReceivedFurniture(S,Type);
                if(N<0) return false;
                Received+=N;
                Expected[int32(Type)]=N;
            }
            if(!O->TryGetArrayField(TEXT("purchasedFurniture"),Records))
            {
                if(Received || Schema>=15) return false;
            }
            else
            {
                if(!Records || Received!=Records->Num() || Received>MAX_int32/Market::SlotsPerFixture-Market::StorageCount) return false;
                for(const auto& Value:*Records)
                {
                    const TSharedPtr<FJsonObject>* Row=nullptr;
                    const TArray<TSharedPtr<FJsonValue>>* Slots=nullptr;
                    FMarketFurniturePose Pose;
                    double Type=-1.;
                    if(!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid() ||
                       !(*Row)->TryGetNumberField(TEXT("type"),Type) || !FMath::IsFinite(Type) || Type<0 || Type>=Market::FurnitureCatalog.size() ||
                       Type!=FMath::FloorToDouble(Type) || Expected[int32(Type)]--<=0 ||
                       !ReadFurniturePose(**Row,Pose) ||
                       !Market::FitsFurnitureZone(static_cast<Market::Furniture>(int32(Type)),Pose) ||
                       !(*Row)->TryGetArrayField(TEXT("slots"),Slots) || !Slots ||
                       Slots->Num()!=(Type<Market::StorageCount?Market::SlotsPerFixture:0)) return false;
                    Stock.Purchased.Add({static_cast<Market::Furniture>(int32(Type)),Pose});
                    Stock.Items.AddDefaulted(Market::SlotsPerFixture);
                    if(Slots->IsEmpty()) Cells.AddDefaulted(Market::SlotsPerFixture);
                    else Cells.Append(*Slots);
                }
            }
        }
        Market::BasketContents Counts={};
        for(int32 I=0;I<Cells.Num();++I)
        {
            const int32 Group=I/Market::SlotsPerFixture;
            const int32 Which=Group<Market::StorageCount?Group:int32(Stock.Purchased[Group-Market::StorageCount].Type);
            if(Which>=Market::StorageCount) continue;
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
            if((Group<Market::StorageCount && S.NativeFurnitureSold[Which]) ||
               (Group>=Market::StorageCount && Stock.Purchased[Group-Market::StorageCount].Pose.bPacked) ||
               int32(Market::Definition(Product).StorageType)!=Which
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
        TArray<TSharedPtr<FJsonValue>> NativeRows=*Rows;
        if(Schema>=15)
        {
            const TArray<TSharedPtr<FJsonValue>>* Services=nullptr;
            if(!O->TryGetArrayField(TEXT("serviceFurniture"),Services) || !Services ||
               Services->Num()!=int32(Market::FurnitureCatalog.size())-Market::StorageCount) return false;
            NativeRows.Append(*Services);
        }
        for(int32 I=0;I<NativeRows.Num();++I)
        {
            const auto& Value=NativeRows[I];
            if(!Value) return false;
            if(Value->IsNull()) continue;
            const TSharedPtr<FJsonObject>* Row=nullptr;
            FMarketFurniturePose Pose;
            if(!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !ReadFurniturePose(**Row,Pose) ||
               S.NativeFurnitureSold[I]) return false;
            Stock.Furniture[I]=Pose;
        }
    }
    if(Schema>=16)
    {
        const TArray<TSharedPtr<FJsonValue>>* Posts=nullptr;
        if(!Read(TEXT("checkoutReceipts"),S.CheckoutReceipts) || !Read(TEXT("reputation"),S.Reputation) ||
            !O->TryGetArrayField(TEXT("cashierPosts"),Posts) || !Posts || Posts->Num()>Stock.Purchased.Num()+1) return false;
        if(!Posts->IsEmpty() && (S.CheckoutReceipts<5 || S.Sold<12)) return false;
        for(const auto& Value:*Posts)
        {
            double Number;
            if(!Value || Value->Type!=EJson::Number || !Value->TryGetNumber(Number) || !FMath::IsFinite(Number) ||
                Number<0. || Number>Stock.Purchased.Num() || Number!=double(int32(Number))) return false;
            const int32 Post=int32(Number);
            if(Stock.CashierPosts.Contains(Post)) return false;
            if(Post==0)
            {
                constexpr int32 Native=int32(Market::Furniture::Checkout);
                if(S.NativeFurnitureSold[Native] || (Stock.Furniture[Native].IsSet() && Stock.Furniture[Native]->bPacked)) return false;
            }
            else if(Stock.Purchased[Post-1].Type!=Market::Furniture::Checkout || Stock.Purchased[Post-1].Pose.bPacked) return false;
            Stock.CashierPosts.Add(Post);
        }
    }
    if(!Target.Restore(S,Schema>=11)) return false;
    if(OutGround) *OutGround=MoveTemp(GroundTail);
    if(OutStock) *OutStock=Stock;
    if(OutLocation) *OutLocation=Ground;
    if(OutYaw) *OutYaw=static_cast<float>(GroundYaw);
    return true;
}
