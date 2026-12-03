#include "MarketTerminal.h"
#include "MarketTerminalStyle.h"
#include "MarketTerminalArt.h"
#include "MarketFurnitureKind.h"
#include "MarketFurnitureSpec.h"
#include "MarketGameMode.h"
#include "EngineUtils.h"
#include "Widgets/SOverlay.h"

namespace
{
FString SearchKey(FString S)
{
    S=S.ToLower().TrimStartAndEnd();
    S.ReplaceInline(TEXT("é"),TEXT("e")); S.ReplaceInline(TEXT("è"),TEXT("e")); S.ReplaceInline(TEXT("ê"),TEXT("e"));
    S.ReplaceInline(TEXT("à"),TEXT("a")); S.ReplaceInline(TEXT("î"),TEXT("i")); S.ReplaceInline(TEXT("ô"),TEXT("o"));
    S.ReplaceInline(TEXT("ç"),TEXT("c"));
    return S;
}
TSharedRef<SWidget> QuantityControls(FName Minus,FName Count,FName Plus,TAttribute<FText> Amount,FOnClicked Decrease,FOnClicked Increase)
{
    using namespace MarketTerminalUI;
    return SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[WordButton(Minus,Tx(TEXT("−")),Decrease,Field,Paper,FMargin(8,5))]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).HAlign(HAlign_Center)
        [SNew(SBox).WidthOverride(27).HAlign(HAlign_Center)[SNew(STextBlock).Tag(Count).Text(Amount).Font(Font(12,TEXT("Mono"))).ColorAndOpacity(Paper)]]
        +SHorizontalBox::Slot().AutoWidth()[WordButton(Plus,Tx(TEXT("+")),Increase,Field,Paper,FMargin(8,5))];
}
FName FurnitureId(const TCHAR* What,Market::Furniture Kind)
{
    return FName(*FString::Printf(TEXT("Terminal.Furniture.%s.%d"),What,int(Kind)));
}
}
void SMarketTerminal::RebuildCatalog()
{
    using namespace MarketTerminalUI;
    if(!Catalog.IsValid() || !Shop.IsValid()) return;
    Catalog->ClearChildren();
    if(App==EApp::Management)
    {
        Catalog->AddSlot().AutoHeight().Padding(0,0,6,10)[LicenseCard(false)];
        Catalog->AddSlot().AutoHeight().Padding(0,0,6,10)[LicenseCard(true)];
        const auto& Ledger=Shop->Economy();
        const FString Summary=FString::Printf(TEXT("%lld XP magasin · Réputation %lld/100 · %d en poste"),
            Ledger.Get().CheckoutReceipts,Ledger.Get().Reputation,Shop->CashierCount());
        auto Recruit=WordButton(TEXT("Terminal.Cashier.Recruit"),Tx(TEXT("Recruter un caissier")),
            FOnClicked::CreateLambda([this]()
            {
                if(Shop.IsValid())
                {
                    const bool Hired=Shop->HireCashier();
                    SetStatus(Shop->Message(),!Hired);
                    RebuildCatalog();
                }
                return FReply::Handled();
            }),Field,Paper);
        Recruit->SetEnabled(Ledger.CashierUnlocked());
        Catalog->AddSlot().AutoHeight().Padding(0,0,6,10)
        [Panel(Card,SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Text(Tx(TEXT("Personnel de caisse")),19,Paper,TEXT("Bold"))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,5)[Text(Tx(Summary),13,Paper)]
            +SVerticalBox::Slot().AutoHeight()[Text(Tx(TEXT("Recrutement au niveau 2 après cinq tickets encaissés. Une caisse libre par employé.")),12,Muted)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Recruit],FMargin(15))];
        return;
    }
    if(Section==ESection::Furniture) {Catalog->AddSlot().AutoHeight()[FurnitureView()];return;}
    Selected.Reset();
    const FString Needle=SearchKey(Query);
    TSharedPtr<SHorizontalBox> Row;
    int32 Count=0;
    for(const auto P:Market::Catalog)
    {
        const auto Def=Market::Definition(P);
        if(Filter!=INDEX_NONE && Filter!=int32(Def.StorageType)) continue;
        if(!Needle.IsEmpty() && !SearchKey(FString(Def.Name)).Contains(Needle)) continue;
        if(Count%3==0)
        {
            Row=SNew(SHorizontalBox);
            Catalog->AddSlot().AutoHeight().Padding(0,0,0,9)[Row.ToSharedRef()];
        }
        if(!Selected.IsSet() && Shop->Economy().Unlocked(P)) Selected=P;
        Row->AddSlot().FillWidth(1).Padding(0,0,9,0)[ProductCard(P)];
        ++Count;
    }
    if(Count==0)
        Catalog->AddSlot().AutoHeight().Padding(0,12)[Text(Tx(TEXT("Aucun produit ne correspond à la recherche.")),15,Muted)];
    else if(Count%3)
        for(int32 I=Count%3;I<3;++I) Row->AddSlot().FillWidth(1)[SNew(SBox)];
}

