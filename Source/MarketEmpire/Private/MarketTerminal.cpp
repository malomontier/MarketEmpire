#include "MarketTerminal.h"
#include "MarketGameMode.h"
#include "MarketProductData.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"

namespace
{
const FLinearColor Navy(.024f,.054f,.106f), Blue(.052f,.13f,.24f), Light(.81f,.86f,.91f), White(.95f,.97f,.99f);
const FLinearColor Yellow(1.f,.67f,.06f), TerminalInk(.016f,.031f,.06f), Fog(.34f,.45f,.56f);
FText Tx(const TCHAR* C){return FText::FromString(C);}
FText Tx(const FString& S){return FText::FromString(S);}
FString FormatTerminalMoney(int64 V){return FString::Printf(TEXT("%lld,%02lld \u20AC"),V/100,V%100);}
TSharedRef<STextBlock> Label(FText T,int32 Size=13,FLinearColor Color=TerminalInk,bool bBold=false)
{
    return SNew(STextBlock).Text(T).Font(FCoreStyle::GetDefaultFontStyle(bBold?TEXT("Bold"):TEXT("Regular"),Size)).ColorAndOpacity(Color);
}
TSharedRef<SBorder> Surface(FLinearColor Color,const TSharedRef<SWidget>& Content,FMargin Margin=FMargin(12.f))
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(Color).Padding(Margin)[Content];
}
TSharedRef<SButton> Action(const TCHAR* Text,FOnClicked Click,FLinearColor Color=Blue,FLinearColor TextColor=White)
{
    static const FButtonStyle Solid=FButtonStyle()
        .SetNormal(FSlateColorBrush(FLinearColor::White))
        .SetHovered(FSlateColorBrush(FLinearColor(.90f,.93f,.96f)))
        .SetPressed(FSlateColorBrush(FLinearColor(.75f,.79f,.84f)))
        .SetDisabled(FSlateColorBrush(FLinearColor(.43f,.46f,.49f)));
    return SNew(SButton).ButtonStyle(&Solid).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(9,6)).ButtonColorAndOpacity(Color).OnClicked(Click)
        [Label(Tx(Text),12,TextColor,true)];
}
const TCHAR* StorageName(Market::Storage S)
{
    return S==Market::Storage::Fridge?TEXT("R\u00E9frig\u00E9rateur"):S==Market::Storage::Freezer?TEXT("Cong\u00E9lateur"):TEXT("Rayon sec");
}
class SProductMark final : public SImage
{
    FSlateBrush Brush;
    TStrongObjectPtr<UTexture2D> Texture;
public:
    SLATE_BEGIN_ARGS(SProductMark){} SLATE_ARGUMENT(const TCHAR*,Asset) SLATE_END_ARGS()
    void Construct(const FArguments& A)
    {
        const FString Name=A._Asset;
        const FString Path=FString::Printf(TEXT("/Game/MarketEmpire/Art/Reassort/%s.%s"),*Name,*Name);
        Texture.Reset(LoadObject<UTexture2D>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet));
        Brush.SetResourceObject(Texture.Get()); Brush.ImageSize=FVector2D(103,46);
        SImage::Construct(SImage::FArguments().Image(Texture.IsValid()?&Brush:FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))));
    }
};
const TCHAR* Picture(Market::Product P)
{
    const TCHAR* Pics[]={TEXT("T_ME_Cereales_BaseColor"),TEXT("T_Archive_Cola_Imprime"),TEXT("T_Archive_Orange_Imprime"),TEXT("T_Archive_CitronVert_Imprime"),
       TEXT("T_ME_EauSourceV2_Label"),TEXT("T_Archive_ThePeche_Imprime"),TEXT("T_Archive_EauMinerale_Imprime"),TEXT("T_ME_EauSourcePack_Film"),TEXT("T_Archive_MineralePack_Film")};
    return Pics[Market::Index(P)];
}
}

