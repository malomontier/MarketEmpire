#include "MarketTerminal.h"
#include "MarketTerminalStyle.h"
#include "MarketGameMode.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"

namespace
{
const FSearchBoxStyle& SearchStyle()
{
    using namespace MarketTerminalUI;
    static const FSearchBoxStyle Style=[]
    {
        auto Search=FCoreStyle::Get().GetWidgetStyle<FSearchBoxStyle>(TEXT("SearchBox"));
        auto Box=Search.TextBoxStyle;
        Box.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Raised,4.f))
            .SetBackgroundImageHovered(FSlateRoundedBoxBrush(Field,4.f))
            .SetBackgroundImageFocused(FSlateRoundedBoxBrush(Field,4.f,Muted,1.f))
            .SetForegroundColor(Paper).SetFocusedForegroundColor(Paper);
        Search.SetTextBoxStyle(Box);
        return Search;
    }();
    return Style;
}
}
void SMarketTerminal::Construct(const FArguments& Args)
{
    using namespace MarketTerminalUI;
    Shop=Args._Shop; Close=Args._Close;
    Requested.fill(1);
    FurnitureRequested.fill(1);
    ChildSlot
    [
        SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(7.f).Padding(0)[SNew(SSpacer)]]
        +SOverlay::Slot()[Flat(FLinearColor(.005f,.007f,.010f,.34f),SNew(SSpacer))]
        +SOverlay::Slot().Padding(12)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(1392).HeightOverride(796)
                [
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().Padding(2,0,2,7)
                    [
                        Flat(FLinearColor(Ink.R,Ink.G,Ink.B,.91f),SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Symbol(ESymbol::Mark,Paper,27)]
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(11,0)[Text(Tx(TEXT("MARKET EMPIRE")),14,Paper,TEXT("Bold"))]
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[Text(TAttribute<FText>::CreateSP(this,&SMarketTerminal::Time),13,Paper,TEXT("Mono"))]
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[Text(TAttribute<FText>::CreateSP(this,&SMarketTerminal::Level),13,Paper,TEXT("Mono"))]
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0)[Text(TAttribute<FText>::CreateSP(this,&SMarketTerminal::Balance),17,Gold,TEXT("Mono"))],
                            FMargin(17,7))
                    ]
                    +SVerticalBox::Slot().FillHeight(1)
                    [
                        Flat(FLinearColor(Ink.R,Ink.G,Ink.B,.85f),SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(79)[Flat(Card,SAssignNew(Rail,SVerticalBox),FMargin(5,13))]]
                            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(Screen,SVerticalBox)])
                    ]
                    +SVerticalBox::Slot().AutoHeight().Padding(2,7,2,0)
                    [Flat(FLinearColor(Ink.R,Ink.G,Ink.B,.92f),SAssignNew(Taskbar,SVerticalBox),FMargin(12,5))]
                ]
            ]
        ]
        +SOverlay::Slot().Padding(12)
        [
            SNew(SImage).Visibility(EVisibility::HitTestInvisible)
            .Image(&FCoreStyle::Get().GetWidgetStyle<FWindowStyle>(TEXT("Window")).ChildBackgroundBrush)
            .ColorAndOpacity(FLinearColor(1.f,1.f,1.f,.032f))
        ]
    ];
    RebuildWindow();
}

