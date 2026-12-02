#include "MarketTerminalArt.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"

void SMarketTerminalArt::Construct(const FArguments& Args)
{
    static constexpr int32 Columns=6, Rows=3;
    static_assert(Market::ProductCount==9);
    const int32 Index=static_cast<int32>(Args._Product);
    check(Market::ValidProduct(Args._Product));
    const int32 Column=Index%3+(Args._Locked?3:0);
    const int32 Row=Index/3;
    Atlas.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/MarketEmpire/Art/Reassort/T_TerminalCatalogue.T_TerminalCatalogue")));
    Brush.SetResourceObject(Atlas.Get());
    Brush.DrawAs=ESlateBrushDrawType::Image;
    Brush.ImageSize=FVector2f(256.f,256.f);
    Brush.SetUVRegion(FBox2f(FVector2f(float(Column)/Columns,float(Row)/Rows),
        FVector2f(float(Column+1)/Columns,float(Row+1)/Rows)));
    ChildSlot
    [
        SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(256.f).HeightOverride(256.f)
            [
                SNew(SImage).Image(&Brush)
            ]
        ]
    ];
}
