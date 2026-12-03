#include "StoreCustomerSpawner.h"
#include "CheckoutCounter.h"
#include "StoreCustomerCharacter.h"
#include "StoreShelfRack.h"
#include "MarketGameMode.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AStoreCustomerSpawner::AStoreCustomerSpawner()
{
    PrimaryActorTick.bCanEverTick=true;
    CustomerClass=AStoreCustomerCharacter::StaticClass();
    EntranceSpawnPoint=CreateDefaultSubobject<USceneComponent>(TEXT("EntranceSpawnPoint"));
    SetRootComponent(EntranceSpawnPoint);
    ExitPoint=CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
    ExitPoint->SetupAttachment(EntranceSpawnPoint);
    ExitPoint->SetRelativeLocation(FVector(0,180,0));
}

bool AStoreCustomerSpawner::IsRushAtHour(int32 Hour) const
{
    if(!bFollowStoreClock) return bIsRushHour;
    const auto Includes=[Hour](FIntPoint Window)
    {
        if(Window.X<0 || Window.X>23 || Window.Y<0 || Window.Y>24 || Window.X==Window.Y) return false;
        return Window.X<Window.Y ? Hour>=Window.X && Hour<Window.Y : Hour>=Window.X || Hour<Window.Y;
    };
    return Includes(LunchHours) || Includes(EveningHours);
}

float AStoreCustomerSpawner::SpawnIntervalForHour(int32 Hour) const
{
    return FMath::Max(.5f,BaseSpawnInterval)/(IsRushAtHour(Hour)?2.4f:1.f);
}

void AStoreCustomerSpawner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Shop=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(Shop && (!Shop->StoreOpen() || !Shop->TransactionsAllowed() || Shop->bSavePending ||
        (Shop->IsStore() && Shop->CustomerSpawner!=this))) return;
    if(Shop && Shop->IsMenu()) return;
    const int32 Hour=Shop ? Shop->StoreClockMinutes()/60%24 : (480+int32(GetWorld()->GetTimeSeconds()))/60%24;
    if(bFollowStoreClock) bIsRushHour=IsRushAtHour(Hour);
    SpawnProgress-=DeltaSeconds/SpawnIntervalForHour(Hour);
    if(SpawnProgress<=0.f)
    {
        SpawnProgress=FMath::FRandRange(.8f,1.2f);
        SpawnCustomerNow();
    }
}

AStoreCustomerCharacter* AStoreCustomerSpawner::SpawnCustomerNow()
{
    auto* Shop=GetWorld()->GetAuthGameMode<AMarketGameMode>();
    if(!CustomerClass || (Shop && (Shop->IsMenu() || !Shop->StoreOpen() || !Shop->TransactionsAllowed() ||
        Shop->bSavePending || (Shop->IsStore() && Shop->CustomerSpawner!=this)))) return nullptr;
    ActiveCustomers.RemoveAll([](const auto& Customer){ return !IsValid(Customer.Get()); });
    if(ActiveCustomers.Num()>=MaxConcurrentCustomers) return nullptr;

    const FVector Entrance=EntranceSpawnPoint->GetComponentLocation();
    for(const auto& Customer:ActiveCustomers)
        if(FVector::DistSquared2D(Customer->GetActorLocation(),Entrance)<FMath::Square(60.)) return nullptr;
    TArray<AStoreShelfRack*> Shelves;
    for(const auto& Rack:StoreShelves) if(IsValid(Rack.Get())) Shelves.AddUnique(Rack.Get());
    if(StoreShelves.IsEmpty() && (!Shop || !Shop->IsStore()))
        for(TActorIterator<AStoreShelfRack> It(GetWorld());It;++It) Shelves.Add(*It);
    TArray<ACheckoutCounter*> Counters;
    for(const auto& Counter:StoreCounters) if(IsValid(Counter.Get())) Counters.AddUnique(Counter.Get());
    // An empty counter list leaves the store free to route to newly installed checkouts.
    if(StoreCounters.IsEmpty() && (!Shop || !Shop->IsStore() || !Shelves.IsEmpty()))
        for(TActorIterator<ACheckoutCounter> It(GetWorld());It;++It) Counters.Add(*It);

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    auto* Customer=GetWorld()->SpawnActor<AStoreCustomerCharacter>(CustomerClass,EntranceSpawnPoint->GetComponentTransform(),Params);
    if(!Customer) return nullptr;
    ActiveCustomers.Add(Customer);
    Customer->OnCustomerLeftStore.AddDynamic(this,&AStoreCustomerSpawner::HandleCustomerLeft);
    Customer->OnCustomerReputationEvent.AddDynamic(this,&AStoreCustomerSpawner::HandleReputationChanged);
    if(Shop && Shop->IsStore() && StoreShelves.IsEmpty())
    {
        Customer->UseStoreInventory();
        Shop->RegisterArrivingCustomer(*Customer);
    }
    Customer->InitializeShoppingTrip(Shelves,Counters,ExitPoint->GetComponentLocation(),1,6);
    return Customer;
}

void AStoreCustomerSpawner::HandleCustomerLeft(AStoreCustomerCharacter* Customer)
{
    ActiveCustomers.Remove(Customer);
}

void AStoreCustomerSpawner::HandleReputationChanged(int32 Delta,const FText& Reason)
{
    if(auto* Shop=GetWorld()->GetAuthGameMode<AMarketGameMode>(); Shop && Shop->IsStore() && StoreShelves.IsEmpty())
    {
        StoreReputation=int32(Shop->Economy().Get().Reputation);
    }
    else StoreReputation=int32(FMath::Clamp(int64(StoreReputation)+Delta,int64(0),int64(100)));
}
