#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "GameFramework/Character.h"
#include "MarketCustomer.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class USceneComponent;

enum class EMarketCustomerStage : uint8 { Entering, Browsing, Picking, QueueTransit, QueueWaiting, Leaving };

UCLASS()
class MARKETEMPIRE_API AMarketCustomer : public ACharacter
{
    GENERATED_BODY()
public:
    AMarketCustomer();
    virtual void Tick(float DeltaSeconds) override;
    void Initialize(uint64 InId,float InSpeed,int32 InAppearance);
    virtual void SetPath(const TArray<FVector>& Points,double ArrivalRadius=0.);
    bool ReachedDestination() const { return !Waypoints.IsValidIndex(WaypointIndex); }
    bool IsHeadingTo(const FVector& Goal) const { return !ReachedDestination() && Waypoints.Last().Equals(Goal,1.); }
    bool IsRouteStalled() const;
    void InvalidateRoute();
    void Face(const FVector& Position);
    void SetBasketFilled(bool bFilled, bool bCola=false);
    void SetBasketProducts(int32 Cereal,int32 Cola);
    void PrepareBasketPickup(const TArray<Market::Product>& Contents);
    void SetBasketProducts(const TArray<Market::Product>& Contents);
    bool StartShelfPickup(const FVector& Center,const FRotator& Rotation);
    bool AdvanceShelfPickup(float DeltaSeconds,bool& bLifted);
    void UnloadAtCheckout();
    void OfferCheckoutAt(const FVector& Target);
    void TakeCheckoutBag();
    int32 PickedItems() const { return BasketPicked; }
    uint64 Id=0;
    EMarketCustomerStage Stage=EMarketCustomerStage::Entering;
    float BrowseRemaining=0;
    float WaitRemaining=0;
protected:
    void AdvanceStoreMovement(float DeltaSeconds);
    bool StartMeshPickup(const TArray<UStaticMesh*>& Meshes,const FTransform& Source);
    void HideShoppingBasket();
    UStaticMeshComponent* CarryBagComponent() const { return PaperBag.Get(); }
private:
    void SetBasketMeshes(const TArray<UStaticMesh*>& Meshes);
    UPROPERTY() TObjectPtr<USceneComponent> Scene;
    UPROPERTY() TObjectPtr<USceneComponent> BodyPivot;
    UPROPERTY() TObjectPtr<USceneComponent> LeftLeg;
    UPROPERTY() TObjectPtr<USceneComponent> RightLeg;
    UPROPERTY() TObjectPtr<USceneComponent> LeftArm;
    UPROPERTY() TObjectPtr<USceneComponent> RightArm;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Hips;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Neck;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Hair;
    UPROPERTY() TObjectPtr<USceneComponent> BasketGrip;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Basket;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ShoppingArticle;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PaperBag;
    TOptional<FVector> PaymentTarget;
    float BagHandoff=-1.f;
    int32 BasketPlanCount=0;
    int32 BasketPicked=0;
    float PickupElapsed=-1.f;
    FTransform PickupSource;
    void ReachLeftHand(const FVector& WorldTarget);
    void ResetShelfPickup();
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BasketMeshes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Clothing;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Skin;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shoes;
    TArray<FVector> Path;
    int32 PathIndex=0;
    TArray<FVector> Waypoints;
    int32 WaypointIndex=0;
    double NextRouteAttempt=0.;
    double FinalArrivalRadius=0.;
    double LastRouteProgress=0.;
    float Speed=175.f;
    float Phase=0.f;
    FVector BasketFloorCenter=FVector::ZeroVector;
    bool bBasketLongAcrossX=true;
    USceneComponent* Pivot(const TCHAR* Name,USceneComponent* Parent,const FVector& At);
    UStaticMeshComponent* Part(const TCHAR* Name,USceneComponent* Parent,const TCHAR* Shape,const FVector& At,const FVector& Size);
};
