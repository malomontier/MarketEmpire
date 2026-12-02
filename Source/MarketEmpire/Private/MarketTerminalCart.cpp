#include "MarketTerminal.h"
#include "MarketTerminalStyle.h"
#include "MarketFurnitureSpec.h"
#include "MarketGameMode.h"
#include "Widgets/Layout/SScrollBox.h"

namespace
{
FName CartId(const FString& Prefix,const TCHAR* Control,int Index)
{
    return FName(*FString::Printf(TEXT("Terminal.Cart.%s%s.%d"),*Prefix,Control,Index));
}
const TCHAR* QuoteError(Market::Result Why)
{
    switch(Why)
    {
        case Market::Result::InsufficientFunds: return TEXT("Solde insuffisant pour cette commande.");
        case Market::Result::DeliveryWaiting: return TEXT("La palette ne dispose pas d’assez de places libres.");
        case Market::Result::LimitReached: return TEXT("Dix emplacements maximum par commande.");
        case Market::Result::LicenseLocked: return TEXT("Une licence est requise pour cet article.");
        case Market::Result::NoDelivery: return TEXT("Ajoutez un article au panier.");
        default: return TEXT("Commande indisponible.");
    }
}
}
int64 SMarketTerminal::CountCartons() const
{
    int64 Count=0;
    for(const auto N:Basket) Count+=N;
    for(const auto N:FurnitureBasket) Count+=N;
    return Count;
}
FReply SMarketTerminal::AdjustRequested(Market::Product P,int32 Delta)
{
    Selected=P;
    auto& Q=Requested[Market::Index(P)];
    Q=FMath::Clamp<int64>(Q+Delta,1,int64(Market::BatchLimit));
    return FReply::Handled();
}
FReply SMarketTerminal::AdjustFurniture(Market::Furniture Kind,int32 Delta)
{
    SelectedFurniture=Kind;
    auto& Q=FurnitureRequested[int32(Kind)];
    Q=FMath::Clamp<int64>(Q+Delta,1,int64(Market::BatchLimit));
    return FReply::Handled();
}
FReply SMarketTerminal::AddSelected(Market::Product P)
{
    Selected=P;
    return Change(P,int32(Requested[Market::Index(P)]));
}
FReply SMarketTerminal::AddFurniture(Market::Furniture Kind)
{
    SelectedFurniture=Kind;
    return ChangeFurniture(Kind,int32(FurnitureRequested[int32(Kind)]));
}
FReply SMarketTerminal::Change(Market::Product P,int32 Delta)
{
    if(!Shop.IsValid() || !Shop->Economy().Unlocked(P)) return FReply::Handled();
    return ChangeQuantity(Basket[Market::Index(P)],Delta);
}
FReply SMarketTerminal::ChangeFurniture(Market::Furniture Kind,int32 Delta)
{
    return ChangeQuantity(FurnitureBasket[int32(Kind)],Delta);
}
FReply SMarketTerminal::ChangeQuantity(int64& Line,int32 Delta)
{
    if(CountCartons()+Delta>int64(Market::BatchLimit))
        SetStatus(QuoteError(Market::Result::LimitReached),true);
    else
    {
        Line=FMath::Max<int64>(0,Line+Delta);
        Status.Reset();
        if(Delta>0) bCartOpen=true;
    }
    RebuildCart();
    return FReply::Handled();
}
FReply SMarketTerminal::Submit()
{
    if(!Shop.IsValid()) return FReply::Handled();
    int64 N=0, Subtotal=0;
    const auto Check=Shop->Economy().QuoteBatch(Basket,FurnitureBasket,Shop->DeliveryFeePerCarton(),N,Subtotal);
    if(Check!=Market::Result::Ok)
    {
        SetStatus(QuoteError(Check),true);
        return FReply::Handled();
    }
    if(Shop->SubmitTerminalOrder(Basket,FurnitureBasket))
    {
        Basket={}; FurnitureBasket={};
        SetStatus(Shop->Message());
        RebuildCatalog();
    }
    else SetStatus(Shop->Message(),true);
    RebuildCart();
    return FReply::Handled();
}
FReply SMarketTerminal::BuyLicense()
{
    if(Shop.IsValid())
    {
        const bool Ok=Shop->PurchaseProductLicense();
        SetStatus(Shop->Message(),!Ok);
        RebuildCatalog(); RebuildCart();
    }
    return FReply::Handled();
}
void SMarketTerminal::RebuildCart()
{
    using namespace MarketTerminalUI;
    if(!Cart.IsValid() || !Shop.IsValid()) return;
    Cart->ClearChildren();
    const auto& L=Shop->Economy();
    const auto Fee=Shop->DeliveryFeePerCarton();
    int64 N=0, Subtotal=0;
    const auto Quote=L.QuoteBatch(Basket,FurnitureBasket,Fee,N,Subtotal);
    Cart->AddSlot().AutoHeight().Padding(0,0,0,4)
        [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Text(Tx(TEXT("Panier")),22,Paper,TEXT("Bold"))]
        +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Terminal.Cart.Collapse"),Symbol(ESymbol::Close,Muted,15),FOnClicked::CreateSP(this,&SMarketTerminal::ToggleCart),Field,FMargin(5))]];
    Cart->AddSlot().AutoHeight().Padding(0,3,0,5)[Text(Tx(FString::Printf(TEXT("%lld / %d emplacements"),N,int32(Market::BatchLimit))),13,Paper,TEXT("Mono"))];
    auto Meter=SNew(SHorizontalBox);
    for(int32 I=0;I<int32(Market::BatchLimit);++I)
        Meter->AddSlot().FillWidth(1).Padding(0,0,2,0)[SNew(SBox).HeightOverride(5)[Flat(I<N?Gold:Field,SNew(SBox))]];
    Cart->AddSlot().AutoHeight().Padding(0,0,0,12)[Meter];
    auto Lines=SNew(SVerticalBox);
    auto Line=[&](const FString& Name,int64 Count,int64 Cost,const FString& Prefix,int I,FOnClicked Minus,FOnClicked Plus,FOnClicked Remove)
    {
        if(!Count) return;
        auto Buttons=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[WordButton(CartId(Prefix,TEXT("Minus"),I),Tx(TEXT("−")),Minus,Field,Paper,FMargin(7,2))]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0)
                [SNew(STextBlock).Tag(CartId(Prefix,TEXT("Quantity"),I)).Text(FText::AsNumber(Count)).Font(Font(12,TEXT("Mono"))).ColorAndOpacity(Paper)]
            +SHorizontalBox::Slot().AutoWidth()[WordButton(CartId(Prefix,TEXT("Plus"),I),Tx(TEXT("+")),Plus,Field,Paper,FMargin(7,2))]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[Text(Tx(Euros(Count*Cost)),13,Paper,TEXT("Mono"))];
        auto Delete=Button(CartId(Prefix,TEXT("Remove"),I),Symbol(ESymbol::Remove,Muted,17),Remove,Card,FMargin(3));
        Delete->SetToolTipText(Tx(TEXT("Retirer la ligne")));
        auto Item=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Tx(Name),12,Paper,TEXT("Bold"))]
                +SHorizontalBox::Slot().AutoWidth()[Delete]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)[Buttons];
        Lines->AddSlot().AutoHeight().Padding(0,0,0,6)[Panel(Card,Item,FMargin(8))];
    };
    for(auto P:Market::Catalog)
    {
        const int I=int(Market::Index(P));
        Line(Market::Definition(P).Name,Basket[I],L.OrderCost(P),TEXT(""),I,FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,-1),
            FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,1),FOnClicked::CreateSP(this,&SMarketTerminal::Change,P,-int32(Basket[I])));
    }
    for(auto Kind:Market::FurnitureCatalog)
    {
        const int I=int(Kind);
        const TCHAR* Name=Market::FurnitureDefinition(Kind).Name;
        Line(Name,FurnitureBasket[I],Market::FurniturePrice(Kind),TEXT("Furniture."),I,
            FOnClicked::CreateSP(this,&SMarketTerminal::ChangeFurniture,Kind,-1),FOnClicked::CreateSP(this,&SMarketTerminal::ChangeFurniture,Kind,1),
            FOnClicked::CreateSP(this,&SMarketTerminal::ChangeFurniture,Kind,-int32(FurnitureBasket[I])));
    }
    if(!N) Lines->AddSlot().AutoHeight().Padding(0,10)[Text(Tx(TEXT("Votre panier est vide.")),14,Muted)];
    Cart->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Lines]];
    auto TotalRow=[&](const FString& Caption,int64 Amount,bool Grand)
    {
        Cart->AddSlot().AutoHeight().Padding(0,Grand?8:3,0,1)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Tx(Caption),Grand?15:12,Grand?Paper:Muted,Grand?TEXT("Bold"):TEXT("Regular"))]
            +SHorizontalBox::Slot().AutoWidth()[Text(Tx(Euros(Amount)),Grand?21:13,Grand?Gold:Paper,TEXT("Mono"))]];
    };
    TotalRow(TEXT("Sous-total"),Subtotal,false);
    TotalRow(FString::Printf(TEXT("Livraison  ·  %s / colis"),*Euros(Fee)),N*Fee,false);
    TotalRow(TEXT("Total TTC"),Subtotal+N*Fee,true);
    Cart->AddSlot().AutoHeight().Padding(0,4,0,9)[Text(Tx(FString::Printf(TEXT("Palette  ·  %d places libres"),int32(Market::DeliveryLimit-L.PendingParcels()))),11,Muted)];
    if(N && Quote!=Market::Result::Ok) Cart->AddSlot().AutoHeight().Padding(0,0,0,7)[Text(Tx(QuoteError(Quote)),12,Red)];
    auto SubmitButton=WordButton(TEXT("Terminal.Cart.Submit"),Tx(TEXT("Passer commande")),FOnClicked::CreateSP(this,&SMarketTerminal::Submit),
        Quote==Market::Result::Ok?Gold:Field,Quote==Market::Result::Ok?Ink:Muted,FMargin(9,10));
    SubmitButton->SetEnabled(Quote==Market::Result::Ok);
    Cart->AddSlot().AutoHeight()[SubmitButton];
}
