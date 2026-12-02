#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MarketHUD.generated.h"

UCLASS()
class MARKETEMPIRE_API AMarketHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void ClickMenu();
    void RequestNewGame();
    void ToggleDebug() { bDebug=!bDebug; }
private:
    bool bDebug=false;
    bool bConfirmNew=false;
    double VisibleCash=-1.0;
};
