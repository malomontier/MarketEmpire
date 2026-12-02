#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"
#include "Widgets/SCompoundWidget.h"

class AMarketGameMode;
class SSearchBox;
class SVerticalBox;
class SBox;

class SMarketTerminal final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMarketTerminal) {}
        SLATE_ARGUMENT(AMarketGameMode*, Shop)
        SLATE_ARGUMENT(FSimpleDelegate, Close)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Key) override;
    void Tick(const FGeometry& Geometry,double Now,float Delta) override;
private:
    friend class AMarketCharacter;
    enum class EApp { Desktop, Market, Management };
    enum class ESection { Products, Furniture };
    TWeakObjectPtr<AMarketGameMode> Shop;
    FSimpleDelegate Close;
    EApp App=EApp::Market;
    ESection Section=ESection::Products;
    bool bMarketOpened=true, bManagementOpened=false, bCartOpen=false, bStatusError=false;
    float CartFraction=0.f;
    int32 Filter=INDEX_NONE;
    Market::BasketContents Basket{};
    Market::BasketContents Requested{};
    Market::FurnitureContents FurnitureBasket{}, FurnitureRequested{};
    Market::Furniture SelectedFurniture=Market::Furniture::Shelf;
    TOptional<Market::Product> Selected;
    FString Query, Status;
    TSharedPtr<SVerticalBox> Rail, Screen, Taskbar, Catalog, Cart;
    TSharedPtr<SSearchBox> Search;
    void RebuildWindow();
    void RebuildCatalog();
    void RebuildCart();
    TSharedRef<SWidget> ProductCard(Market::Product P);
    TSharedRef<SWidget> FurnitureView();
    TSharedRef<SWidget> LicenseCard(bool bExpansion);
    TSharedRef<SWidget> DesktopView();
    void SetStatus(FString Message,bool bError=false);
    FReply OpenApp(EApp Next);
    FReply OpenSection(ESection Next);
    FReply SetFilter(int32 Value);
    FReply AdjustRequested(Market::Product P,int32 Delta);
    FReply AddSelected(Market::Product P);
    FReply AdjustFurniture(Market::Furniture Kind,int32 Delta);
    FReply AddFurniture(Market::Furniture Kind);
    FReply ChangeFurniture(Market::Furniture Kind,int32 Delta);
    FReply ChangeQuantity(int64& Line,int32 Delta);
    FReply Change(Market::Product P,int32 Delta);
    FReply ToggleCart();
    FReply Submit();
    FReply BuyLicense();
    FReply CloseNow();
    int64 CountCartons() const;
    FText Balance() const;
    FText Time() const;
    FText Level() const;
};
