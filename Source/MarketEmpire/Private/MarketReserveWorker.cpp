#include "MarketReserveWorker.h"
#include "MarketCartonVisuals.h"
#include "MarketCartonDeposit.h"
#include "MarketDoor.h"
#include "MarketGameMode.h"
#include "MarketReserveRack.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AMarketReserveWorker::AMarketReserveWorker()
{
    Carton=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CartonEmploye"));
    Carton->SetupAttachment(GetRootComponent());
    Carton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Article=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArticleEmploye"));
    Article->SetupAttachment(GetRootComponent());
    Article->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Article->SetVisibility(false);
}
void AMarketReserveWorker::Setup()
{
    Initialize(0,177.f,1);
    HideShoppingBasket();
    auto* Model=MarketCartonVisuals::ClosedAsset();
    Carton->SetStaticMesh(Model?Model:MarketVisuals::Shape(TEXT("Cube")));
    if(!Model) MarketVisuals::Paint(Carton,TEXT("Kraft"));
    Carton->SetVisibility(false);
    for(TActorIterator<AMarketDoor> Door(GetWorld());Door;++Door) AutomaticDoors.Add(*Door);
}
bool AMarketReserveWorker::ClearWalk(const FVector& A,const FVector& B,bool bPlanning) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ReserveWalk),false,this);
    Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
    if(bPlanning) for(const auto& Door:AutomaticDoors) if(Door.IsValid()) Query.AddIgnoredActor(Door.Get());
    const FVector Lift(0,0,85);
    return !GetWorld()->SweepTestByChannel(A+Lift,B+Lift,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(24,73),Query);
}
void AMarketReserveWorker::Tick(float DeltaSeconds)
{
    if(!ReachedDestination())
    {
        const FVector Here=GetActorLocation();
        const FVector Step=(NextWalkPoint()-Here).GetClampedToMaxSize(FMath::Max(8.f,DeltaSeconds*300.f));
        if(!ClearWalk(Here,Here+Step,false)) SetPath({});
    }
    Super::Tick(DeltaSeconds);
}
bool AMarketReserveWorker::WalkTo(const FVector& Goal)
{
    const FVector Here=GetActorLocation();
    if(FVector::DistSquared2D(Here,Goal)<4.) return true;
    if(!ReachedDestination() && WalkGoal.Equals(Goal,1.)) return false;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now<NextRouteAttempt) return false;
    NextRouteAttempt=Now+.25;
    WalkGoal=Goal;
    if(ClearWalk(Here,Goal,true))
    {
        SetPath({Goal});
        return false;
    }

    // The store has no baked navigation mesh. Expand walkable segments around its actual collision.
    constexpr double Step=50.;
    auto Position=[&](FIntPoint Cell){return Here+FVector(Cell.X*Step,Cell.Y*Step,0);};
    TArray<FIntPoint> Frontier{FIntPoint::ZeroValue};
    TMap<FIntPoint,FIntPoint> Parent;
    Parent.Add(FIntPoint::ZeroValue,FIntPoint::ZeroValue);
    const FIntPoint Neighbors[]={{1,0},{-1,0},{0,1},{0,-1}};
    for(int I=0;I<Frontier.Num();++I)
    {
        const FIntPoint From=Frontier[I];
        const FVector At=Position(From);
        if(I && ClearWalk(At,Goal,true))
        {
            TArray<FVector> PathPoints{Goal};
            for(FIntPoint Cell=From;Cell!=FIntPoint::ZeroValue;Cell=Parent.FindChecked(Cell))
                PathPoints.Insert(Position(Cell),0);
            SetPath(PathPoints);
            return false;
        }
        for(const FIntPoint Direction:Neighbors)
        {
            const FIntPoint To=From+Direction;
            const FVector Next=Position(To);
            if(Parent.Contains(To) || Next.X < -1170. || Next.X>670. || FMath::Abs(Next.Y)>470. ||
                !ClearWalk(At,Next,true)) continue;
            Parent.Add(To,From);
            Frontier.Add(To);
        }
    }
    SetPath({});
    NextRouteAttempt=Now+1.;
    return false;
}
bool AMarketReserveWorker::TossAtBin(AMarketGameMode& Mode,float DeltaSeconds)
{
    auto* Deposit=Mode.RecyclingBin?Mode.RecyclingBin->FindComponentByClass<UMarketCartonDeposit>():nullptr;
    if(!Deposit) return false;
    if(DiscardElapsed<0.f)
    {
        Face(Deposit->GetComponentLocation());
        DiscardStart=Carton->GetComponentLocation();
        DiscardOffset=Deposit->GetComponentLocation()-Carton->Bounds.Origin;
        DiscardElapsed=0.f;
    }
    DiscardElapsed+=DeltaSeconds;
    const float T=FMath::Clamp(DiscardElapsed/.48f,0.f,1.f);
    Carton->SetWorldLocation(DiscardStart+DiscardOffset*T+FVector(0,0,65.f*4.f*T*(1.f-T)));
    if(T<1.f) return false;
    DiscardElapsed=-1.f;
    return true;
}
void AMarketReserveWorker::ShowCarton(Market::BoxCategory Category)
{
    const float Height=FMath::Min(43.f,80.f/Market::RackCapacity(Category)-1.f);
    Carton->SetRelativeTransform(MarketVisuals::Fit(Carton->GetStaticMesh(),{33,0,98},Height));
    Carton->SetVisibility(true);
}
void AMarketReserveWorker::StartTransfer(Market::Product SKU,int32 Item,const FVector& Target)
{
    const auto Data=Market::Definition(SKU);
    auto* Mesh=MarketCartonVisuals::Asset(Data.Mesh);
    Article->SetStaticMesh(Mesh);
    const FVector Origin=Carton->Bounds.Origin+FVector(0,0,Carton->Bounds.BoxExtent.Z);
    TransferEnd=MarketVisuals::Fit(Mesh,Target,float(Data.DisplayHeight),Destination->StockPlacementRotation());
    TransferStart=MarketVisuals::Fit(Mesh,Origin,float(Data.DisplayHeight),GetActorRotation());
    Article->SetWorldTransform(TransferStart);
    Article->SetVisibility(Mesh!=nullptr);
    TransferElapsed=0.f;
    TransferIndex=Item;
    TransferProduct=SKU;
}
void AMarketReserveWorker::AdvanceTransfer(AMarketGameMode& Mode,float DeltaSeconds)
{
    TransferElapsed+=DeltaSeconds;
    const float T=FMath::Clamp(TransferElapsed/.15f,0.f,1.f);
    FTransform Pose;
    Pose.Blend(TransferStart,TransferEnd,T*T*(3.f-2.f*T));
    Pose.AddToTranslation(FVector(0,0,10.f*4.f*T*(1.f-T)));
    Article->SetWorldTransform(Pose);
    if(T<1.f) return;
    Article->SetVisibility(false);
    TransferElapsed=-1.f;
    if(!Destination || !Destination->HasColdAccess()) return;
    const int Index=Mode.SlotIndex(*Destination,TargetSlot);
    if(Index==INDEX_NONE || Mode.SlotPicking(Index) || Mode.VisibleInSlot(Index)!=TransferIndex) return;
    auto Next=Mode.PhysicalStock.Items[Index];
    if(Next.AssignedProductID==int(TransferProduct) && Next.Place(TransferProduct,AMarketFixture::SlotCapacity(TransferProduct)) &&
        Mode.Ledger.EmployeePlaceUnit(TransferProduct))
    {
        Mode.PhysicalStock.Items[Index]=Next;
        Mode.PlayCue(TEXT("S_Carton"),.18f);
        Mode.SavePlayerAction();
    }
}
bool AMarketReserveWorker::UsesFixture(const AMarketFixture& Furniture) const
{
    return Destination==&Furniture;
}
void AMarketReserveWorker::ReleaseTarget()
{
    if(bColdLease && Destination) Destination->SetCustomerColdAccess(false);
    bColdLease=false;
    Destination=nullptr;
    TargetSlot=INDEX_NONE;
}
bool AMarketReserveWorker::FindTarget(AMarketGameMode& Mode,Market::Product SKU)
{
    ReleaseTarget();
    auto* Fixture=Mode.FixtureFor(Market::Definition(SKU).StorageType);
    if(!Fixture || Fixture->IsFurniturePacked() || !Fixture->Compatible(SKU)) return false;
    const auto Capacity=AMarketFixture::SlotCapacity(SKU);
    for(int Slot=0;Slot<Market::SlotsPerFixture;++Slot)
    {
        const int Index=Mode.SlotIndex(*Fixture,Slot);
        const auto& Cell=Mode.PhysicalStock.Items[Index];
        if(Cell.AssignedProductID==int(SKU) && Cell.Count<Capacity &&
            Market::NeedsRestocking(Mode.VisibleInSlot(Index),Capacity) && !Mode.SlotPicking(Index))
        {
            Destination=Fixture;
            TargetSlot=Slot;
            return true;
        }
    }
    return false;
}
void AMarketReserveWorker::UpdateWork(AMarketGameMode& Mode,float DeltaSeconds)
{
    if(TransferElapsed>=0.f)
    {
        AdvanceTransfer(Mode,DeltaSeconds);
        return;
    }
    if(Task==ETask::Recycling && DiscardElapsed>=0.f)
    {
        if(!TossAtBin(Mode,DeltaSeconds)) return;
        Mode.Ledger.EmployeeReleaseBox();
        Carton->SetVisibility(false);
        Mode.SavePlayerAction();
        Task=ETask::ComingInside;
    }
    Countdown-=DeltaSeconds;
    if(Countdown>0 || !Mode.ReserveRack) return;
    Countdown=.15f;
    const auto& Stock=Mode.Ledger.Get().Reserve;
    switch(Task)
    {
        case ETask::Waiting:
        {
            Countdown=.5f;
            if(Stock.EmployeeBay!=INDEX_NONE)
            {
                Bay=Stock.EmployeeBay;
                ShowCarton(Stock.Bays[Bay].Box);
                FindTarget(Mode,Stock.Bays[Bay].SKU);
                Task=ETask::Filling;
                break;
            }
            if(!Mode.RecyclingBin) break;
            for(int I=0;I<Market::ReserveBays;++I)
            {
                if(!Stock.Bays[I].Size || !FindTarget(Mode,Stock.Bays[I].SKU)) continue;
                Bay=I;
                Task=ETask::Collecting;
                break;
            }
            break;
        }
        case ETask::Collecting:
            if(!WalkTo(Mode.ReserveRack->Approach(Bay))) break;
            if(!Stock.Bays[Bay].Size || !FindTarget(Mode,Stock.Bays[Bay].SKU) || !Mode.Ledger.EmployeeTakeBox(Bay))
            {
                ReleaseTarget();
                Task=ETask::Waiting;
                break;
            }
            ShowCarton(Stock.Bays[Bay].Box);
            Task=ETask::Filling;
            Mode.SavePlayerAction();
            break;
        case ETask::Filling:
        {
            if(!Stock.EmployeeUnits)
            {
                ReleaseTarget();
                if(!Mode.RecyclingBin) break;
                Task=ETask::Recycling;
                break;
            }
            const auto SKU=Stock.Bays[Bay].SKU;
            const int Capacity=AMarketFixture::SlotCapacity(SKU);
            auto ValidTarget=[&]()
            {
                if(!Destination || Destination->IsFurniturePacked() || !Destination->Compatible(SKU)) return false;
                const int Index=Mode.SlotIndex(*Destination,TargetSlot);
                return Index!=INDEX_NONE && Mode.PhysicalStock.Items[Index].AssignedProductID==int(SKU) &&
                    Mode.PhysicalStock.Items[Index].Count<Capacity;
            };
            if(!ValidTarget() && !FindTarget(Mode,SKU))
            {
                ReleaseTarget();
                SetPath({});
                Task=ETask::Returning;
                break;
            }
            const int Index=Mode.SlotIndex(*Destination,TargetSlot);
            const FVector ShelfPoint=Destination->SlotItemTarget(TargetSlot,Mode.VisibleInSlot(Index),SKU);
            const auto& Pose=Destination->GetActorTransform();
            const FVector Stand=Pose.TransformPosition(FVector(-92.,Pose.InverseTransformPosition(ShelfPoint).Y,0.));
            if(!WalkTo(Stand)) break;
            Face(ShelfPoint);
            if(Mode.SlotPicking(Index)) break;
            if(Market::Definition(SKU).StorageType!=Market::Storage::Shelf && !bColdLease)
            {
                Destination->SetCustomerColdAccess(true);
                bColdLease=true;
            }
            if(!Destination->HasColdAccess()) break;
            StartTransfer(SKU,Mode.VisibleInSlot(Index),ShelfPoint);
            break;
        }
        case ETask::Recycling:
        {
            if(!Mode.RecyclingBin) break;
            FVector Stand=Mode.RecyclingBin->GetActorLocation()+Mode.RecyclingBin->GetActorForwardVector()*110.;
            Stand.Z=0.;
            if(WalkTo(Stand)) TossAtBin(Mode,0.f);
            break;
        }
        case ETask::Returning:
            if(!WalkTo(Mode.ReserveRack->Approach(Bay))) break;
            Mode.Ledger.EmployeeReleaseBox();
            Carton->SetVisibility(false);
            Mode.SavePlayerAction();
            Task=ETask::Waiting;
            break;
        case ETask::ComingInside:
            if(WalkTo(Mode.ReserveRack->Approach(Bay))) Task=ETask::Waiting;
            break;
    }
}

