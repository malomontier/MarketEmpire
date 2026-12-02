#pragma once
#include <cstdint>
#include <array>
#include <initializer_list>

namespace Market
{
using Amount = std::int64_t;
constexpr Amount Limit = 1000000;
enum class Product : std::uint8_t { Cereals=0, Cola=1, Orange=2, CitronVert=3, EauSource=4, ThePeche=5, EauMinerale=6, EauSourcePack6=7, EauMineralePack6=8 };
inline constexpr std::size_t ProductCount=9;
inline constexpr std::size_t DeliveryLimit=16;
inline constexpr std::size_t BatchLimit=10;
inline constexpr std::size_t GroundLimit=16;
inline constexpr Product Catalog[]={Product::Cereals,Product::Cola,Product::Orange,Product::CitronVert,Product::EauSource,Product::ThePeche,Product::EauMinerale,Product::EauSourcePack6,Product::EauMineralePack6};
static_assert(sizeof(Catalog)/sizeof(Product)==ProductCount);
inline constexpr std::size_t Index(Product P) {return static_cast<std::size_t>(P);}
inline constexpr bool IsSixPack(Product P) { return P==Product::EauSourcePack6 || P==Product::EauMineralePack6; }
using BasketContents=std::array<Amount,ProductCount>;
struct ExtraProduct { Amount Shelf=0, Orders=0, Sold=0, Price=0; };
enum class BoxCategory : std::uint8_t { Tiny, Small, Medium, Large };
inline BoxCategory BoxForProduct(Product P)
{
    switch(P)
    {
        case Product::Cereals:
        case Product::Cola:
        case Product::Orange:
        case Product::CitronVert:
        case Product::EauSource:
        case Product::ThePeche:
        case Product::EauMinerale: return BoxCategory::Medium;
        case Product::EauSourcePack6:
        case Product::EauMineralePack6: return BoxCategory::Large;
    }
    return BoxCategory::Large;
}
inline bool ValidProduct(Product P) { return Index(P)<ProductCount; }
struct Rules
{
    Amount InitialCash = 3000;
    Amount PackSize = 12;
    Amount PackCost = 1200;
    Amount UnitPrice = 180;
    Amount BaseCapacity = 12;
    Amount ExpandedCapacity = 24;
    Amount UpgradeCost = 2500;
    bool Valid() const
    {
        return InitialCash >= 0 && InitialCash <= Limit && PackSize > 0 && PackSize <= 24 &&
            PackCost > 0 && PackCost <= InitialCash && UnitPrice > 0 && UnitPrice <= Limit &&
            BaseCapacity > 0 && BaseCapacity <= 24 && ExpandedCapacity > BaseCapacity &&
            ExpandedCapacity <= 48 && UpgradeCost > 0 && UpgradeCost <= Limit;
    }
};
struct GroundParcel { Product SKU=Product::Cereals; Amount Count=0; bool Empty=false; };
struct State
{
    Amount Cash = 0;
    Amount Orders = 0;
    Amount Pending = 0;
    Amount Carried = 0;
    Amount Shelf = 0;
    Amount Sold = 0;
    bool Upgraded = false;
    Amount Dropped = 0;
    Amount ColaShelf = 0;
    Amount ColaOrders = 0;
    Amount ColaSold = 0;
    std::array<ExtraProduct,ProductCount-2> Extra{};
    Amount GrossSales = 0;
    Amount CerealPrice = 0;
    Amount ColaPrice = 0;
    Product PendingProduct = Product::Cereals;
    Product CarriedProduct = Product::Cereals;
    Product DroppedProduct = Product::Cereals;
    bool EmptyCarriedCarton = false;
    bool EmptyDroppedCarton = false;
    std::array<Product,DeliveryLimit-1> PendingTail{};
    std::size_t PendingTailCount=0;
    std::array<GroundParcel,GroundLimit-1> GroundTail{};
    std::size_t GroundTailCount=0;
    Amount DeliveryFeesPaid=0;
    bool ExpansionLicense=false;
    bool ExpansionLicensePaid=false;
};
enum class Result { Ok, InvalidRules, InsufficientFunds, DeliveryWaiting, HandsFull, NoDelivery, ShelfFull, EmptyHands, NoStock, AlreadyUpgraded, KeepOrderReserve, LimitReached, GroundOccupied, NoGroundCarton, WrongProduct, CartonFull, LicenseLocked };
class Ledger
{
    Rules R;
    State S;
public:
    explicit Ledger(Rules In = {}) : R(In) { Reset(); }
    void Reset() { S = {}; S.Cash = R.Valid() ? R.InitialCash : 0; }
    Amount Price(Product P) const
    {
        if(!ValidProduct(P)) return 0;
        const Amount Override=P==Product::Cereals?S.CerealPrice:P==Product::Cola?S.ColaPrice:S.Extra[Index(P)-2].Price;
        return Override?Override:DefaultPrice(P);
    }
    Amount DefaultPrice(Product P) const { return IsSixPack(P)?360:R.UnitPrice; }
    Amount OrderCost(Product P) const { return IsSixPack(P)?240:R.PackCost; }
    static constexpr Amount ExpansionPrice=1500;
    static constexpr Amount ExpansionLevel=2;
    Amount ShopLevel() const { return 1+S.Sold/12; }
    bool Unlocked(Product P) const { return ValidProduct(P) && (Index(P)<=2 || S.ExpansionLicense); }
    Result BuyExpansion()
    {
        if(S.ExpansionLicense) return Result::AlreadyUpgraded;
        if(ShopLevel()<ExpansionLevel) return Result::LicenseLocked;
        if(S.Cash<ExpansionPrice) return Result::InsufficientFunds;
        S.ExpansionLicense=true; S.ExpansionLicensePaid=true; S.Cash-=ExpansionPrice; return Result::Ok;
    }
    Amount MinimumPrice() const { return 1; }
    Amount UnitCost(Product P) const { const Amount N=CartonCapacity(P); return N?(OrderCost(P)+N-1)/N:0; }
    bool HasCartonInHands() const { return S.Carried || S.EmptyCarriedCarton; }
    bool HasCartonOnGround() const { return S.Dropped || S.EmptyDroppedCarton; }
    std::size_t GroundCartons() const { return (HasCartonOnGround()?1:0)+S.GroundTailCount; }
    Amount ReferencePrice(Product P) const
    {
        const Amount Cycle=(S.Orders+Amount(Index(P)*2))%7;
        return DefaultPrice(P)*(94+Cycle*2)/100;
    }
    bool AcceptsMarketPrice(Product P) const { return ValidProduct(P) && Price(P)*100<=ReferencePrice(P)*112; }
    bool SetPrice(Product P, Amount Cents)
    {
        if(!ValidProduct(P) || Cents<MinimumPrice() || Cents>Limit) return false;
        (P==Product::Cereals?S.CerealPrice:P==Product::Cola?S.ColaPrice:S.Extra[Index(P)-2].Price)=Cents==DefaultPrice(P)?0:Cents;
        return true;
    }
    Amount BasketTotal(Amount Cereals, Amount Cola) const { return Cereals*Price(Product::Cereals)+Cola*Price(Product::Cola); }
    Amount BasketTotal(const BasketContents& Items) const
    {
        Amount Sum=0; for(Product P:Catalog) Sum+=Items[Index(P)]*Price(P); return Sum;
    }
    const State& Get() const { return S; }
    std::size_t PendingCartons() const { return (S.Pending?1:0)+S.PendingTailCount; }
    const Rules& GetRules() const { return R; }
    Amount BoxCapacity(BoxCategory Box) const
    {
        switch(Box)
        {
            case BoxCategory::Tiny: return 18;
            case BoxCategory::Small: return 6;
            case BoxCategory::Medium: return R.PackSize;
            case BoxCategory::Large: return 1;
        }
        return 0;
    }
    Amount CartonCapacity(Product P) const { return ValidProduct(P)?BoxCapacity(BoxForProduct(P)):0; }
    Amount Capacity() const { return S.Upgraded ? R.ExpandedCapacity : R.BaseCapacity; }
    Amount ShelfCount(Product P) const
    {
        if(!ValidProduct(P)) return 0;
        if(P==Product::Cola) return S.ColaShelf;
        if(P!=Product::Cereals) return S.Extra[Index(P)-2].Shelf;
        Amount Dry=S.Shelf-S.ColaShelf; for(const auto& E:S.Extra) Dry-=E.Shelf; return Dry;
    }
    bool Restore(const State& Candidate,bool bUsePhysicalSlots=false)
    {
        if (!R.Valid() || Candidate.Orders < 0 || Candidate.Orders > Limit || Candidate.Sold < 0 || Candidate.Sold > Limit ||
            Candidate.Pending < 0 || (Candidate.Pending && Candidate.Pending != CartonCapacity(Candidate.PendingProduct)) ||
            Candidate.PendingTailCount>Candidate.PendingTail.size() || (Candidate.PendingTailCount && !Candidate.Pending) ||
            Candidate.Carried < 0 || Candidate.Carried > CartonCapacity(Candidate.CarriedProduct) ||
            Candidate.GroundTailCount>Candidate.GroundTail.size() || (Candidate.GroundTailCount && !Candidate.Dropped && !Candidate.EmptyDroppedCarton) ||
            Candidate.Dropped < 0 || Candidate.Dropped > CartonCapacity(Candidate.DroppedProduct) ||
            Candidate.Shelf < 0 || Candidate.ColaShelf < 0 || Candidate.ColaShelf > Candidate.Shelf ||
            Candidate.ColaOrders < 0 || Candidate.ColaOrders > Candidate.Orders ||
            Candidate.ColaSold < 0 || Candidate.ColaSold > Candidate.Sold ||
            !ValidProduct(Candidate.PendingProduct) || !ValidProduct(Candidate.CarriedProduct) || !ValidProduct(Candidate.DroppedProduct) ||
            (!bUsePhysicalSlots && Candidate.Shelf > (Candidate.Upgraded ? R.ExpandedCapacity : R.BaseCapacity)) || Candidate.Cash < 0)
            return false;
        Amount TypedShelf=Candidate.ColaShelf, TypedSold=Candidate.ColaSold, TypedOrders=Candidate.ColaOrders;
        for(const auto& E:Candidate.Extra)
        {
            if(E.Shelf<0 || E.Shelf>Candidate.Shelf || E.Orders<0 || E.Orders>Candidate.Orders ||
                E.Sold<0 || E.Sold>Candidate.Sold || (E.Price&&(E.Price<MinimumPrice()||E.Price>Limit))) return false;
            TypedShelf+=E.Shelf; TypedSold+=E.Sold; TypedOrders+=E.Orders;
        }
        if(TypedShelf>Candidate.Shelf||TypedSold>Candidate.Sold||TypedOrders>Candidate.Orders) return false;
        BasketContents Stock={Candidate.Shelf-TypedShelf,Candidate.ColaShelf};
        BasketContents Sold={Candidate.Sold-TypedSold,Candidate.ColaSold};
        BasketContents Orders={Candidate.Orders-TypedOrders,Candidate.ColaOrders};
        for(std::size_t I=2;I<ProductCount;++I)
        {
            Stock[I]=Candidate.Extra[I-2].Shelf;
            Sold[I]=Candidate.Extra[I-2].Sold;
            Orders[I]=Candidate.Extra[I-2].Orders;
        }
        BasketContents InDelivery{};
        InDelivery[Index(Candidate.PendingProduct)]=Candidate.Pending;
        for(std::size_t I=0;I<Candidate.PendingTailCount;++I)
        {
            const auto P=Candidate.PendingTail[I];
            if(!ValidProduct(P)) return false;
            InDelivery[Index(P)]+=CartonCapacity(P);
        }
        BasketContents OnFloor{};
        OnFloor[Index(Candidate.DroppedProduct)]=Candidate.Dropped;
        for(std::size_t I=0;I<Candidate.GroundTailCount;++I)
        {
            const auto& Box=Candidate.GroundTail[I];
            if(!ValidProduct(Box.SKU) || Box.Count<0 || Box.Count>CartonCapacity(Box.SKU) ||
                (Box.Empty ? (Box.Count!=0 || Box.SKU!=Product::Cereals || !Candidate.Orders) : Box.Count==0)) return false;
            OnFloor[Index(Box.SKU)]+=Box.Count;
        }
        Amount Ordered=0, Purchasing=0, PendingUnits=0, FloorUnits=0;
        for(Product P:Catalog)
        {
            const Amount Units=Orders[Index(P)]*CartonCapacity(P);
            PendingUnits+=InDelivery[Index(P)]; FloorUnits+=OnFloor[Index(P)];
            const Amount Situated=Stock[Index(P)]+Sold[Index(P)]+InDelivery[Index(P)]
                +(Candidate.CarriedProduct==P?Candidate.Carried:0)+OnFloor[Index(P)];
            if(Units!=Situated) return false;
            Ordered+=Units;
            Purchasing+=Orders[Index(P)]*OrderCost(P);
        }
        if (Ordered>Limit || Ordered!=PendingUnits+Candidate.Carried+FloorUnits+Candidate.Shelf+Candidate.Sold)
            return false;
        if ((!Candidate.Pending && Candidate.PendingProduct!=Product::Cereals) ||
            (!Candidate.Carried && Candidate.CarriedProduct!=Product::Cereals) ||
            (!Candidate.Dropped && Candidate.DroppedProduct!=Product::Cereals) ||
            (Candidate.EmptyCarriedCarton && (Candidate.Carried || !Candidate.Orders)) ||
            (Candidate.EmptyDroppedCarton && (Candidate.Dropped || !Candidate.Orders)))
            return false;
        const Amount HistoricalMin=R.UnitPrice<MinimumPrice()?R.UnitPrice:MinimumPrice();
        for(const Amount PriceOverride : {Candidate.CerealPrice,Candidate.ColaPrice})
            if(PriceOverride && (PriceOverride<MinimumPrice() || PriceOverride>Limit)) return false;
        if(Candidate.GrossSales<Candidate.Sold*HistoricalMin || Candidate.GrossSales>Candidate.Sold*Limit) return false;
        if(Candidate.DeliveryFeesPaid<0 || Candidate.DeliveryFeesPaid>Candidate.Orders*Limit) return false;
        const Amount Expected = R.InitialCash - Purchasing - Candidate.DeliveryFeesPaid + Candidate.GrossSales - (Candidate.Upgraded ? R.UpgradeCost : 0);
        if ((Candidate.ExpansionLicensePaid && (!Candidate.ExpansionLicense || Candidate.Sold<12)) || Candidate.Cash != Expected-(Candidate.ExpansionLicensePaid?ExpansionPrice:0)) return false;
        S = Candidate;
        return true;
    }
    Result Order(Product P=Product::Cereals)
    {
        if (!R.Valid() || !ValidProduct(P)) return Result::InvalidRules;
        if (PendingCartons()>=DeliveryLimit) return Result::DeliveryWaiting;
        if (S.Cash < OrderCost(P)) return Result::InsufficientFunds;
        Amount Ordered=S.Pending+S.Carried+S.Dropped+S.Shelf+S.Sold;
        for(std::size_t I=0;I<S.PendingTailCount;++I) Ordered+=CartonCapacity(S.PendingTail[I]);
        for(std::size_t I=0;I<S.GroundTailCount;++I) Ordered+=S.GroundTail[I].Count;
        if (S.Orders>=Limit || Ordered+CartonCapacity(P)>Limit) return Result::LimitReached;
        S.Cash -= OrderCost(P); ++S.Orders;
        if(S.Pending) S.PendingTail[S.PendingTailCount++]=P;
        else { S.Pending=CartonCapacity(P); S.PendingProduct=P; }
        if(P==Product::Cola) ++S.ColaOrders;
        else if(P!=Product::Cereals) ++S.Extra[Index(P)-2].Orders;
        return Result::Ok;
    }
    Result QuoteBatch(const BasketContents& Lines,Amount EachFee,Amount& N,Amount& Subtotal) const
    {
        N=0; Subtotal=0;
        if(!R.Valid() || EachFee<0 || EachFee>Limit) return Result::InvalidRules;
        for(Product P:Catalog)
        {
            const Amount Count=Lines[Index(P)];
            if(Count<0 || Count>Amount(BatchLimit)) return Result::LimitReached;
            if(Count && !Unlocked(P)) return Result::LicenseLocked;
            N+=Count;
            Subtotal+=Count*OrderCost(P);
        }
        if(!N) return Result::NoDelivery;
        if(N>Amount(BatchLimit)) return Result::LimitReached;
        if(N+PendingCartons()>DeliveryLimit) return Result::DeliveryWaiting;
        if(Subtotal+N*EachFee>S.Cash) return Result::InsufficientFunds;
        return Result::Ok;
    }
    Result OrderBatch(const BasketContents& Lines,Amount EachFee)
    {
        Amount N=0, Subtotal=0;
        const auto Check=QuoteBatch(Lines,EachFee,N,Subtotal);
        if(Check!=Result::Ok) return Check;
        Ledger Next=*this;
        for(Product P:Catalog)
            for(Amount I=0;I<Lines[Index(P)];++I)
            {
                const auto Step=Next.Order(P);
                if(Step!=Result::Ok) return Step;
            }
        Next.S.Cash-=N*EachFee;
        Next.S.DeliveryFeesPaid+=N*EachFee;
        *this=Next;
        return Result::Ok;
    }
    Result Pickup()
    {
        if (S.Carried) return Result::HandsFull;
        if (!S.Pending) return Result::NoDelivery;
        S.EmptyCarriedCarton = false;
        S.Carried=S.Pending; S.CarriedProduct=S.PendingProduct;
        if(S.PendingTailCount)
        {
            S.PendingProduct=S.PendingTail[0]; S.Pending=CartonCapacity(S.PendingProduct);
            for(std::size_t I=1;I<S.PendingTailCount;++I) S.PendingTail[I-1]=S.PendingTail[I];
            S.PendingTail[--S.PendingTailCount]=Product::Cereals;
        }
        else { S.Pending=0; S.PendingProduct=Product::Cereals; }
        return Result::Ok;
    }
    bool RecycleEmptyCarton()
    {
        if(S.Carried || !S.EmptyCarriedCarton) return false;
        S.EmptyCarriedCarton=false;
        return true;
    }
    Result Drop()
    {
        if (!HasCartonInHands()) return Result::EmptyHands;
        if (GroundCartons()>=GroundLimit) return Result::GroundOccupied;
        if(HasCartonOnGround()) S.GroundTail[S.GroundTailCount++]={S.CarriedProduct,S.Carried,S.EmptyCarriedCarton};
        else { S.EmptyDroppedCarton=S.EmptyCarriedCarton; S.Dropped=S.Carried; S.DroppedProduct=S.CarriedProduct; }
        S.EmptyCarriedCarton=false;
        S.Carried = 0; S.CarriedProduct=Product::Cereals;
        return Result::Ok;
    }
    Result PickupDropped(std::size_t Index=0)
    {
        if (S.Carried) return Result::HandsFull;
        if (Index>=GroundCartons()) return Result::NoGroundCarton;
        const GroundParcel Parcel=Index ? S.GroundTail[Index-1] : GroundParcel{S.DroppedProduct,S.Dropped,S.EmptyDroppedCarton};
        S.EmptyCarriedCarton=Parcel.Empty; S.Carried=Parcel.Count; S.CarriedProduct=Parcel.SKU;
        if(!Index)
        {
            const GroundParcel Head=S.GroundTailCount ? S.GroundTail[0] : GroundParcel{};
            S.Dropped=Head.Count; S.DroppedProduct=Head.SKU; S.EmptyDroppedCarton=Head.Empty;
        }
        if(S.GroundTailCount)
        {
            for(std::size_t I=Index>0?Index-1:0;I+1<S.GroundTailCount;++I) S.GroundTail[I]=S.GroundTail[I+1];
            S.GroundTail[--S.GroundTailCount]={};
        }
        return Result::Ok;
    }
    Result RestockOne(bool bUsePhysicalSlots=false)
    {
        if (!S.Carried) return Result::EmptyHands;
        if (!bUsePhysicalSlots && S.Shelf >= Capacity()) return Result::ShelfFull;
        ++S.Shelf;
        if(S.CarriedProduct==Product::Cola) ++S.ColaShelf;
        else if(S.CarriedProduct!=Product::Cereals) ++S.Extra[Index(S.CarriedProduct)-2].Shelf;
        if(--S.Carried==0) { S.CarriedProduct=Product::Cereals; S.EmptyCarriedCarton=true; }
        return Result::Ok;
    }
    Result Restock()
    {
        if (!S.Carried) return Result::EmptyHands;
        if (S.Shelf >= Capacity()) return Result::ShelfFull;
        const Amount Space = Capacity() - S.Shelf;
        const Amount Transfer = S.Carried < Space ? S.Carried : Space;
        S.Carried -= Transfer; S.Shelf += Transfer;
        if(S.CarriedProduct==Product::Cola) S.ColaShelf+=Transfer;
        else if(S.CarriedProduct!=Product::Cereals) S.Extra[Index(S.CarriedProduct)-2].Shelf+=Transfer;
        if(!S.Carried) { S.CarriedProduct=Product::Cereals; S.EmptyCarriedCarton=true; }
        return Result::Ok;
    }
    Result WithdrawOne(Product P)
    {
        if(!ValidProduct(P)) return Result::InvalidRules;
        if(!HasCartonInHands()) return Result::EmptyHands;
        if(S.Carried && S.CarriedProduct!=P) return Result::WrongProduct;
        if(S.Carried>=CartonCapacity(P)) return Result::CartonFull;
        if(!ShelfCount(P)) return Result::NoStock;
        --S.Shelf;
        if(P==Product::Cola) --S.ColaShelf;
        else if(P!=Product::Cereals) --S.Extra[Index(P)-2].Shelf;
        S.CarriedProduct=P; ++S.Carried; S.EmptyCarriedCarton=false;
        return Result::Ok;
    }
    Result SellBasket(Amount Cereal, Amount Cola)
    {
        return SellBasket(BasketContents{Cereal,Cola});
    }
    Result SellBasket(const BasketContents& Items)
    {
        if(!R.Valid()) return Result::InvalidRules;
        Amount Total=0;
        for(Product P:Catalog)
        {
            const Amount N=Items[Index(P)];
            if(N<0) return Result::InvalidRules;
            if(N>ShelfCount(P)) return Result::NoStock;
            Total+=N;
        }
        if(!Total) return Result::NoStock;
        if(S.Sold+Total>Limit) return Result::LimitReached;
        const Amount Revenue=BasketTotal(Items);
        S.Shelf-=Total; S.Sold+=Total; S.Cash+=Revenue; S.GrossSales+=Revenue;
        S.ColaShelf-=Items[1]; S.ColaSold+=Items[1];
        for(std::size_t I=2;I<ProductCount;++I){ S.Extra[I-2].Shelf-=Items[I]; S.Extra[I-2].Sold+=Items[I]; }
        return Result::Ok;
    }
    Result Sell(Product P)
    {
        if (!ValidProduct(P)) return Result::InvalidRules;
        BasketContents Items{}; Items[Index(P)]=1; return SellBasket(Items);
    }
    Result Sell() { for(Product P:Catalog) if(ShelfCount(P)>0) return Sell(P); return Result::NoStock; }
    bool UndoBlockedOpeningUpgrade()
    {
        if (!S.Upgraded || S.Orders != 0 || S.Cash >= R.PackCost) return false;
        S.Cash += R.UpgradeCost;
        S.Upgraded = false;
        return true;
    }
    Result UpgradeCheck() const
    {
        if (!R.Valid()) return Result::InvalidRules;
        if (S.Upgraded) return Result::AlreadyUpgraded;
        if (S.Cash < R.UpgradeCost) return Result::InsufficientFunds;
        Amount StockRevenue=S.Pending*Price(S.PendingProduct)+S.Carried*Price(S.CarriedProduct)+S.Dropped*Price(S.DroppedProduct);
        for(std::size_t I=0;I<S.PendingTailCount;++I) StockRevenue+=CartonCapacity(S.PendingTail[I])*Price(S.PendingTail[I]);
        for(std::size_t I=0;I<S.GroundTailCount;++I) StockRevenue+=S.GroundTail[I].Count*Price(S.GroundTail[I].SKU);
        for(Product P:Catalog) StockRevenue+=ShelfCount(P)*Price(P);
        if (S.Cash - R.UpgradeCost + StockRevenue < R.PackCost) return Result::KeepOrderReserve;
        return Result::Ok;
    }
    Result Upgrade()
    {
        const Result Check = UpgradeCheck();
        if (Check != Result::Ok) return Check;
        S.Cash -= R.UpgradeCost; S.Upgraded = true;
        return Result::Ok;
    }
};
}
