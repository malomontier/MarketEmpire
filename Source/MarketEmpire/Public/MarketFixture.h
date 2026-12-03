#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MarketProductData.h"
#include "MarketFurniturePose.h"
#include "MarketFixture.generated.h"

class USceneComponent;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UInstancedStaticMeshComponent;
class URectLightComponent;
class UChildActorComponent;
class AMarketCheckoutCounter;

UENUM(BlueprintType)
enum class EMarketStation : uint8 { Order, Delivery, Shelf, Checkout, Upgrade, Chiller, Freezer, ReserveRack };

UCLASS()
class MARKETEMPIRE_API AMarketFixture : public AActor
{
    GENERATED_BODY()
public:
    AMarketFixture();
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    UFUNCTION(BlueprintCallable, Category="Market") void ConfigureStation(int32 StationIndex);
    void SetDeliveryCartons(int32 Count);
    static FVector DeliveryCartonOffset(int32 Index);
    void SetProductStock(int32 Cereales,int32 Cola,int32 GlobalCapacity);
    void SetUnitSalePrice(int64 PriceCents);
    FVector StockPlacementTarget(bool bCola,int32 SameSkuIndex) const;
    int32 DeckAt(const FVector& WorldPoint) const;
    int32 ShelfSlotAt(const FVector& WorldPoint) const;
    int32 PriceTagAt(const FVector& WorldPoint) const;
    int32 PriceTagOnRay(const FVector& Start,const FVector& Direction) const;
    void HighlightSlot(int32 Slot);
    FVector MonitorCenter() const;
    bool HitsMonitor(const FVector& Eye,const FVector& Direction,float Range) const;
    static FIntVector GridCapacity(Market::Product SKU);
    static int32 SlotCapacity(Market::Product SKU);
    FVector SlotApproach(int32 Slot,int32 Item,Market::Product SKU) const;
    FVector SlotItemTarget(int32 Slot,int32 Item,Market::Product SKU) const;
    void DisplaySlots(const TArray<Market::ShelfSlot>& Visible,const Market::Ledger& Ledger);
    void RefreshShelfOptics();
    TOptional<Market::Storage> StorageType() const;
    bool Compatible(Market::Product SKU) const;
    bool IsMovableFurniture() const;
    bool IsBeingPositioned() const { return bBeingPositioned; }
    void SetBeingPositioned(bool bActive);
    FVector FurnitureHalfExtent(bool bPacked=false) const;
    bool EvaluatePlacement(const FHitResult& FloorHit,double Yaw,FMarketFurniturePose& OutPose,FString& Reason,bool bSnap=true) const;
    bool TryDropFurnitureCarton(const FHitResult& FloorHit,double Yaw);
    bool IsFurniturePacked() const { return bFurniturePacked; }
    bool SetFurniturePacked(bool bPacked);
    bool TryPlaceFurniture(const FHitResult& FloorHit, double Yaw,bool bSnap=true);
    FMarketFurniturePose FurniturePose() const;
    void RestoreFurniturePose(const FMarketFurniturePose& Pose);
    FVector PlacementTarget(int32 Deck,int32 Slot) const;
    void SetDeckStock(const TArray<int32>& Counts,int32 GlobalCapacity);
    bool Accepts(bool bCola) const;
    bool HasColdAccess() const { return (Kind!=EMarketStation::Chiller && Kind!=EMarketStation::Freezer) || DoorAlpha>=.96f; }
    bool PlayerOpenedColdDoors() const { return bPlayerDoor; }
    void ToggleColdDoors();
    void SetCustomerColdAccess(bool bOpen);
    FRotator StockPlacementRotation() const;
    void SetLabel(const FString& Label);
    EMarketStation Station() const { return Kind; }
    AMarketCheckoutCounter* CheckoutCounter() const;
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UChildActorComponent> RegisterAssembly;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> FurnitureCarton;
    UPROPERTY() TObjectPtr<UTextRenderComponent> FurnitureCartonLabel;
    bool bFurniturePacked=false;
    bool bBeingPositioned=false;
    bool HasFurnitureClearance(const FMarketFurniturePose& Pose,const AActor* FloorActor=nullptr) const;
    void ShowFurnitureCarton(bool bPacked);
    UPROPERTY(EditAnywhere, Category="Market") EMarketStation Kind=EMarketStation::Order;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Scene;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Interaction;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Target;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Sign;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Products;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> ShelfReferenceMeshes;
    UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> OpticalLayers;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ShelfCards;
    UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> ShelfPrices;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SlotHighlight;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> ColdHinges;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ColdDoorParts;
    UPROPERTY() TArray<TObjectPtr<URectLightComponent>> ColdLighting;
    bool bPlayerDoor=false;
    int32 ColdLeases=0;
    float DoorAlpha=0.f;
    void ConfigureColdFront(bool bEnabled);
    void PoseColdDoors();
    int32 UsedPieces=0;
    TArray<int32> RenderedDecks;
    TArray<Market::ShelfSlot> RenderedSlots;
    Market::BasketContents RenderedPrices={};
    int64 SalePriceCents=INDEX_NONE;
    int32 RenderedStock=INDEX_NONE;
    void Assemble();
    void DisplayModule(const TCHAR* MeshName,const FTransform& Local);
    void BuildCheckoutDisplay();
    void EnsureProductComponents();
    void ConfigureShelfOptics(int32 Type, Market::Product SKU, UStaticMesh* Reference);
    void ClearShelfProduct(int32 Type);
    void BuildShelfLabels();
    void UpdateShelfLabels();
    void Part(const FVector& Center,const FVector& Size,const TCHAR* Material,const TCHAR* Shape=TEXT("Cube"),const FRotator& Rotation=FRotator::ZeroRotator);
    void AddProduct(int32 Type,const FVector& Center,float Height,const FRotator& Rotation=FRotator::ZeroRotator);
};
