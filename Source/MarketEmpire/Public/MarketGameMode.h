#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MarketLedger.h"
#include "MarketQueue.h"
#include "MarketFixture.h"
#include "MarketFurniturePose.h"
#include "TimerManager.h"
#include "MarketGameMode.generated.h"

class UMarketTuning;
class AStaticMeshActor;
class AMarketCharacter;
class AMarketCustomer;
class ADroppedMarketCarton;
class AMarketReserveRack;
class AMarketReserveWorker;

UCLASS()
class MARKETEMPIRE_API AMarketGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AMarketGameMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    bool IsStore() const;
    bool IsMenu() const;
    const Market::Ledger& Economy() const { return Ledger; }
    bool CanRestockShelf() const;
    FString StockTargetHint(const AMarketFixture& Fixture,int32 Slot) const;
    int32 RestockSlot(const AMarketFixture& Fixture,int32 Slot) const;
    bool RestockAt(AMarketFixture& Fixture,int32 Slot,int32 ExpectedItem);
    void RejectShelfPlacement(const AMarketFixture& Fixture,int32 Slot);
    bool CanHandleFurniture(const AMarketFixture& Fixture);
    bool ToggleFurniturePacking(AMarketFixture& Fixture);
    bool PlaceFurniture(AMarketFixture& Fixture,const FHitResult& Floor,double Yaw);
    bool WithdrawAt(const AMarketFixture& Fixture,int32 Slot);
    TOptional<Market::Product> ProductAt(const AMarketFixture& Fixture,int32 Slot) const;
    bool SetProductPrice(Market::Product SKU,int64 Cents);
    bool ChangeShelfPrice(const AMarketFixture& Fixture,int32 Slot,int32 Delta);
    bool RemoveShelfLabel(const AMarketFixture& Fixture,int32 Slot);
    bool UseReserveBay(int32 Bay);
    FString ReserveHint(int32 Bay) const;
    bool EmployeeUsingFurniture(const AMarketFixture& Furniture) const;
    int32 DeckStock(Market::Product SKU,int32 Deck) const;
    bool TryDropCarton(AMarketCharacter& Player,const FTransform& VisualStart,float LidAlpha);
    bool TryPickUpCarton(ADroppedMarketCarton& Actor);
    void ChooseOrderProduct();
    int64 DeliveryFeePerCarton() const;
    bool SubmitTerminalOrder(const Market::BasketContents& Items);
    bool PurchaseProductLicense();
    FText TerminalClock() const;
    bool CustomerReady() const { return bCustomerReady; }
    bool StoreOpen() const { return bStoreOpen; }
    bool TransactionsAllowed() const { return bTransactionsAllowed; }
    int32 QueueCount() const { return static_cast<int32>(Queue.Count()); }
    int32 ActiveCustomers() const { return Customers.Num(); }
    int32 AvailableStock() const;
    int32 AvailableStock(Market::Product Product) const;
    int32 DisplayedStock(Market::Product Product) const;
    float Range() const;
    float WalkSpeed() const;
    FString Message() const { return Status; }
    bool HasSave() const;
    void StartSession(bool bContinue);
    void ReturnToMenu();
    void RetrySave();
    void Quit();
    void ToggleStore();
    void UseStation(EMarketStation Station);
    FString StationHint(EMarketStation Station) const;