bool AMarketGameMode::EmployeeUsingFurniture(const AMarketFixture& Furniture) const
{
    return Employee && Employee->UsesFixture(Furniture);
}
FString AMarketGameMode::ReserveHint(int32 Bay) const
{
    if(Bay<0 || Bay>=Market::ReserveBays) return {};
    const auto& State=Ledger.Get();
    const auto& Stack=State.Reserve.Bays[Bay];
    if(State.Reserve.EmployeeBay==Bay) return TEXT("Réassort en cours");
    if(Ledger.CanStoreBox(Bay)) return TEXT("E / clic gauche  Ranger le carton");
    if(State.Carried)
    {
        if(Stack.SKU!=State.CarriedProduct) return TEXT("Cet emplacement contient un autre produit.");
        if(Stack.Box!=State.CarriedBox) return TEXT("Le gabarit de ce carton diffère de la pile.");
        return TEXT("Pile de cartons pleine.");
    }
    if(State.EmptyCarriedCarton) return TEXT("Déposez le carton vide à la benne.");
    return Stack.Size?FString::Printf(TEXT("E / clic gauche  Prendre %s (%lld)"),Market::Definition(Stack.SKU).Name,
        static_cast<long long>(Stack.Boxes[Stack.Size-1])):TEXT("Réserve libre · apportez un carton.");
}
bool AMarketGameMode::UseReserveBay(int32 Bay)
{
    if(!IsStore() || !bTransactionsAllowed || bSavePending || Bay<0 || Bay>=Market::ReserveBays) return false;
    const bool bStore=Ledger.HasCartonInHands();
    if(!(bStore?Ledger.StoreBox(Bay):Ledger.RetrieveBox(Bay)))
    {
        Status=ReserveHint(Bay);
        return false;
    }
    Status=bStore?TEXT("Carton rangé en réserve."):TEXT("Carton repris en réserve.");
    PlayCue(TEXT("S_Carton"),.42f);
    SavePlayerAction();
    return true;
}
