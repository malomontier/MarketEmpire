#pragma once
#include "CoreMinimal.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

class SMarketPricePanel final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMarketPricePanel) : _Cost(0), _Market(0), _Price(0) {}
        SLATE_ARGUMENT(FText, ProductName)
        SLATE_ARGUMENT(int64, Cost)
        SLATE_ARGUMENT(int64, Market)
        SLATE_ARGUMENT(int64, Price)
        SLATE_ARGUMENT(TFunction<bool(int64)>, Apply)
        SLATE_ARGUMENT(TFunction<void()>, Cancel)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Cost=Args._Cost; Apply=Args._Apply; Cancel=Args._Cancel;
        ChildSlot
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0,0,0,.62f)).Padding(20)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(440)
                [
                    SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                    .Padding(24).BorderBackgroundColor(FLinearColor(.025f,.055f,.043f))
                    [
                        SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
                        [SNew(STextBlock).Text(Args._ProductName).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),20))]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                        [
                            SNew(STextBlock).Text(FText::FromString(FString::Printf(
                                TEXT("Co\u00FBt d'achat moyen : %s \u20AC    March\u00E9 : %s \u20AC"),
                                *Euros(Args._Cost),*Euros(Args._Market))))
                        ]
                        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("Prix unitaire en euros")))]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,5)
                        [
                            SAssignNew(Input,SEditableTextBox).Text(FText::FromString(Euros(Args._Price)))
                            .SelectAllTextWhenFocused(true)
                            .OnTextChanged_Lambda([this](const FText&){ if(Error) Error->SetText(FText::GetEmpty()); })
                            .OnTextCommitted_Lambda([this](const FText&,ETextCommit::Type How){ if(How==ETextCommit::OnEnter) Submit(); })
                        ]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,5)
                        [
                            SNew(STextBlock).Text_Lambda([this]()
                            {
                                int64 Value=0;
                                if(!Read(Value)) return FText::FromString(TEXT("Saisissez un prix (ex. 1,80)."));
                                return FText::FromString(FString::Printf(TEXT("Marge unitaire : %s%s \u20AC"),Value<Cost?TEXT("-"):TEXT("+"),*Euros(FMath::Abs(Value-Cost))));
                            }).ColorAndOpacity_Lambda([this]()
                            {
                                int64 Value=0;
                                return FSlateColor(!Read(Value)?FLinearColor::White:Value<Cost?FLinearColor(1.f,.34f,.34f):FLinearColor(.45f,1.f,.63f));
                            })
                        ]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                        [SAssignNew(Error,STextBlock).ColorAndOpacity(FSlateColor(FLinearColor(1,.34f,.34f)))]
                        +SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,6,0)
                            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Valider"))).OnClicked_Lambda([this](){ return Submit(); })]
                            +SHorizontalBox::Slot().FillWidth(1)
                            [SNew(SButton).HAlign(HAlign_Center).Text(FText::FromString(TEXT("Annuler"))).OnClicked_Lambda([this](){ Cancel(); return FReply::Handled(); })]
                        ]
                    ]
                ]
            ]
        ];
    }
    TSharedPtr<SWidget> Field() const { return Input; }
    FReply OnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Key) override
    {
        if(Key.GetKey()==EKeys::Escape) { Cancel(); return FReply::Handled(); }
        return SCompoundWidget::OnPreviewKeyDown(Geometry,Key);
    }
    static bool Parse(FString Text,int64& Value)
    {
        Text.TrimStartAndEndInline();
        Text.ReplaceInline(TEXT(","),TEXT("."));
        FString Whole=Text, Fraction;
        if(Text.Contains(TEXT(".")) && (!Text.Split(TEXT("."),&Whole,&Fraction) || Fraction.IsEmpty())) return false;
        if(Whole.IsEmpty() || Whole.Len()>5 || Fraction.Len()>2) return false;
        for(TCHAR C:Whole+Fraction) if(C<TEXT('0') || C>TEXT('9')) return false;
        const int64 Cents=FCString::Atoi(*Whole)*100+FCString::Atoi(*Fraction)*(Fraction.Len()==1?10:1);
        if(Cents<1 || Cents>1000000) return false;
        Value=Cents;
        return true;
    }
private:
    static FString Euros(int64 Cents)
    {
        return FString::Printf(TEXT("%lld,%02lld"),static_cast<long long>(Cents/100),static_cast<long long>(Cents%100));
    }
    bool Read(int64& Value) const { return Input && Parse(Input->GetText().ToString(),Value); }
    FReply Submit()
    {
        int64 Value=0;
        if(!Read(Value)) Error->SetText(FText::FromString(TEXT("Entrez un montant entre 0,01 \u20AC et 10 000,00 \u20AC.")));
        else if(!Apply(Value)) Error->SetText(FText::FromString(TEXT("Prix non modifi\u00E9. V\u00E9rifiez la sauvegarde.")));
        return FReply::Handled();
    }
    int64 Cost=0;
    TFunction<bool(int64)> Apply;
    TFunction<void()> Cancel;
    TSharedPtr<SEditableTextBox> Input;
    TSharedPtr<STextBlock> Error;
};