void SMarketTerminal::RebuildWindow()
{
    using namespace MarketTerminalUI;
    if(!Screen.IsValid() || !Shop.IsValid()) return;
    Rail->ClearChildren(); Screen->ClearChildren(); Taskbar->ClearChildren();
    Search.Reset(); Catalog.Reset(); Cart.Reset(); Selected.Reset();
    auto AppButton=[this](EApp Next,ESymbol Icon,const TCHAR* Caption,FName ControlId)
    {
        const bool Active=App==Next;
        const auto Content=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Symbol(Icon,Active?Paper:Muted,24)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,4,0,0)[Text(Tx(Caption),10,Active?Paper:Muted)];
        auto B=Button(ControlId,Content,FOnClicked::CreateSP(this,&SMarketTerminal::OpenApp,Next),Active?Field:Card,FMargin(2,9));
        B->SetToolTipText(Tx(Caption));
        Rail->AddSlot().AutoHeight().Padding(0,2)[B];
    };
    AppButton(EApp::Desktop,ESymbol::Desktop,TEXT("Bureau"),TEXT("Terminal.Desktop"));
    AppButton(EApp::Market,ESymbol::Market,TEXT("Marché"),TEXT("Terminal.Market"));
    AppButton(EApp::Management,ESymbol::Management,TEXT("Gestion"),TEXT("Terminal.Management"));
    Rail->AddSlot().FillHeight(1)[SNew(SSpacer)];
    auto CloseButton=Button(TEXT("Terminal.Close"),Symbol(ESymbol::Close,Red,20),FOnClicked::CreateSP(this,&SMarketTerminal::CloseNow),Raised);
    CloseButton->SetToolTipText(Tx(TEXT("Quitter le terminal (Échap)")));
    auto Heading=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Tx(App==EApp::Market?TEXT("Marché"):App==EApp::Management?TEXT("Gestion"):TEXT("Bureau")),30,Paper,TEXT("Bold"))];
    if(App==EApp::Market)
    {
        auto CartButton=Button(TEXT("Terminal.Cart.Toggle"),IconText(ESymbol::Cart,TAttribute<FText>::CreateLambda([this]()
            {return Tx(FString::Printf(TEXT("Panier   %lld / %d"),CountCartons(),int32(Market::BatchLimit)));}),13,Paper),
            FOnClicked::CreateSP(this,&SMarketTerminal::ToggleCart),Field,FMargin(14,8));
        Heading->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[CartButton];
    }
    Heading->AddSlot().AutoWidth().VAlign(VAlign_Center)[CloseButton];
    Screen->AddSlot().AutoHeight().Padding(27,15,20,9)[Heading];
    const auto Tab=[&](FName ControlId,const TCHAR* Caption,bool Active,FOnClicked Click)
    {
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[WordButton(ControlId,Tx(Caption),Click,Active?Raised:Ink,Active?Paper:Muted,FMargin(15,6))]
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(2)[Flat(Active?Paper:FLinearColor::Transparent,SNew(SSpacer))]];
    };
    if(App==EApp::Desktop) Screen->AddSlot().FillHeight(1).Padding(27,20)[DesktopView()];
    else
    {
        auto Tabs=SNew(SHorizontalBox);
        if(App==EApp::Market)
        {
            Tabs->AddSlot().AutoWidth()[Tab(TEXT("Terminal.Products"),TEXT("Produits"),Section==ESection::Products,FOnClicked::CreateSP(this,&SMarketTerminal::OpenSection,ESection::Products))];
            Tabs->AddSlot().AutoWidth().Padding(5,0)[Tab(TEXT("Terminal.Furniture"),TEXT("Mobilier"),Section==ESection::Furniture,FOnClicked::CreateSP(this,&SMarketTerminal::OpenSection,ESection::Furniture))];
        }
        else Tabs->AddSlot().AutoWidth()[Tab(TEXT("Terminal.Licenses"),TEXT("Licences et personnel"),true,FOnClicked::CreateSP(this,&SMarketTerminal::OpenApp,EApp::Management))];
        Screen->AddSlot().AutoHeight().Padding(27,0,20,11)[Tabs];
        auto Main=SNew(SVerticalBox);
        if(App==EApp::Market && Section==ESection::Products)
        {
            auto Filters=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,8,0)
                [
                    SAssignNew(Search,SSearchBox).Tag(TEXT("Terminal.Search")).Style(&SearchStyle()).HintText(Tx(TEXT("Rechercher un produit…")))
                    .InitialText(Tx(Query)).DelayChangeNotificationsWhileTyping(false)
                    .OnTextChanged_Lambda([this](const FText& S){Query=S.ToString();RebuildCatalog();})
                ];
            const TCHAR* Names[]={TEXT("Tout"),TEXT("Étagère"),TEXT("Réfrigérateur"),TEXT("Congélateur")};
            const FName Tags[]={TEXT("Terminal.Filter.All"),TEXT("Terminal.Filter.Dry"),TEXT("Terminal.Filter.Fridge"),TEXT("Terminal.Filter.Freezer")};
            for(int32 I=0;I<4;++I)
            {
                const int32 Value=I-1;
                auto B=WordButton(Tags[I],Tx(Names[I]),FOnClicked::CreateSP(this,&SMarketTerminal::SetFilter,Value),Field,Paper,FMargin(9,6));
                B->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda([this,Value](){return FSlateColor(Filter==Value?Field:Card);}));
                Filters->AddSlot().AutoWidth().Padding(3,0,0,0)[B];
            }
            Main->AddSlot().AutoHeight().Padding(0,1,0,12)[Filters];
        }
        Main->AddSlot().FillHeight(1)
            [SNew(SScrollBox).ScrollBarVisibility(EVisibility::Visible)+SScrollBox::Slot()[SAssignNew(Catalog,SVerticalBox)]];
        auto Body=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Main];
        if(App==EApp::Market)
        {
            Body->AddSlot().AutoWidth()
            [
                SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(308.f*CartFraction);})
                .Visibility_Lambda([this](){return CartFraction>.001f || bCartOpen?EVisibility::Visible:EVisibility::Collapsed;})
                .Clipping(EWidgetClipping::ClipToBoundsAlways)
                [
                    SNew(SBox).WidthOverride(308).HAlign(HAlign_Fill).Padding(8,0,0,0)
                    [Flat(FLinearColor(0,0,0,.32f),Panel(Raised,SAssignNew(Cart,SVerticalBox),FMargin(14)),FMargin(3,0,0,2))]
                ]
            ];
        }
        Screen->AddSlot().FillHeight(1).Padding(27,0,16,5)[Body];
        RebuildCatalog(); RebuildCart();
    }
    Screen->AddSlot().AutoHeight().Padding(27,3,18,8)
        [SNew(STextBlock).Text_Lambda([this](){return Tx(Status);}).Visibility_Lambda([this](){return Status.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})
        .ColorAndOpacity_Lambda([this](){return FSlateColor(bStatusError?Red:Green);}).Font(Font(12))];
    auto Tasks=SNew(SHorizontalBox);
    auto Task=[&](FName ControlId,const TCHAR* Caption,EApp Next,ESymbol Icon)
    {
        Tasks->AddSlot().AutoWidth().Padding(0,0,4,0)
            [Button(ControlId,IconText(Icon,Tx(Caption),11,Next==App?Paper:Muted),FOnClicked::CreateSP(this,&SMarketTerminal::OpenApp,Next),Next==App?Field:Card,FMargin(10,4))];
    };
    Task(TEXT("Terminal.Task.Desktop"),TEXT("Bureau"),EApp::Desktop,ESymbol::Desktop);
    if(bMarketOpened) Task(TEXT("Terminal.Task.Market"),TEXT("Marché"),EApp::Market,ESymbol::Market);
    if(bManagementOpened) Task(TEXT("Terminal.Task.Management"),TEXT("Gestion"),EApp::Management,ESymbol::Management);
    Tasks->AddSlot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)
        [Text(Tx(App==EApp::Market?TEXT("A / clic  Ajouter     ·     Q / E  Onglet     ·     Espace  Commander     ·     Échap  Quitter"):
            TEXT("Échap  Quitter")),11,Muted)];
    Taskbar->AddSlot().AutoHeight()[Tasks];
}

