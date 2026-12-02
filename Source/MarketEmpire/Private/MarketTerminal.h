#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "InputCoreTypes.h"
#include "Widgets/SCompoundWidget.h"

class AMarketGameMode;
class SVerticalBox;
class STextBlock;
class UTexture2D;

class SMarketTerminal final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMarketTerminal) {}
        SLATE_ARGUMENT(AMarketGameMode*, Shop)
        SLATE_ARGUMENT(FSimpleDelegate, Close)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent& Key) override;
private:
    friend class AMarketCharacter;
    TWeakObjectPtr<AMarketGameMode> Shop;
    FSimpleDelegate Close;
    Market::BasketContents Basket{};
    FString Query;
    int32 Filter=-1;
    bool bLicenses=false;
    FString Status;
    TSharedPtr<SVerticalBox> Catalog;
    TSharedPtr<SVerticalBox> Cart;
    void RebuildCatalog();
    void RebuildCart();
    FReply Change(Market::Product P,int32 Delta);
    FReply Submit();
    FReply BuyLicense();
    FReply CloseNow();
    FText Balance() const;
    FText Time() const;
    FText Level() const;
    FText Notice() const;
};

