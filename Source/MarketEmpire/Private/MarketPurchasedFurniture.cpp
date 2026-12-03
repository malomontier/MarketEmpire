#include "MarketGameMode.h"
#include "MarketCharacter.h"
#include "MarketCheckoutCounter.h"
#include "GameFramework/PlayerController.h"
#include "MarketFurnitureKind.h"
#include "MarketReserveRack.h"
#include "MarketCustomer.h"
#include "MarketReserveWorker.h"
#include "MarketNavigation.h"
#include "Engine/World.h"

void AMarketGameMode::SetNative(Market::Furniture Type,AMarketFixture* Fixture)
{
    switch(Type)
    {
        case Market::Furniture::Shelf: Shelf=Fixture; break;
        case Market::Furniture::Fridge: Chiller=Fixture; break;
        case Market::Furniture::Freezer: Freezer=Fixture; break;
        case Market::Furniture::Checkout: Checkout=Fixture; break;
        case Market::Furniture::ReserveRack: ReserveRack=Cast<AMarketReserveRack>(Fixture); break;
    }
}
AMarketFixture* AMarketGameMode::NativeAt(Market::Furniture Type) const
{
    if(Type==Market::Furniture::Checkout) return Checkout.Get();
    if(Type==Market::Furniture::ReserveRack) return ReserveRack.Get();
    return FixtureFor(static_cast<Market::Storage>(Type));
}
AMarketFixture* AMarketGameMode::DisplayAt(int32 Group) const
{
    if(Group<0) return nullptr;
    if(Group<Market::StorageCount) return FixtureFor(static_cast<Market::Storage>(Group));
    const int32 Index=Group-Market::StorageCount;
    if(!Installed.IsValidIndex(Index)) return nullptr;
    auto* Fixture=Installed[Index].Get();
    return Fixture && Fixture->StorageType().IsSet()?Fixture:nullptr;
}
int32 AMarketGameMode::DisplayIndex(const AMarketFixture& Fixture) const
{
    const auto Storage=Fixture.StorageType();
    if(!Storage.IsSet()) return INDEX_NONE;
    if(FixtureFor(*Storage)==&Fixture) return int32(*Storage);
    const int32 I=Installed.IndexOfByKey(&Fixture);
    return I==INDEX_NONE?INDEX_NONE:Market::StorageCount+I;
}
FVector AMarketFixture::SlotApproach(int32 Slot,int32 Item,Market::Product SKU) const
{
    const FTransform& Pose=GetActorTransform();
    const double Lane=Pose.InverseTransformPosition(SlotItemTarget(Slot,Item,SKU)).Y;
    return Pose.TransformPosition(FVector(-92.,Lane,0.));
}
int32 AMarketGameMode::FindPickingSlot(Market::Product SKU,uint64 CustomerId,bool& bWaiting) const
{
    bWaiting=false;
    auto* Customer=FindCustomer(CustomerId);
    TArray<FVector> Path;
    for(int32 Group=0;Group<PhysicalStock.Items.Num()/Market::SlotsPerFixture;++Group)
    {
        const auto* Fixture=DisplayAt(Group);
        if(!Fixture || Fixture->IsFurniturePacked() || Fixture->IsBeingPositioned() || !Fixture->Compatible(SKU)) continue;
        for(int32 Deck:{1,2,0,3}) for(int32 Lane=0;Lane<Market::Lanes;++Lane)
        {
            const int32 I=Group*Market::SlotsPerFixture+Deck*Market::Lanes+Lane;
            if(PhysicalStock.Items[I].AssignedProductID!=int32(SKU) || VisibleInSlot(I)<=0) continue;
            if(SlotPicking(I,CustomerId)) { bWaiting=true; continue; }
            const auto Stand=Fixture->SlotApproach(I%Market::SlotsPerFixture,VisibleInSlot(I)-1,SKU);
            if(Customer && FVector::DistSquared2D(Customer->GetActorLocation(),Stand)>4. &&
               !MarketNavigation::Route(*Customer,Stand,Path)) continue;
            return I;
        }
    }
    return INDEX_NONE;
}
int32 AMarketGameMode::GlobalReserveBay(const AMarketReserveRack& Rack,int32 LocalBay) const
{
    if(LocalBay<0 || LocalBay>=Market::ReserveBays || Rack.IsFurniturePacked() || Rack.IsBeingPositioned()) return INDEX_NONE;
    if(ReserveRack==&Rack) return LocalBay;
    int32 Start=Market::ReserveBays;
    for(const auto& F:Installed)
    {
        if(F==&Rack) return Start+LocalBay;
        if(Cast<AMarketReserveRack>(F.Get())) Start+=Market::ReserveBays;
    }
    return INDEX_NONE;
}
AMarketReserveRack* AMarketGameMode::RackForBay(int32 Bay) const
{
    if(Bay<0) return nullptr;
    if(Bay<Market::ReserveBays) return ReserveRack.Get();
    for(const auto& F:Installed) if(auto* Rack=Cast<AMarketReserveRack>(F.Get()))
    {
        Bay-=Market::ReserveBays;
        if(Bay<Market::ReserveBays) return Rack;
    }
    return nullptr;
}
AMarketFixture* AMarketGameMode::TillFor(uint64 Id) const
{
    const auto* Basket=Reservations.Find(Id);
    return Basket?Basket->Till.Get():nullptr;
}
FVector AMarketGameMode::QueuePointFor(uint64 Id) const
{
    const auto* Till=TillFor(Id);
    if(!Till) return FVector::ZeroVector;
    const auto* Lane=CheckoutLanes.Find(Till);
    const int32 Slot=Lane?Lane->Queue.Index(Id):0;
    if(const auto* Register=Till->CheckoutCounter()) return Register->QueuePoint(Slot);
    return Till->GetActorTransform().TransformPosition(FVector(-72.,-45.-FMath::Max(0,Slot)*90.,0.));
}
void AMarketGameMode::UseCheckout(const AMarketFixture& Fixture)
{
    if(!bTransactionsAllowed || IsFurnitureParcel(Fixture) || Fixture.IsFurniturePacked() || Fixture.IsBeingPositioned()) return;
    if(IsCashierAssigned(Fixture)) { Status=TEXT("Un caissier tient déjà ce poste."); return; }
    if(auto* PC=GetWorld()->GetFirstPlayerController())
        if(auto* Player=Cast<AMarketCharacter>(PC->GetPawn())) Player->OpenCheckout(Fixture);
}
AMarketFixture* AMarketGameMode::SpawnFurniture(Market::Furniture Type,const FVector& Location)
{
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const auto Class=Type==Market::Furniture::ReserveRack?AMarketReserveRack::StaticClass():AMarketFixture::StaticClass();
    auto* Actor=GetWorld()->SpawnActor<AMarketFixture>(Class,Location,FRotator::ZeroRotator,Params);
    if(Actor) Actor->ConfigureStation(int32(MarketFurnitureKind::Station(Type)));
    return Actor;
}
bool AMarketGameMode::RestoreFurnishings()
{
    for(auto& Actor:Installed) if(Actor) Actor->Destroy();
    for(auto& Actor:FurnitureParcels) if(Actor) Actor->Destroy();
    Installed.Reset();
    FurnitureParcels.Reset();
    for(auto Kind:Market::FurnitureCatalog)
    {
        const int32 I=int32(Kind);
        auto* Fixture=NativeAt(Kind);
        if(!Fixture && !Ledger.Get().NativeFurnitureSold[I] && NativeFurniture[I].IsSet())
        {
            Fixture=SpawnFurniture(Kind,NativeFurniture[I]->Location);
            if(!Fixture) return false;
            SetNative(Kind,Fixture);
        }
        if(!Fixture) continue;
        if(Ledger.Get().NativeFurnitureSold[I])
        {
            Fixture->Destroy();
            SetNative(Kind,nullptr);
            continue;
        }
        const auto& Pose=PhysicalStock.Furniture[I].IsSet()?PhysicalStock.Furniture[I]:NativeFurniture[I];
        if(Pose.IsSet()) Fixture->RestoreFurniturePose(*Pose);
    }
    if(!IsStore()) return true;
    for(const auto& Record:PhysicalStock.Purchased)
    {
        auto* Fixture=SpawnFurniture(Record.Type,Record.Pose.Location);
        if(!Fixture) return false;
        Fixture->RestoreFurniturePose(Record.Pose);
        Installed.Add(Fixture);
    }
    RefreshFurnitureParcels();
    return FurnitureParcels.Num()==int32(Ledger.PendingFurniture());
}
FVector AMarketGameMode::FurnitureDockPoint(int32 I) const
{
    const double Side=(I/4)%2?-1.:1.;
    return FVector(-1000.-95.*(I%2),Side*(190.+124.*((I/2)%2)),DockHeight[I%8]+66.*(I/8));
}
void AMarketGameMode::MeasureFurnitureDock()
{
    for(int32 I=0;I<UE_ARRAY_COUNT(DockHeight);++I)
    {
        const FVector XY=FurnitureDockPoint(I);
        FHitResult Floor;
        if(GetWorld()->LineTraceSingleByChannel(Floor,XY+FVector(0,0,24),XY-FVector(0,0,15),ECC_Visibility) &&
           Floor.bBlockingHit && Floor.ImpactNormal.Z>.9 && !Cast<AMarketFixture>(Floor.GetActor()))
            DockHeight[I]=Floor.ImpactPoint.Z;
    }
}
void AMarketGameMode::RefreshFurnitureParcels()
{
    if(!IsStore()) return;
    const auto& State=Ledger.Get();
    for(int32 I=0;I<int32(State.FurnitureQueueCount);++I)
    {
        const FVector At=FurnitureDockPoint(I);
        if(FurnitureParcels.IsValidIndex(I))
        {
            auto* Parcel=FurnitureParcels[I].Get();
            if(Parcel && !Parcel->IsBeingPositioned() && !Parcel->GetActorLocation().Equals(At,0.01))
                Parcel->SetActorLocation(At);
            continue;
        }
        auto* Parcel=SpawnFurniture(State.FurnitureQueue[I],At);
        if(!Parcel) break;
        Parcel->SetFurniturePacked(true);
        FurnitureParcels.Add(Parcel);
    }
}
bool AMarketGameMode::IsDeliveryFurniture(const AMarketFixture& Fixture) const
{
    return FurnitureParcels.Contains(&Fixture);
}
bool AMarketGameMode::IsFurnitureParcel(const AMarketFixture& Fixture) const
{
    return Fixture.IsFurniturePacked() && (IsDeliveryFurniture(Fixture) || DisplayIndex(Fixture)!=INDEX_NONE ||
        Installed.Contains(&Fixture) || &Fixture==Checkout || &Fixture==ReserveRack);
}
bool AMarketGameMode::CanHandleFurniture(const AMarketFixture& Fixture)
{
    const auto Kind=MarketFurnitureKind::For(Fixture.Station());
    if(!IsStore() || !bTransactionsAllowed || bSavePending || Ledger.HasCartonInHands() || !Kind.IsSet()) return false;
    if(IsDeliveryFurniture(Fixture)) return true;
    if(NativeAt(*Kind)!=&Fixture && !Installed.Contains(&Fixture)) return false;
    bool bBusy=EmployeeUsingFurniture(Fixture);
    const int32 Group=DisplayIndex(Fixture);
    if(Group!=INDEX_NONE) for(const auto& Pair:Reservations)
    {
        const auto& Basket=Pair.Value;
        if(Basket.ColdLease.Get()==&Fixture || (Basket.ActiveSlot>=0 && Basket.ActiveSlot/Market::SlotsPerFixture==Group)) bBusy=true;
    }
    if(Fixture.Station()==EMarketStation::Checkout && CheckoutBusy(Fixture)) bBusy=true;
    if(bBusy) Status=TEXT("Ce meuble est utilisé. Attendez la fin du passage.");
    return !bBusy;
}
bool AMarketGameMode::ToggleFurniturePacking(AMarketFixture& Fixture)
{
    if(!CanHandleFurniture(Fixture) || Fixture.IsFurniturePacked()) return false;
    bool Empty=true;
    const int32 Group=DisplayIndex(Fixture);
    if(Group!=INDEX_NONE) for(int32 I=0;I<Market::SlotsPerFixture;++I)
        if(PhysicalStock.Items[Group*Market::SlotsPerFixture+I].Assigned()) Empty=false;
    if(auto* Rack=Cast<AMarketReserveRack>(&Fixture))
        for(int32 I=0;I<Market::ReserveBays;++I)
        {
            const int32 Bay=GlobalReserveBay(*Rack,I);
            if(Bay<0 || Ledger.Get().Reserve.Bays[Bay].Size || Ledger.Get().Reserve.EmployeeBay==Bay) Empty=false;
        }
    if(!Empty) { Status=TEXT("Videz le meuble et retirez ses étiquettes avant de le ranger."); return false; }
    if(!Fixture.SetFurniturePacked(true)) return false;
    Status=TEXT("Meuble remis en carton.");
    return CommitFurniturePose(Fixture);
}
bool AMarketGameMode::PlaceFurniture(AMarketFixture& Fixture,const FHitResult& Floor,double Yaw,bool bSnap)
{
    if(!CanHandleFurniture(Fixture) || !Fixture.TryPlaceFurniture(Floor,Yaw,bSnap)) return false;
    Status=TEXT("Meuble installé.");
    return CommitFurniturePose(Fixture);
}
bool AMarketGameMode::DropFurnitureParcel(AMarketFixture& Fixture,const FHitResult& Floor,double Yaw)
{
    if(!CanHandleFurniture(Fixture) || !IsFurnitureParcel(Fixture) || !Fixture.TryDropFurnitureCarton(Floor,Yaw)) return false;
    Status=TEXT("Carton de mobilier posé.");
    return CommitFurniturePose(Fixture);
}
bool AMarketGameMode::CommitFurniturePose(AMarketFixture& Fixture)
{
    const Market::Furniture Kind=MarketFurnitureKind::For(Fixture.Station()).GetValue();
    const int32 Parcel=FurnitureParcels.IndexOfByKey(&Fixture);
    if(Parcel!=INDEX_NONE)
    {
        Market::Furniture Received;
        if(Ledger.Get().FurnitureQueue[Parcel]!=Kind) return false;
        if(!Ledger.ReceiveFurniture(Received,Parcel)) return false;
        FurnitureParcels.RemoveAt(Parcel);
        Installed.Add(&Fixture);
        PhysicalStock.Purchased.Add({Kind,Fixture.FurniturePose()});
        PhysicalStock.Items.AddDefaulted(Market::SlotsPerFixture);
    }
    else if(NativeAt(Kind)==&Fixture) PhysicalStock.Furniture[int32(Kind)]=Fixture.FurniturePose();
    else
    {
        const int32 I=Installed.IndexOfByKey(&Fixture);
        if(I==INDEX_NONE) return false;
        PhysicalStock.Purchased[I].Pose=Fixture.FurniturePose();
    }
    MarketNavigation::LayoutChanged(Fixture);
    PlayCue(TEXT("S_Carton"),.42f);
    SavePlayerAction();
    return true;
}
void AMarketGameMode::RemovePurchased(int32 I)
{
    const int32 First=(I+Market::StorageCount)*Market::SlotsPerFixture;
    for(auto& Pair:Reservations)
    {
        auto& Basket=Pair.Value;
        if(Basket.ActiveSlot>=First+Market::SlotsPerFixture) Basket.ActiveSlot-=Market::SlotsPerFixture;
        TMap<int32,int32> Remaining;
        for(const auto& Lift:Basket.Lifted)
            if(Lift.Key<First || Lift.Key>=First+Market::SlotsPerFixture)
                Remaining.Add(Lift.Key<First?Lift.Key:Lift.Key-Market::SlotsPerFixture,Lift.Value);
        Basket.Lifted=MoveTemp(Remaining);
    }
    PhysicalStock.Items.RemoveAt(First,Market::SlotsPerFixture);
    PhysicalStock.Purchased.RemoveAt(I);
    TSet<int32> Posts;
    for(int32 Post:PhysicalStock.CashierPosts)
        if(Post!=I+1) Posts.Add(Post>I+1?Post-1:Post);
    PhysicalStock.CashierPosts=MoveTemp(Posts);
    Installed.RemoveAt(I);
}
bool AMarketGameMode::SellFurniture(AMarketFixture& Fixture)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || !IsFurnitureParcel(Fixture)) return false;
    const auto Kind=MarketFurnitureKind::For(Fixture.Station()).GetValue();
    const int32 Parcel=FurnitureParcels.IndexOfByKey(&Fixture);
    if(Parcel!=INDEX_NONE)
    {
        if(!Ledger.SellQueuedFurniture(Parcel)) return false;
        FurnitureParcels.RemoveAt(Parcel);
    }
    else if(NativeAt(Kind)==&Fixture)
    {
        // Old saves may contain a packed display with its original goods or labels.
        if(const int32 Group=DisplayIndex(Fixture);Group>=0)
            for(int32 I=0;I<Market::SlotsPerFixture;++I)
                if(PhysicalStock.Items[Group*Market::SlotsPerFixture+I].Assigned())
                {
                    Status=TEXT("Déballez et videz le meuble avant de le revendre.");
                    return false;
                }
        if(!Ledger.SellNativeFurniture(Kind)) return false;
        PhysicalStock.Furniture[int32(Kind)].Reset();
        SetNative(Kind,nullptr);
    }
    else
    {
        const int32 I=Installed.IndexOfByKey(&Fixture);
        int32 RackOrdinal=0;
        for(int32 J=0;J<I;++J) if(PhysicalStock.Purchased[J].Type==Market::Furniture::ReserveRack) ++RackOrdinal;
        if(I==INDEX_NONE || !Ledger.SellReceivedFurniture(Kind,RackOrdinal)) return false;
        if(Kind==Market::Furniture::ReserveRack && Employee) Employee->RackSold((RackOrdinal+1)*Market::ReserveBays);
        RemovePurchased(I);
    }
    MarketNavigation::LayoutChanged(Fixture);
    Fixture.Destroy();
    const auto Amount=Market::FurnitureResale(Kind);
    Status=FString::Printf(TEXT("Mobilier revendu pour %lld,%02lld €."),static_cast<long long>(Amount/100),static_cast<long long>(Amount%100));
    PlayCue(TEXT("S_Caisse01"),.48f);
    SavePlayerAction();
    return true;
}