void SMarketTerminal::Construct(const FArguments& Args)
{
    Shop=Args._Shop; Close=Args._Close;
    auto Nav=[this](bool bValue)
    {
        return FOnClicked::CreateLambda([this,bValue](){ bLicenses=bValue; RebuildCatalog(); return FReply::Handled(); });
    };
    ChildSlot
    [
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(FLinearColor(.005,.009,.015,.42))
        .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [
                SNew(SBox).WidthOverride(1170).HeightOverride(680)
                [
                    Surface(Navy,SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().FillWidth(1).Padding(4,4,0,9)[Label(Tx(TEXT("MARKET EMPIRE  /  TERMINAL")),22,Yellow,true)]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[SNew(STextBlock).Text(this,&SMarketTerminal::Time).ColorAndOpacity(White)]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[SNew(STextBlock).Text(this,&SMarketTerminal::Level).ColorAndOpacity(White)]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[SNew(STextBlock).Text(this,&SMarketTerminal::Balance).ColorAndOpacity(Yellow)]
                        +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("X"),FOnClicked::CreateSP(this,&SMarketTerminal::CloseNow),FLinearColor(.54,.075,.075))]
                    ]
                    +SVerticalBox::Slot().FillHeight(1)
                    [
                        Surface(Light,SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)
                        [
                            SNew(SBox).WidthOverride(140)
                            [
                                SNew(SVerticalBox)
                                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)[Action(TEXT("MARCH\u00C9"),Nav(false))]
                                +SVerticalBox::Slot().AutoHeight()[Action(TEXT("LICENCES"),Nav(true))]
                                +SVerticalBox::Slot().FillHeight(1)[SNew(SBox)]
                                +SVerticalBox::Slot().AutoHeight()[Label(Tx(TEXT("\u00C9chap : quitter")),11,Fog)]
                            ]
                        ]
                        +SHorizontalBox::Slot().FillWidth(1)
                        [
                            SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)
                            [
                                SNew(SHorizontalBox)
                                +SHorizontalBox::Slot().FillWidth(1)[SNew(SSearchBox).HintText(Tx(TEXT("Rechercher un produit"))).OnTextChanged_Lambda([this](const FText& T){Query=T.ToString();RebuildCatalog();})]
                                +SHorizontalBox::Slot().AutoWidth().Padding(5,0)[Action(TEXT("Tout"),FOnClicked::CreateLambda([this](){Filter=-1;RebuildCatalog();return FReply::Handled();}))]
                                +SHorizontalBox::Slot().AutoWidth().Padding(3,0)[Action(TEXT("Sec"),FOnClicked::CreateLambda([this](){Filter=int32(Market::Storage::Shelf);RebuildCatalog();return FReply::Handled();}))]
                                +SHorizontalBox::Slot().AutoWidth().Padding(3,0)[Action(TEXT("Frais"),FOnClicked::CreateLambda([this](){Filter=int32(Market::Storage::Fridge);RebuildCatalog();return FReply::Handled();}))]
                                +SHorizontalBox::Slot().AutoWidth().Padding(3,0)[Action(TEXT("Surgel\u00E9"),FOnClicked::CreateLambda([this](){Filter=int32(Market::Storage::Freezer);RebuildCatalog();return FReply::Handled();}))]
                            ]
                            +SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Catalog,SVerticalBox)]]
                        ]
                        +SHorizontalBox::Slot().AutoWidth().Padding(10,0,0,0)
                        [
                            SNew(SBox).WidthOverride(258)[Surface(White,SAssignNew(Cart,SVerticalBox))]
                        ])
                    ]
                    +SVerticalBox::Slot().AutoHeight().Padding(2,7,0,0)
                    [SNew(STextBlock).Text(this,&SMarketTerminal::Notice).ColorAndOpacity(White)])
                ]
            ]
        ]
    ];
    RebuildCatalog(); RebuildCart();
}
FReply SMarketTerminal::CloseNow(){Close.ExecuteIfBound();return FReply::Handled();}
FReply SMarketTerminal::OnPreviewKeyDown(const FGeometry& G,const FKeyEvent& K)
{
    if(K.GetKey()==EKeys::Escape) return CloseNow();
    return SCompoundWidget::OnPreviewKeyDown(G,K);
}
FText SMarketTerminal::Balance() const { return Shop.IsValid()?Tx(FormatTerminalMoney(Shop->Economy().Get().Cash)):FText::GetEmpty(); }
FText SMarketTerminal::Time() const { return Shop.IsValid()?Shop->TerminalClock():FText::GetEmpty(); }
FText SMarketTerminal::Level() const { return Shop.IsValid()?Tx(FString::Printf(TEXT("NIVEAU %lld"),Shop->Economy().ShopLevel())):FText::GetEmpty(); }
FText SMarketTerminal::Notice() const { return Tx(Status.IsEmpty()?TEXT("March\u00E9 du magasin  /  Livraison sur la palette ext\u00E9rieure"):Status); }

