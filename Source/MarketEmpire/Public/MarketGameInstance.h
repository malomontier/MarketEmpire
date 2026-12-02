#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "MarketGameInstance.generated.h"

UCLASS()
class MARKETEMPIRE_API UMarketGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    bool bContinueSession = false;
    bool bStartedFromMenu = false;
};