TSharedRef<SWidget> SMarketTerminal::ProductCard(Market::Product P)
{
    using namespace MarketTerminalUI;
    const auto& L=Shop->Economy();
    const auto Def=Market::Definition(P);
    const auto I=Market::Index(P);
    const bool Locked=!L.Unlocked(P);
    const FString Pack=Market::IsSixPack(P)?TEXT("Pack ×6"):FString::Printf(TEXT("×%lld"),L.CartonCapacity(P));
    const auto MarketValue=L.ReferencePrice(P), Base=L.DefaultPrice(P);
    const auto Difference=MarketValue-Base;
    FString Trend=FString::Printf(TEXT("%+.1f %%"),100.*double(Difference)/FMath::Max<double>(1.,double(Base)));
    Trend.ReplaceInline(TEXT("."),TEXT(","));
    const FLinearColor Signal=Difference>0?Green:Difference<0?Red:Muted;
    auto Image=SNew(SOverlay)
        +SOverlay::Slot()[Flat(Locked?FLinearColor(FColor(29,38,50)):FLinearColor(FColor(43,48,57)),SNew(SBox).HeightOverride(96)
            [SNew(SMarketTerminalArt).Product(P).Locked(Locked)])]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(7)
        [Panel(Ink,Text(Tx(Pack),10,Paper,TEXT("Mono")),FMargin(6,2))];
    if(Locked) Image->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(7)
        [Panel(Ink,IconText(ESymbol::Lock,Tx(L.ShopLevel()<Market::Ledger::ExpansionLevel?TEXT("Niveau 2 requis"):TEXT("Licence II requise")),10,Ice),FMargin(5,2))];
    auto Body=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Image]
        +SVerticalBox::Slot().AutoHeight().Padding(10,8,10,1)[Text(Tx(Def.Name),14,Paper,TEXT("Bold"))]
        +SVerticalBox::Slot().AutoHeight().Padding(10,0,10,5)[IconText(ThermalIcon(Def.StorageType),Tx(ThermalName(Def.StorageType)),11,Muted)];
    auto MarketLine=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Tx(FString::Printf(TEXT("Marché  %s"),*Euros(MarketValue))),11,Muted)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(Tx(Trend),11,Signal,TEXT("Mono"))];
    MarketLine->SetToolTipText(Tx(FString::Printf(TEXT("Écart du prix du marché par rapport au tarif de référence de %s."),*Euros(Base))));
    Body->AddSlot().AutoHeight().Padding(10,0,10,2)[MarketLine];
    auto Cost=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1)[Text(Tx(FString::Printf(TEXT("Unité  %s"),*Euros(L.UnitCost(P)))),11,Muted)]
        +SHorizontalBox::Slot().AutoWidth()[Text(Tx(Euros(L.OrderCost(P))+TEXT(" / carton")),12,Paper,TEXT("Mono"))];
    Body->AddSlot().AutoHeight().Padding(10,0,10,7)[Cost];
    if(Locked)
        Body->AddSlot().AutoHeight().Padding(8,0,8,8)
            [WordButton(Id(TEXT("License"),P),Tx(TEXT("Voir la licence II")),FOnClicked::CreateSP(this,&SMarketTerminal::OpenApp,EApp::Management),Raised,Ice)];
    else
    {
        auto Qty=QuantityControls(Id(TEXT("QtyMinus"),P),Id(TEXT("Quantity"),P),Id(TEXT("QtyPlus"),P),
            TAttribute<FText>::CreateLambda([this,I](){return Tx(FString::FromInt(int32(Requested[I])));}),
            FOnClicked::CreateSP(this,&SMarketTerminal::AdjustRequested,P,-1),FOnClicked::CreateSP(this,&SMarketTerminal::AdjustRequested,P,1));
        auto Add=WordButton(Id(TEXT("Add"),P),TAttribute<FText>::CreateLambda([this,P,I]()
            {return Tx(FString(TEXT("Ajouter  "))+Euros(Requested[I]*Shop->Economy().OrderCost(P)));}),
            FOnClicked::CreateSP(this,&SMarketTerminal::AddSelected,P),Gold,Ink,FMargin(6,5));
        Body->AddSlot().AutoHeight().Padding(8,0,8,8)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Qty]
            +SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Add]];
    }
    auto Frame=Panel(Card,Body,FMargin(1));
    Frame->SetTag(Id(TEXT("Card"),P));
    Frame->SetOnMouseMove(FPointerEventHandler::CreateLambda([this,P](const FGeometry&,const FPointerEvent&){Selected=P;return FReply::Unhandled();}));
    return Frame;
}