void SMarketTerminal::RebuildCatalog()
{
    if(!Catalog || !Shop.IsValid()) return;
    Catalog->ClearChildren();
    const auto& L=Shop->Economy();
    if(bLicenses)
    {
        const bool bOwned=L.Get().ExpansionLicense;
        const bool bLevel=L.ShopLevel()>=Market::Ledger::ExpansionLevel;
        const bool bCash=L.Get().Cash>=Market::Ledger::ExpansionPrice;
        const TCHAR* State=bOwned?TEXT("Poss\u00E9d\u00E9e"):!bLevel?TEXT("Niveau 2 requis"):!bCash?TEXT("Fonds insuffisants"):TEXT("Acheter la licence");
        auto Licence=Action(State,FOnClicked::CreateSP(this,&SMarketTerminal::BuyLicense),bOwned?Fog:Blue);
        Licence->SetEnabled(!bOwned && bLevel && bCash);
        auto Sheet=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Label(Tx(TEXT("LICENCE PRODUITS II  /  BOISSONS")),23,TerminalInk,true)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)[Label(Tx(FString::Printf(TEXT("Niveau 2   %s"),*FormatTerminalMoney(Market::Ledger::ExpansionPrice))))];
        for(auto P:Market::Catalog) if(Market::Index(P)>2)
        {
            const auto Def=Market::Definition(P);
            Sheet->AddSlot().AutoHeight().Padding(0,4)
            [Label(Tx(FString::Printf(TEXT("%s  /  %s"),Def.Name,StorageName(Def.StorageType))))];
        }
        Sheet->AddSlot().AutoHeight().Padding(0,16,0,0)[Licence];
        Catalog->AddSlot().AutoHeight()[Surface(White,Sheet)];
        return;
    }
    TSharedPtr<SHorizontalBox> Row;
    int32 Count=0;
    for(auto P:Market::Catalog)
    {
        const auto Def=Market::Definition(P);
        if((Filter>=0 && Filter!=int32(Def.StorageType)) || (!Query.IsEmpty() && !FString(Def.Name).Contains(Query))) continue;
        if(Count%3==0)
        {
            Row=SNew(SHorizontalBox);
            Catalog->AddSlot().AutoHeight().Padding(0,0,0,6)[Row.ToSharedRef()];
        }
        ++Count;
        const bool bUnlocked=L.Unlocked(P);
        const auto I=Market::Index(P);
        auto Controls=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("-"),FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,-1),Fog)]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
              [SNew(STextBlock).Text_Lambda([this,I](){return Tx(FString::Printf(TEXT("%lld"),Basket[I]));}).ColorAndOpacity(TerminalInk)]
            +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("+ Ajouter"),FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,1))];
        if(!bUnlocked)
        {
            Controls=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)
                [Action(TEXT("LICENCE II REQUISE"),FOnClicked::CreateLambda([this](){bLicenses=true;RebuildCatalog();return FReply::Handled();}),Fog)];
        }
        Row->AddSlot().FillWidth(1).Padding(0,0,6,0)
        [
            Surface(bUnlocked?White:FLinearColor(.65f,.7f,.76f),SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Label(Tx(Def.Name),13,TerminalInk,true)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3)[Label(Tx(FString::Printf(TEXT("Carton : %lld  /  %s"),L.CartonCapacity(P),StorageName(Def.StorageType))),10,Fog)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).WidthOverride(103).HeightOverride(46)[SNew(SProductMark).Asset(Picture(P))]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4)[Label(Tx(FString::Printf(TEXT("%s / carton   %s / u."),*FormatTerminalMoney(L.OrderCost(P)),*FormatTerminalMoney(L.UnitCost(P)))),10,TerminalInk,true)]
            +SVerticalBox::Slot().AutoHeight()[Controls],FMargin(8))
        ];
    }
    if(!Count) Catalog->AddSlot().AutoHeight()[Label(Tx(TEXT("Aucune r\u00E9f\u00E9rence ne correspond.")))];
    else if(Count%3) for(int32 I=Count%3;I<3;++I) Row->AddSlot().FillWidth(1)[SNew(SBox)];
}