private:
    bool bExpansionDemand=false;
    UPROPERTY() TObjectPtr<UMarketTuning> Tuning;
    UPROPERTY() TObjectPtr<AMarketFixture> Shelf;
    UPROPERTY() TObjectPtr<AMarketFixture> Chiller;
    UPROPERTY() TObjectPtr<AMarketFixture> Freezer;
    TOptional<FMarketFurniturePose> NativeFurniture[Market::StorageCount];
    AMarketFixture* FixtureFor(Market::Storage Storage) const;
    UPROPERTY() TObjectPtr<AMarketReserveRack> ReserveRack;
    UPROPERTY() TObjectPtr<AMarketReserveWorker> Employee;
    UPROPERTY() TObjectPtr<AActor> RecyclingBin;
    friend class AMarketReserveWorker;
    struct FDeckStock
    {
        int32 Items[8]={};
        static int32 Index(Market::Product SKU,int32 Deck) { return Deck+(SKU==Market::Product::Cola?4:0); }
    };
    struct FSlotStock
    {
        Market::ShelfSlot Items[Market::StorageCount*Market::SlotsPerFixture]={};
        TOptional<FMarketFurniturePose> Furniture[Market::StorageCount];
    };
    FSlotStock PhysicalStock;
    int32 SlotIndex(const AMarketFixture& Fixture,int32 Slot) const;
    int32 VisibleInSlot(int32 Index) const;
    bool SlotPicking(int32 Index,uint64 Except=0) const;
    void SavePlayerAction();
    void SaveFurnitureAction(const AMarketFixture& Fixture);
    UPROPERTY() TObjectPtr<AMarketFixture> Delivery;
    UPROPERTY() TObjectPtr<AMarketFixture> Checkout;
    UPROPERTY() TObjectPtr<AMarketFixture> Upgrade;
    UPROPERTY() TObjectPtr<AMarketFixture> OrderDesk;
    UPROPERTY() TArray<TObjectPtr<AMarketCustomer>> Customers;
    Market::Ledger Ledger;
    Market::CustomerQueue Queue;
    struct FBasket
    {
        TArray<Market::Product> List;
        Market::BasketContents Contents={};
        int32 Lifted[Market::StorageCount*Market::SlotsPerFixture]={};
        int32 ActiveSlot=INDEX_NONE;
        bool bTransferring=false;
        TWeakObjectPtr<AMarketFixture> ColdLease;
        int32 Count() const { return List.Num(); }
    };
    TMap<uint64,FBasket> Reservations;
    Market::Product SelectedProduct=Market::Product::Cereals;
    UPROPERTY() TObjectPtr<ADroppedMarketCarton> DroppedCarton;
    FVector DroppedLocation=FVector::ZeroVector;
    float DroppedYaw=0.f;
    struct FGroundBox { TWeakObjectPtr<ADroppedMarketCarton> Actor; FVector Location=FVector::ZeroVector; float Yaw=0.f; };
    TArray<FGroundBox> AdditionalGround;
    ADroppedMarketCarton* SpawnDropped(const FVector& Location,float Yaw);
    uint64 NextCustomerId=1;
    FString Status;
    bool bCustomerReady=false;
    bool bTransactionsAllowed=true;
    bool bStoreOpen=true;
    bool bSavePending=false;
    FTimerHandle CustomerTimer;
    bool BuildRoom();
    bool RegisterFixture(AMarketFixture* Actor);
    void Refresh();
    void SpawnCustomer();
    void BeginExit(AMarketCustomer* Customer,bool bPurchased);
    void UpdateCustomers(float DeltaSeconds);
    AMarketCustomer* FindCustomer(uint64 Id) const;
    void PlayCue(const TCHAR* Name,float Volume=.5f) const;
    FString SavePath() const;
    bool SaveSession() const;
    bool SaveSessionAt(const FString& Path) const;
    bool ReadSessionFile(const FString& Path, Market::Ledger& Target,FVector* OutLocation=nullptr,float* OutYaw=nullptr,FSlotStock* OutStock=nullptr,TArray<FGroundBox>* OutGround=nullptr) const;
    bool LoadSessionAt(const FString& Path, bool& bRecovered);
    friend class FMarketSaveRecovery;
    friend class FMarketReservePersistence;
    friend class FMarketOptionalFreezer;
    AStaticMeshActor* Block(const FVector& Location,const FVector& Size,const TCHAR* Material,bool bCollision,const TCHAR* Shape,const FRotator& Rotation);
    void RoomLight(const FVector& Location,float Intensity,float Width,float Height,float Radius);
    AMarketFixture* Fixture(EMarketStation Kind,const FVector& Location);
};
