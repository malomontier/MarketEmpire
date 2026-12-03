#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StoreCustomerSpawner.generated.h"

class ACheckoutCounter;
class AMarketGameMode;
class AStoreCustomerCharacter;
class AStoreShelfRack;
class USceneComponent;

UCLASS(Blueprintable)
class MARKETEMPIRE_API AStoreCustomerSpawner : public AActor
{
    GENERATED_BODY()
public:
    AStoreCustomerSpawner();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clientèle") TSubclassOf<AStoreCustomerCharacter> CustomerClass;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Clientèle") TObjectPtr<USceneComponent> EntranceSpawnPoint;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Clientèle") TObjectPtr<USceneComponent> ExitPoint;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Clientèle") TArray<TObjectPtr<AStoreShelfRack>> StoreShelves;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Clientèle") TArray<TObjectPtr<ACheckoutCounter>> StoreCounters;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence", meta=(ClampMin="0.5")) float BaseSpawnInterval=9.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence", meta=(ClampMin="1")) int32 MaxConcurrentCustomers=14;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence") bool bFollowStoreClock=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence", meta=(EditCondition="!bFollowStoreClock")) bool bIsRushHour=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence") FIntPoint LunchHours={12,14};
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Affluence") FIntPoint EveningHours={17,19};
    UPROPERTY(BlueprintReadOnly, Category="Clientèle") int32 StoreReputation=50;

    UFUNCTION(BlueprintCallable, Category="Clientèle") AStoreCustomerCharacter* SpawnCustomerNow();
    UFUNCTION(BlueprintPure, Category="Affluence") bool IsRushAtHour(int32 Hour) const;
    UFUNCTION(BlueprintPure, Category="Affluence") float SpawnIntervalForHour(int32 Hour) const;

protected:
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(Transient) TArray<TObjectPtr<AStoreCustomerCharacter>> ActiveCustomers;
    float SpawnProgress=0.f;
    UFUNCTION() void HandleCustomerLeft(AStoreCustomerCharacter* Customer);
    UFUNCTION() void HandleReputationChanged(int32 Delta,const FText& Reason);
    friend class AMarketGameMode;
};