TSharedRef<SWidget> SMarketTerminal::DesktopView()
{
    using namespace MarketTerminalUI;
    auto Tiles=SNew(SHorizontalBox);
    auto Tile=[this,&Tiles](EApp Which,ESymbol I,const TCHAR* Title,const TCHAR* Detail,FName ControlId)
    {
        auto Content=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Symbol(I,Paper,44)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,18,0,4)[Text(Tx(Title),22,Paper,TEXT("Bold"))]
            +SVerticalBox::Slot().AutoHeight()[Text(Tx(Detail),13,Muted)];
        Tiles->AddSlot().AutoWidth().Padding(0,0,12,0)[SNew(SBox).WidthOverride(255)
            [Button(ControlId,Content,FOnClicked::CreateSP(this,&SMarketTerminal::OpenApp,Which),Raised,FMargin(20,18))]];
    };
    Tile(EApp::Market,ESymbol::Market,TEXT("Marché"),TEXT("Produits et mobilier"),TEXT("Terminal.Desktop.Market"));
    Tile(EApp::Management,ESymbol::Management,TEXT("Gestion"),TEXT("Licences et personnel"),TEXT("Terminal.Desktop.Management"));
    return SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)[Text(Tx(TEXT("Applications")),15,Muted)]
        +SVerticalBox::Slot().AutoHeight()[Tiles];
}
void SMarketTerminal::Tick(const FGeometry& G,double Now,float Delta)
{
    SCompoundWidget::Tick(G,Now,Delta);
    CartFraction=FMath::FInterpConstantTo(CartFraction,bCartOpen?1.f:0.f,Delta,5.5f);
}
FReply SMarketTerminal::OpenApp(EApp Next)
{
    App=Next; bMarketOpened|=Next==EApp::Market; bManagementOpened|=Next==EApp::Management;
    Status.Reset(); RebuildWindow();
    return FReply::Handled().SetUserFocus(AsShared(),EFocusCause::SetDirectly);
}
FReply SMarketTerminal::OpenSection(ESection Next){ Section=Next; return OpenApp(EApp::Market); }
FReply SMarketTerminal::SetFilter(int32 Value){Filter=Value; Selected.Reset();RebuildCatalog();return FReply::Handled();}
FReply SMarketTerminal::ToggleCart(){bCartOpen=!bCartOpen;return FReply::Handled();}
FReply SMarketTerminal::CloseNow(){Close.ExecuteIfBound();return FReply::Handled();}
void SMarketTerminal::SetStatus(FString Message,bool bError){Status=MoveTemp(Message);bStatusError=bError;}
FReply SMarketTerminal::OnPreviewKeyDown(const FGeometry& G,const FKeyEvent& K)
{
    const FKey Key=K.GetKey();
    if(Key==EKeys::Escape) return CloseNow();
    if(Search.IsValid() && (Search->HasKeyboardFocus() || Search->HasFocusedDescendants())) return FReply::Unhandled();
    if(App==EApp::Market && !K.IsRepeat())
    {
        if(Key==EKeys::Q || Key==EKeys::E) return OpenSection(Section==ESection::Products?ESection::Furniture:ESection::Products);
        if(Key==EKeys::A && Section==ESection::Products && Selected.IsSet()) return AddSelected(*Selected);
        if(Key==EKeys::A && Section==ESection::Furniture) return AddFurniture(SelectedFurniture);
        if(Key==EKeys::SpaceBar) return Submit();
    }
    return SCompoundWidget::OnPreviewKeyDown(G,K);
}
FText SMarketTerminal::Balance() const { return Shop.IsValid()?MarketTerminalUI::Tx(MarketTerminalUI::Euros(Shop->Economy().Get().Cash)):FText::GetEmpty(); }
FText SMarketTerminal::Time() const { return Shop.IsValid()?Shop->TerminalClock():FText::GetEmpty(); }
FText SMarketTerminal::Level() const { return Shop.IsValid()?MarketTerminalUI::Tx(FString::Printf(TEXT("NIVEAU %lld"),Shop->Economy().ShopLevel())):FText::GetEmpty(); }