TSharedRef<SWidget> SMarketTerminal::LicenseCard(bool Expansion)
{
    using namespace MarketTerminalUI;
    const auto& L=Shop->Economy();
    const int64 LevelNeeded=Expansion?Market::Ledger::ExpansionLevel:1;
    const bool Owned=!Expansion || L.Get().ExpansionLicense;
    const bool AtLevel=L.ShopLevel()>=LevelNeeded;
    const bool HasFunds=L.Get().Cash>=Market::Ledger::ExpansionPrice;
    const TCHAR* State=Owned?TEXT("Possédée"):!AtLevel?TEXT("Niveau 2 requis"):!HasFunds?TEXT("Fonds insuffisants"):TEXT("Disponible");
    auto Header=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1)[Text(Tx(Expansion?TEXT("Licence II · Boissons"):TEXT("Licence I · Épicerie de départ")),19,Paper,TEXT("Bold"))]
        +SHorizontalBox::Slot().AutoWidth()[Panel(Field,Text(Tx(State),12,Owned?Green:!AtLevel?Muted:!HasFunds?Red:Gold),FMargin(8,3))];
    auto Body=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Header]
        +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,10)
        [Text(Tx(Expansion?FString::Printf(TEXT("Niveau %lld  ·  Coût d’acquisition  %s"),LevelNeeded,*Euros(Market::Ledger::ExpansionPrice)):FString(TEXT("Niveau 1  ·  Incluse à l’ouverture"))),12,Muted)];
    TSharedPtr<SHorizontalBox> Row;
    int32 Count=0;
    for(auto P:Market::Catalog)
    {
        if((Market::Index(P)>2)!=Expansion) continue;
        if(Count%3==0)
        {
            Row=SNew(SHorizontalBox);
            Body->AddSlot().AutoHeight().Padding(0,0,0,5)[Row.ToSharedRef()];
        }
        ++Count;
        const auto Def=Market::Definition(P);
        Row->AddSlot().FillWidth(1).Padding(0,0,7,0)
        [Panel(Raised,SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(46).HeightOverride(47)[SNew(SMarketTerminalArt).Product(P).Locked(!AtLevel)]]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(7,0,1,0)[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[Text(Tx(Def.Name),12,Paper,TEXT("Bold"))]
                +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)[IconText(ThermalIcon(Def.StorageType),Tx(ThermalName(Def.StorageType)),10,Muted)]],FMargin(6,2))];
    }
    if(Expansion)
    {
        const bool Buyable=!Owned && AtLevel && HasFunds;
        const FString Caption=Owned?TEXT("Licence acquise"):!AtLevel?TEXT("Niveau 2 requis"):!HasFunds?TEXT("Solde insuffisant"):
            FString(TEXT("Acquérir la licence  "))+Euros(Market::Ledger::ExpansionPrice);
        auto Buy=WordButton(TEXT("Terminal.License.Buy"),Tx(Caption),FOnClicked::CreateSP(this,&SMarketTerminal::BuyLicense),
            Buyable?Gold:Field,Buyable?Ink:!AtLevel?Muted:!Owned?Red:Paper);
        Buy->SetEnabled(Buyable);
        Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,5,7,0)[Buy];
    }
    return Panel(Card,Body,FMargin(15));
}
TSharedRef<SWidget> SMarketTerminal::FurnitureView()
{
    using namespace MarketTerminalUI;
    auto Gallery=SNew(SVerticalBox);
    TSharedPtr<SHorizontalBox> Cards;
    for(auto Kind:Market::FurnitureCatalog)
    {
        const auto I=int32(Kind);
        if(I%3==0)
        {
            Cards=SNew(SHorizontalBox);
            Gallery->AddSlot().AutoHeight().Padding(0,0,0,10)[Cards.ToSharedRef()];
        }
        const auto Storage=static_cast<Market::Storage>(I);
        int32 Installed=0, Packed=0;
        for(TActorIterator<AMarketFixture> It(Shop->GetWorld());It;++It)
        {
            const auto Type=MarketFurnitureKind::For(It->Station());
            if(Type.IsSet() && *Type==Kind)
            {
                if(Shop->IsDeliveryFurniture(**It)) continue;
                ++Installed;if(It->IsFurniturePacked()) ++Packed;
            }
        }
        auto Qty=QuantityControls(FurnitureId(TEXT("QtyMinus"),Kind),FurnitureId(TEXT("Quantity"),Kind),FurnitureId(TEXT("QtyPlus"),Kind),
            TAttribute<FText>::CreateLambda([this,I](){return Tx(FString::FromInt(int32(FurnitureRequested[I])));}),
            FOnClicked::CreateSP(this,&SMarketTerminal::AdjustFurniture,Kind,-1),FOnClicked::CreateSP(this,&SMarketTerminal::AdjustFurniture,Kind,1));
        auto Add=WordButton(FurnitureId(TEXT("Add"),Kind),TAttribute<FText>::CreateLambda([this,Kind,I]()
            {return Tx(FString(TEXT("Ajouter  "))+Euros(FurnitureRequested[I]*Market::FurniturePrice(Kind)));}),
            FOnClicked::CreateSP(this,&SMarketTerminal::AddFurniture,Kind),Gold,Ink,FMargin(6,5));
        const ESymbol Icon=Kind==Market::Furniture::Checkout?ESymbol::Checkout:Kind==Market::Furniture::ReserveRack?ESymbol::ReserveRack:ThermalIcon(Storage);
        const FString Capacity=Kind==Market::Furniture::Checkout?FString(TEXT("Surface de vente  ·  1 poste de caisse")):
            Kind==Market::Furniture::ReserveRack?FString::Printf(TEXT("Réserve  ·  %d piles de cartons"),Market::ReserveBays):
            FString::Printf(TEXT("Surface de vente  ·  %d niveaux × %d emplacements"),Market::Decks,Market::Lanes);
        auto Content=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Flat(Raised,SNew(SBox).HeightOverride(108).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [Symbol(Icon,Ice,75)])]
            +SVerticalBox::Slot().AutoHeight().Padding(10,10)[Text(Tx(Market::FurnitureDefinition(Kind).Name),16,Paper,TEXT("Bold"))]
            +SVerticalBox::Slot().AutoHeight().Padding(10,0,10,4)[Text(Tx(Capacity),12,Muted)]
            +SVerticalBox::Slot().AutoHeight().Padding(10,0,10,4)[Text(Tx(FString::Printf(TEXT("En magasin  %d   ·   Emballés  %d"),Installed-Packed,Packed)),12,Muted)]
            +SVerticalBox::Slot().AutoHeight().Padding(10,4,10,9)[Text(Tx(Euros(Market::FurniturePrice(Kind))+TEXT(" / meuble")),14,Paper,TEXT("Mono"))]
            +SVerticalBox::Slot().AutoHeight().Padding(8,0,8,8)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Qty]+SHorizontalBox::Slot().FillWidth(1).Padding(6,0,0,0)[Add]];
        auto Frame=Panel(Card,Content,FMargin(1));
        Frame->SetOnMouseMove(FPointerEventHandler::CreateLambda([this,Kind](const FGeometry&,const FPointerEvent&){SelectedFurniture=Kind;return FReply::Unhandled();}));
        Cards->AddSlot().FillWidth(1).Padding(0,0,9,0)[Frame];
    }
    Cards->AddSlot().FillWidth(1)[SNew(SBox)];
    return Gallery;
}
