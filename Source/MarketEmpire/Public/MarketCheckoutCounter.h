#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "MarketCheckoutCounter.generated.h"

class AMarketFixture;
class AMarketGameMode;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USoundBase;
class UWidgetComponent;
class STextBlock;
struct FCheckoutSession;

UCLASS()
class MARKETEMPIRE_API AMarketCheckoutCounter : public AActor
{
    GENERATED_BODY()
public:
    AMarketCheckoutCounter();
    UPROPERTY(EditAnywhere, Category="Caisse|File", meta=(MakeEditWidget="true"))
    TArray<FVector> QueueSlots={{-72,-135,0},{-72,-225,0},{-72,-315,0},{-72,-405,0}};
    FVector QueuePoint(int32 Place) const
    {
        const FVector Local=QueueSlots.IsValidIndex(Place-1)?QueueSlots[Place-1]:FVector(-72.,-45.-FMath::Max(0,Place)*90.,0.);
        return GetActorTransform().TransformPosition(Local);
    }
    void BindFixture(AMarketFixture* InFixture);
    void SetOperator(bool bOperating);
    void HoverAt(const FVector& RayStart,const FVector& RayDirection);
    void ClickAt(const FVector& RayStart,const FVector& RayDirection,bool bRightClick);
    bool HandleKey(FKey Key);
    FString OperatorMessage() const { return Feedback; }
    FString CardAmount() const { return AmountEntry; }
    FVector ArticleTarget(int32 Index) const;
    FVector OfferTarget() const;
    FVector DrawerTarget(int32 Index) const;
    FVector KeyTarget(int32 Index) const;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    TWeakObjectPtr<AMarketFixture> Fixture;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Base;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Scanner;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Monitor;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Terminal;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Drawer;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Bag;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Offer;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Outline;
    UPROPERTY() TObjectPtr<UWidgetComponent> ReceiptScreen;
    UPROPERTY() TObjectPtr<UWidgetComponent> TerminalScreen;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BeltMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LaserMaterial;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Articles;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CashStacks;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PreparedCash;
    UPROPERTY() TMap<FName,TObjectPtr<USoundBase>> Sounds;
    UPROPERTY() TObjectPtr<UStaticMesh> PaymentCard;
    TArray<FVector> ArticlePositions;
    TArray<double> ScanTimes;
    uint64 ShownCustomer=0;
    int32 ShownState=INDEX_NONE;
    int32 Hovered=INDEX_NONE;
    float DrawerAlpha=0.f;
    float TerminalAlpha=0.f;
    double LastScan=-10.;
    double StateStart=0.;
    bool bOperator=false;
    bool bError=false;
    FString AmountEntry, Feedback, LastReceipt, LastTotals, LastTerminal;
    TSharedPtr<STextBlock> ReceiptLines, ReceiptTotals, TerminalText;
    UStaticMeshComponent* Part(FName Name,USceneComponent* Parent);
    UStaticMeshComponent* RuntimePart(USceneComponent* Parent);
    const FCheckoutSession* Session() const;
    AMarketGameMode* Game() const;
    void ConfigureScreens();
    void BuildCash();
    void BuildBasket(const FCheckoutSession* Current);
    void RefreshScreens(const FCheckoutSession* Current);
    void SetHovered(int32 Index);
    int32 HitArticle(const FVector& Start,const FVector& Direction) const;
    void TerminalKey(int32 Index);
    bool ConfirmCash();
    void Cue(const TCHAR* Name,float Pitch=1.f) const;
};
