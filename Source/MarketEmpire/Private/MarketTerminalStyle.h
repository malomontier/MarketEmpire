#pragma once
#include "MarketProductData.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace MarketTerminalUI
{
inline const FLinearColor Ink=FLinearColor(FColor(14,16,20)), Card=FLinearColor(FColor(23,26,33)),
    Raised=FLinearColor(FColor(33,38,47)), Field=FLinearColor(FColor(41,47,58)), Paper=FLinearColor(FColor(245,245,243)),
    Muted=FLinearColor(FColor(170,179,191)), Gold=FLinearColor(FColor(242,183,5)), Green=FLinearColor(FColor(110,213,167)),
    Red=FLinearColor(FColor(250,137,123)), Ice=FLinearColor(FColor(180,204,226));
inline FText Tx(const FString& Value){ return FText::FromString(Value); }
inline FString Euros(int64 Cents){return FString::Printf(TEXT("%lld,%02lld €"),Cents/100,Cents%100);}
inline FName Id(const TCHAR* What,Market::Product P){return FName(*FString::Printf(TEXT("Terminal.%s.%d"),What,int(P)));}
inline FSlateFontInfo Font(int Size,const TCHAR* Face=TEXT("Regular")){return FCoreStyle::GetDefaultFontStyle(Face,Size);}
inline TSharedRef<STextBlock> Text(TAttribute<FText> Value,int Size=13,FSlateColor Color=Paper,const TCHAR* Face=TEXT("Regular"))
{
    return SNew(STextBlock).Text(Value).Font(Font(Size,Face)).ColorAndOpacity(Color);
}
inline TSharedRef<SBorder> Panel(FLinearColor Color,const TSharedRef<SWidget>& Content,FMargin Padding=FMargin(12.f))
{
    static const FSlateRoundedBoxBrush Brush(FLinearColor::White,6.f,FLinearColor(1.f,1.f,1.f,.08f),1.f);
    return SNew(SBorder).BorderImage(&Brush).BorderBackgroundColor(Color).Padding(Padding)[Content];
}
inline TSharedRef<SBorder> Flat(FLinearColor Color,const TSharedRef<SWidget>& Content,FMargin Padding=FMargin(0.f))
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(Color).Padding(Padding)[Content];
}
inline TSharedRef<SButton> Button(FName ControlId,const TSharedRef<SWidget>& Content,FOnClicked Click,
    FLinearColor Fill=Raised,FMargin Padding=FMargin(10,6))
{
    static const FButtonStyle Style=FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(.85f,.85f,.85f),4.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.25f,1.25f,1.25f),4.f,FLinearColor(1,1,1,.20f),1.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.62f,.62f,.62f),4.f))
        .SetDisabled(FSlateRoundedBoxBrush(FLinearColor(.45f,.45f,.45f),4.f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    return SNew(SButton).Tag(ControlId).ButtonStyle(&Style).ButtonColorAndOpacity(Fill).ContentPadding(Padding)
        .HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(Click)[Content];
}
inline TSharedRef<SButton> WordButton(FName ControlId,TAttribute<FText> Value,FOnClicked Click,
    FLinearColor Fill=Raised,FLinearColor Color=Paper,FMargin Padding=FMargin(10,6))
{
    return Button(ControlId,Text(Value,12,Color,TEXT("Bold")),Click,Fill,Padding);
}
enum class ESymbol { Desktop, Market, Management, Cart, Shelf, Fridge, Freezer, Checkout, ReserveRack, Close, Remove, Lock, Mark };
class SSymbol final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SSymbol) : _Symbol(ESymbol::Market),_Color(Paper),_Size(22.f) {}
        SLATE_ARGUMENT(ESymbol, Symbol)
        SLATE_ARGUMENT(FLinearColor, Color)
        SLATE_ARGUMENT(float, Size)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args){Kind=Args._Symbol; Color=Args._Color; Side=Args._Size; SetVisibility(EVisibility::HitTestInvisible);}
    FVector2D ComputeDesiredSize(float) const override {return {Side,Side};}
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        const auto Size=G.GetLocalSize();
        const float K=FMath::Min(Size.X,Size.Y)/24.f;
        const FVector2f Offset((Size.X-K*24.f)*.5f,(Size.Y-K*24.f)*.5f);
        const auto Line=[&](std::initializer_list<FVector2f> Points)
        {
            TArray<FVector2f> Vertices;
            for(const auto& P:Points) Vertices.Add(Offset+P*K);
            FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(Vertices),ESlateDrawEffect::None,
                Color*Style.GetColorAndOpacityTint(),true,FMath::Clamp(K*1.5f,1.25f,3.2f));
        };
        switch(Kind)
        {
            case ESymbol::Desktop:
                Line({{3,4},{21,4},{21,16},{3,16},{3,4}}); Line({{12,16},{12,20}}); Line({{7,20},{17,20}}); break;
            case ESymbol::Market:
                Line({{3,10},{5,4},{19,4},{21,10},{21,12},{17,12},{16,10},{14,12},{10,12},{8,10},{7,12},{3,12},{3,10}});
                Line({{5,12},{5,21},{19,21},{19,12}}); Line({{10,21},{10,16},{15,16},{15,21}}); break;
            case ESymbol::Management:
                Line({{3,3},{3,21},{22,21}}); Line({{7,17},{7,12}}); Line({{12,17},{12,9}}); Line({{17,17},{17,5}}); break;
            case ESymbol::Cart:
                Line({{2,4},{5,4},{8,15},{18,15},{21,7},{6,7}}); Line({{8,18},{18,18}}); Line({{9,20},{10,20}}); Line({{17,20},{18,20}}); break;
            case ESymbol::Shelf:
                Line({{3,3},{3,21}}); Line({{21,3},{21,21}}); Line({{3,8},{21,8}}); Line({{3,14},{21,14}}); Line({{3,20},{21,20}}); break;
            case ESymbol::Fridge:
                Line({{5,2},{19,2},{19,22},{5,22},{5,2}}); Line({{5,9},{19,9}}); Line({{8,4},{8,7}}); Line({{8,12},{8,16}}); break;
            case ESymbol::Freezer:
                Line({{12,2},{12,22}}); Line({{3.5,7},{20.5,17}}); Line({{3.5,17},{20.5,7}});
                Line({{9,4},{12,7},{15,4}}); Line({{9,20},{12,17},{15,20}}); break;
            case ESymbol::Checkout:
                Line({{2,11},{22,11},{22,14},{2,14},{2,11}}); Line({{4,14},{4,21},{20,21},{20,14}});
                Line({{14,3},{21,3},{21,8},{14,8},{14,3}}); Line({{18,8},{18,11}}); break;
            case ESymbol::ReserveRack:
                Line({{2,3},{2,22}}); Line({{22,3},{22,22}}); Line({{2,12},{22,12}}); Line({{2,20},{22,20}});
                Line({{5,12},{5,6},{11,6},{11,12}}); Line({{13,12},{13,5},{19,5},{19,12}}); break;
            case ESymbol::Close: Line({{6,6},{18,18}}); Line({{18,6},{6,18}}); break;
            case ESymbol::Remove:
                Line({{4,6},{20,6}}); Line({{7,7},{8,21},{16,21},{17,7}}); Line({{9,4},{15,4}}); break;
            case ESymbol::Lock: Line({{5,10},{19,10},{19,21},{5,21},{5,10}}); Line({{8,10},{8,6},{10,3},{14,3},{16,6},{16,10}}); break;
            case ESymbol::Mark:
                Line({{2,18},{2,6},{8,13},{14,6},{14,18}}); Line({{17,6},{22,6}}); Line({{17,12},{21,12}}); Line({{17,18},{22,18}}); break;
        }
        return Layer;
    }
private:
    ESymbol Kind=ESymbol::Market;
    FLinearColor Color;
    float Side=22.f;
};
inline TSharedRef<SSymbol> Symbol(ESymbol I,FLinearColor Color=Paper,float Size=22.f)
{ return SNew(SSymbol).Symbol(I).Color(Color).Size(Size); }
inline ESymbol ThermalIcon(Market::Storage S)
{
    return S==Market::Storage::Shelf?ESymbol::Shelf:S==Market::Storage::Fridge?ESymbol::Fridge:ESymbol::Freezer;
}
inline const TCHAR* ThermalName(Market::Storage S)
{
    return S==Market::Storage::Shelf?TEXT("Étagère"):S==Market::Storage::Fridge?TEXT("Réfrigérateur"):TEXT("Congélateur");
}
inline TSharedRef<SHorizontalBox> IconText(ESymbol I,TAttribute<FText> Value,int Size=12,FLinearColor Color=Paper)
{
    return SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Symbol(I,Color,Size+5)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)[Text(Value,Size,Color)];
}
}
