#include "MarketFixture.h"
#include "../MarketPricePanel.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketSlotLock, "MarketEmpire.Reassort.SlotLock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMarketSlotLock::RunTest(const FString&)
{
    using namespace Market;
    ShelfSlot Left, Right;
    TestTrue(TEXT("First article assigns the lane"),Left.Place(Product::Cereals,2));
    TestTrue(TEXT("Adjacent lane independent"),Right.Place(Product::Cola,1));
    TestFalse(TEXT("Wrong SKU refused even with spare volume"),Left.Place(Product::Cola,2));
    TestFalse(TEXT("Cannot remove labels under stock"),Left.RemoveLabel());
    TestTrue(TEXT("Second matching article may be added"),Left.Place(Product::Cereals,2));
    TestFalse(TEXT("Grid capacity enforced"),Left.Place(Product::Cereals,2));
    TestTrue(TEXT("Withdraw last unit while keeping the assigned SKU"),Left.Withdraw()&&Left.Withdraw()&&!Left.Withdraw());
    TestTrue(TEXT("Label still visible at zero"),Left.Assigned());
    TestFalse(TEXT("Empty is not unassigned"),Left.Place(Product::Cola,2));
    TestTrue(TEXT("Explicit remove allows reassignment"),Left.RemoveLabel()&&Left.Place(Product::Cola,2));
    for(auto P:{Product::Cereals,Product::Cola})
    {
        const auto Grid=AMarketFixture::GridCapacity(P);
        TestTrue(TEXT("Shelf has measurable width height and depth"),Grid.X>0 && Grid.Y>0 && Grid.Z>=3);
        TestTrue(TEXT("Migrated lanes can hold original stock"),AMarketFixture::SlotCapacity(P)>=3);
    }
    Ledger L;
    TestTrue(TEXT("Existing carton sizes and defined categories"),L.CartonCapacity(Product::Cereals)==12
        && L.CartonCapacity(Product::Cola)==12 && L.BoxCapacity(BoxCategory::Tiny)==18
        && L.BoxCapacity(BoxCategory::Small)==6 && L.BoxCapacity(BoxCategory::Large)==1);
    TestTrue(TEXT("Stock cereals"),L.Order()==Result::Ok&&L.Pickup()==Result::Ok&&L.Restock()==Result::Ok);
    TestTrue(TEXT("Per-SKU price"),L.SetPrice(Product::Cereals,210)&&L.Price(Product::Cola)==180);
    TestTrue(TEXT("Cash at actual paid price"),L.Sell(Product::Cereals)==Result::Ok&&L.Get().GrossSales==210&&L.Get().Cash==2010);
    TestTrue(TEXT("Second price leaves earlier revenue intact"),L.SetPrice(Product::Cereals,220)&&L.Get().GrossSales==210);
    TestTrue(TEXT("Conservation accepts changed prices"),Ledger{}.Restore(L.Get()));
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Test world"),W)) return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    auto* Rack=W->SpawnActor<AMarketFixture>();
    auto* Frozen=W->SpawnActor<AMarketFixture>();
    Rack->ConfigureStation(int32(EMarketStation::Shelf));
    Frozen->ConfigureStation(int32(EMarketStation::Freezer));
    TestTrue(TEXT("Frozen furniture has a distinct storage class"),Frozen->StorageType().IsSet()
        && *Frozen->StorageType()==Storage::Freezer && !Frozen->Compatible(Product::Cereals) && !Frozen->Compatible(Product::Cola));
    auto* Chilled=W->SpawnActor<AMarketFixture>();
    Chilled->ConfigureStation(int32(EMarketStation::Chiller));
    const auto Pack=Product::EauSourcePack6;
    TestTrue(TEXT("Six-pack is dry only; individual bottle remains chilled"),
        Rack->Compatible(Pack)&&!Chilled->Compatible(Pack)&&Chilled->Compatible(Product::EauSource)
        && !Rack->Compatible(Product::EauSource) && AMarketFixture::SlotCapacity(Pack)>0
        && L.CartonCapacity(Pack)==1);
    const auto Mineral=Product::EauMineralePack6;
    TestTrue(TEXT("Mineral six-pack is dry, not interchangeable with spring water"),
        Rack->Compatible(Mineral)&&!Chilled->Compatible(Mineral)&&L.CartonCapacity(Mineral)==1&&L.Price(Mineral)==360);
    ShelfSlot SpringCell;
    TestTrue(TEXT("Shelf labels keep both packs distinct"),SpringCell.Place(Pack,2)&&!SpringCell.Place(Mineral,2));
    const auto PackGrid=AMarketFixture::GridCapacity(Pack);
    const auto FirstPack=Rack->SlotItemTarget(0,0,Pack);
    const auto NextPackRow=Rack->SlotItemTarget(0,PackGrid.X,Pack);
    TestTrue(TEXT("Six-packs also fill from back to front at their measured size"),
        PackGrid.Z>1 && FirstPack.X>NextPackRow.X
        && FMath::IsNearlyEqual(Market::Definition(Pack).DisplayHeight,22.965,.01));
    TArray<ShelfSlot> Slots; Slots.SetNum(SlotsPerFixture);
    Slots[0]={int32(Product::Cereals),0};
    Slots[1]={int32(Product::Cereals),1};
    const auto TagAt=[&](int32 At)
    {
        TArray<UTextRenderComponent*> Text; Rack->GetComponents(Text);
        const FName Expected(*FString::Printf(TEXT("ShelfPrice_%02d"),At));
        return Text.FindByPredicate([&](const auto* T){return T->GetFName()==Expected;})?
            *Text.FindByPredicate([&](const auto* T){return T->GetFName()==Expected;}):nullptr;
    };
    const auto Grid=AMarketFixture::GridCapacity(Product::Cereals);
    const auto First=Rack->SlotItemTarget(0,0,Product::Cereals);
    const auto Second=Rack->SlotItemTarget(0,1,Product::Cereals);
    const auto NextDepth=Rack->SlotItemTarget(0,Grid.X,Product::Cereals);
    TestTrue(TEXT("Rear first and across from left to right"),First.X>NextDepth.X && First.Y<Second.Y);
    TestTrue(TEXT("No carton cannot withdraw"),Ledger{}.WithdrawOne(Product::Cereals)==Result::EmptyHands);
    Ledger Parcel;
    TestTrue(TEXT("Empty carton still in hands, and may be dropped and retrieved"),
        Parcel.Order()==Result::Ok&&Parcel.Pickup()==Result::Ok&&Parcel.Restock()==Result::Ok
        &&Parcel.HasCartonInHands()&&!Parcel.Get().Carried&&Parcel.Drop()==Result::Ok&&Parcel.HasCartonOnGround()
        &&Parcel.PickupDropped()==Result::Ok&&Parcel.HasCartonInHands());
    TestTrue(TEXT("Withdraw preserves units, preserves SKU and blocks the wrong one"),
        Parcel.WithdrawOne(Product::Cereals)==Result::Ok&&Parcel.Get().Carried==1
        &&Parcel.Get().Shelf==11&&Parcel.WithdrawOne(Product::Cola)==Result::WrongProduct&&Ledger{}.Restore(Parcel.Get()));
    TestTrue(TEXT("Below-cost sale is allowed, above-market quote can be refused"),
        Parcel.SetPrice(Product::Cereals,50)&&Parcel.AcceptsMarketPrice(Product::Cereals)
        &&Parcel.Sell(Product::Cereals)==Result::Ok&&Ledger{}.Restore(Parcel.Get())
        &&Parcel.SetPrice(Product::Cereals,400)&&!Parcel.AcceptsMarketPrice(Product::Cereals));
    int64 Cents=0;
    TestTrue(TEXT("French price accepts comma and dot"),
        SMarketPricePanel::Parse(TEXT("1,95"),Cents)&&Cents==195&&SMarketPricePanel::Parse(TEXT("1.2"),Cents)&&Cents==120);
    TestFalse(TEXT("Reject empty, fractional cent and malformed prices"),
        SMarketPricePanel::Parse(TEXT(""),Cents)||SMarketPricePanel::Parse(TEXT("2,999"),Cents)||SMarketPricePanel::Parse(TEXT("1,2.0"),Cents));
    Rack->DisplaySlots(Slots,L);
    const auto* A=TagAt(0); const auto* B=TagAt(1); const auto* Empty=TagAt(2);
    if(!A||!B||!Empty) return false;
    TestTrue(TEXT("Empty assignment retains its price tag and its neighbor shares the SKU price"),
        A->IsVisible() && B->IsVisible() && !Empty->IsVisible()
        && A->Text.ToString().EndsWith(TEXT("2,20 EUR")) && B->Text.ToString()==A->Text.ToString()
        && A->TextRenderColor==FColor(151,38,28) && B->TextRenderColor==FColor(37,34,29));
    TestTrue(TEXT("Price tag target differs from the volume above it"),
        Rack->PriceTagAt(A->GetComponentLocation())==0 && Rack->PriceTagAt(Rack->SlotItemTarget(0,0,Product::Cereals))==INDEX_NONE);
    TestTrue(TEXT("The two lanes target independently"),
        Rack->ShelfSlotAt(Rack->SlotItemTarget(0,0,Product::Cereals))==0
        && Rack->ShelfSlotAt(Rack->SlotItemTarget(1,0,Product::Cereals))==1);
    TestTrue(TEXT("Clear zero-stock assignment"),Slots[0].RemoveLabel());
    Rack->DisplaySlots(Slots,L);
    TestTrue(TEXT("Only that label disappears"),!A->IsVisible()&&B->IsVisible());
    return true;
}
#endif
