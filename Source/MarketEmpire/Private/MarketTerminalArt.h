#pragma once

#include "MarketLedger.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class UTexture2D;

class SMarketTerminalArt final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMarketTerminalArt) : _Product(Market::Product::Cereals), _Locked(false) {}
        SLATE_ARGUMENT(Market::Product, Product)
        SLATE_ARGUMENT(bool, Locked)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);

private:
    TStrongObjectPtr<UTexture2D> Atlas;
    FSlateBrush Brush;
};
