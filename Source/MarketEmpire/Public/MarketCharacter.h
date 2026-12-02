#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "MarketLedger.h"
#include "MarketCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem;
class AMarketFixture;
class ADroppedMarketCarton;
class AMarketGameMode;
class USceneComponent;
class UStaticMesh;
class SWidget;
class ACameraActor;
class SMarketTerminal;

UCLASS()
class MARKETEMPIRE_API AMarketCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AMarketCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void PawnClientRestart() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    AMarketFixture* FocusedFixture() const;
    int32 FocusedShelfSlot() const;
    int32 FocusedPriceTag() const;
    int32 FocusedReserveBay() const;
    bool IsMovingFurniture() const { return MovingFurniture.IsValid(); }
    bool IsTerminalOpen() const { return TerminalPanel.IsValid(); }
#if WITH_EDITOR
    bool DriveTerminalQA(int32 Stage);
#endif
    bool IsEditingPrice() const { return PricePanel.IsValid(); }
    ADroppedMarketCarton* FocusedDroppedCarton() const;
    const AActor* FocusedRecycleBin() const;
    bool IsRestocking() const { return PlacementIndex!=INDEX_NONE; }
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USceneComponent> CarryRoot;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> CarryMesh;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CarryFlaps;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CarryItems;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> FlightMesh;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> StockMeshes;
    TWeakObjectPtr<AMarketFixture> PlacementShelf;
    TWeakObjectPtr<AMarketFixture> MovingFurniture;
    int32 PlacementIndex=INDEX_NONE;
    int32 PlacementSlot=INDEX_NONE;
    int32 PresentedCount=INDEX_NONE;
    Market::Product PresentedProduct=Market::Product::Cereals;
    float LidAlpha=0.f;
    float FlightElapsed=0.f;
    bool bCartonOpen=false;
    bool bFillHeld=false;
    bool bFillToggle=false;
    TWeakObjectPtr<AMarketFixture> Highlighted;
    TSharedPtr<SWidget> PricePanel;
    TSharedPtr<SMarketTerminal> TerminalPanel;
    TWeakObjectPtr<ACameraActor> TerminalCamera;
    void OpenTerminal(const AMarketFixture& Desk);
    void CloseTerminal();
    void OpenPricePanel(Market::Product SKU);
    void ClosePricePanel();
    void MouseInteract();
    void MouseReleased();
    void ToggleCarton();
    void MoveFurniture();
    void Withdraw();
    void InteractShelf(AMarketGameMode& GM,AMarketFixture& Shelf);
    bool TraceFocus(FHitResult& Hit) const;
    FTransform FlightStart;
    void PrepareCartonVisuals();
    void PresentCarton(int32 Count, Market::Product SKU,bool bHasCarton);
    void UpdateRestock(AMarketGameMode& GM, float DeltaSeconds);
    void ClearPlacement();
    UStaticMesh* ProductMesh(Market::Product SKU) const;
    UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
    void BuildInput();
    void Forward(const FInputActionValue& Value);
    void Right(const FInputActionValue& Value);
    void Yaw(const FInputActionValue& Value);
    void Pitch(const FInputActionValue& Value);
    AActor* FocusedActor() const;
    void Interact();
    void DropCarton();
    void ToggleColdDoors();
    void ChooseOrderProduct();
    void RaisePrice();
    void LowerPrice();
    void RemoveLabel();
    void Continue();
    void NewGame();
    void Menu();
    void ToggleStore();
    void QuitGame();
    void ToggleDebug();
    void SaveAgain();
};