FReply SMarketTerminal::Change(Market::Product P,int32 Delta)
{
    if(!Shop.IsValid() || !Shop->Economy().Unlocked(P)) return FReply::Handled();
    auto& Quantity=Basket[Market::Index(P)];
    int64 N=0; for(auto Each:Basket) N+=Each;
    if(Delta>0 && N>=int64(Market::BatchLimit)) Status=TEXT("Limite : 10 cartons par commande.");
    else { Quantity=FMath::Max<int64>(0,Quantity+Delta); Status.Reset(); }
    RebuildCart();
    return FReply::Handled();
}
FReply SMarketTerminal::Submit()
{
    if(Shop.IsValid())
    {
        int64 Count=0; for(auto Each:Basket) Count+=Each;
        if(!Count) return FReply::Handled();
        if(Shop->SubmitTerminalOrder(Basket)) Basket={};
        Status=Shop->Message();
        RebuildCart(); if(bLicenses) RebuildCatalog();
    }
    return FReply::Handled();
}
FReply SMarketTerminal::BuyLicense()
{
    if(Shop.IsValid()){Shop->PurchaseProductLicense();Status=Shop->Message();RebuildCatalog();RebuildCart();}
    return FReply::Handled();
}
void SMarketTerminal::RebuildCart()
{
    if(!Cart || !Shop.IsValid()) return;
    Cart->ClearChildren();
    const auto& L=Shop->Economy();
    int64 N=0, Subtotal=0;
    const auto Fee=Shop->DeliveryFeePerCarton();
    const auto Quote=L.QuoteBatch(Basket,Fee,N,Subtotal);
    const int64 Shipping=N*Fee;
    Cart->AddSlot().AutoHeight().Padding(0,0,0,8)[Label(Tx(TEXT("VOTRE PANIER")),20,TerminalInk,true)];
    auto Lines=SNew(SVerticalBox);
    for(auto P:Market::Catalog)
    {
        const auto Count=Basket[Market::Index(P)];
        if(!Count) continue;
        Lines->AddSlot().AutoHeight().Padding(0,0,0,6)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Tx(FString::Printf(TEXT("%lld x %s"),Count,Market::Definition(P).Name)),10)]
            +SHorizontalBox::Slot().AutoWidth()[Action(TEXT("-"),FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,-1),Fog)]
            +SHorizontalBox::Slot().AutoWidth().Padding(3,0,0,0)[Action(TEXT("+"),FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,1))]
        ];
    }
    if(!N) Lines->AddSlot().AutoHeight()[Label(Tx(TEXT("Aucun carton pour le moment.")),11,Fog)];
    Cart->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Lines]];
    Cart->AddSlot().AutoHeight().Padding(0,7,0,3)[Label(Tx(FString::Printf(TEXT("Sous-total : %s"),*FormatTerminalMoney(Subtotal))))];
    Cart->AddSlot().AutoHeight().Padding(0,3)[Label(Tx(FString::Printf(TEXT("Livraison : %s"),*FormatTerminalMoney(Shipping))))];
    Cart->AddSlot().AutoHeight().Padding(0,4)[Label(Tx(FString::Printf(TEXT("Total : %s"),*FormatTerminalMoney(Subtotal+Shipping))),19,TerminalInk,true)];
    Cart->AddSlot().AutoHeight().Padding(0,4)[Label(Tx(FString::Printf(TEXT("%lld / 10 cartons  |  %d places libres"),N,int32(Market::DeliveryLimit-L.PendingCartons()))),11,Fog)];
    Cart->AddSlot().AutoHeight().Padding(0,2,0,8)[SNew(SProgressBar).Percent(float(N)/10.f).FillColorAndOpacity(Yellow)];
    if(Quote==Market::Result::DeliveryWaiting || Quote==Market::Result::InsufficientFunds)
        Cart->AddSlot().AutoHeight().Padding(0,3)
            [Label(Tx(Quote==Market::Result::DeliveryWaiting?TEXT("Palette trop pleine pour ce panier."):TEXT("Solde insuffisant.")),11,FLinearColor(.6,.05,.05),true)];
    auto Order=Action(TEXT("PASSER COMMANDE"),FOnClicked::CreateSP(this,&SMarketTerminal::Submit),Yellow,TerminalInk);
    Order->SetEnabled(Quote==Market::Result::Ok);
    Cart->AddSlot().AutoHeight()[Order];
}

