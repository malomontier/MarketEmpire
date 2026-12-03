#pragma once
#include <cstdint>
#include <array>
#include <algorithm>
#include <algorithm>
#include <initializer_list>
#include <optional>
#include <vector>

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
enum class Furniture : std::uint8_t { Shelf=0, Fridge=1, Freezer=2, Checkout=3, ReserveRack=4 };
inline constexpr std::array<Furniture,5> FurnitureCatalog={Furniture::Shelf,Furniture::Fridge,Furniture::Freezer,Furniture::Checkout,Furniture::ReserveRack};
using FurnitureContents=std::array<Amount,FurnitureCatalog.size()>;
inline constexpr std::size_t Index(Furniture Kind) { return static_cast<std::size_t>(Kind); }
inline constexpr Amount FurniturePrice(Furniture Kind)
{
    switch(Kind)
    {
        case Furniture::Shelf: return 2500;
        case Furniture::Fridge: return 6000;
        case Furniture::Freezer: return 9000;
        case Furniture::Checkout: return 10000;
        case Furniture::ReserveRack: return 4000;
    }
    return 0;
}
inline constexpr Amount FurnitureResale(Furniture Kind) { return FurniturePrice(Kind)/2; }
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
struct GroundParcel { Product SKU=Product::Cereals; Amount Count=0; bool Empty=false; BoxCategory Box=BoxCategory::Medium; };
inline constexpr int ReserveBays=4;
inline constexpr int MaxRackStack=4;
inline constexpr int RackCapacity(BoxCategory Category)
{
    switch(Category)
    {
        case BoxCategory::Tiny: return 4;
        case BoxCategory::Small: return 3;
        case BoxCategory::Medium: return 2;
        case BoxCategory::Large: return 1;
    }
    return 0;
}
struct ReserveStack
{
    Product SKU=Product::Cereals;
    std::array<Amount,MaxRackStack> Boxes{};
    int Size=0;
    BoxCategory Box=BoxCategory::Medium;
    bool operator==(const ReserveStack& Other) const { return Size==Other.Size && SKU==Other.SKU && Boxes==Other.Boxes && Box==Other.Box; }
};
struct ReserveStock
{
    std::vector<ReserveStack> Bays=std::vector<ReserveStack>(ReserveBays);
    int EmployeeBay=-1;
    Amount EmployeeUnits=0;
    bool operator==(const ReserveStock& Other) const
    {
        return EmployeeBay==Other.EmployeeBay && EmployeeUnits==Other.EmployeeUnits && Bays==Other.Bays;
    }
};
inline bool NeedsRestocking(int Units,int Capacity) { return Capacity>0 && Units*4<Capacity*3; }
struct State
{
    Amount Cash = 0;
    Amount Orders = 0;
    Amount Pending = 0;
    Amount Carried = 0;
    Amount Shelf = 0;
    Amount Sold = 0;
    Amount CheckoutReceipts=0;
    Amount Reputation=100;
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
    BoxCategory CarriedBox=BoxCategory::Medium;
    BoxCategory DroppedBox=BoxCategory::Medium;
    std::array<Product,DeliveryLimit-1> PendingTail{};
    std::size_t PendingTailCount=0;
    std::array<GroundParcel,GroundLimit-1> GroundTail{};
    std::size_t GroundTailCount=0;
    Amount DeliveryFeesPaid=0;
    bool ExpansionLicense=false;
    bool ExpansionLicensePaid=false;
    ReserveStock Reserve;
    FurnitureContents FurnitureOrders{};
    FurnitureContents FurnitureSold{};
    FurnitureContents NativeFurnitureSold{};
    std::array<Furniture,DeliveryLimit> FurnitureQueue{};
    std::size_t FurnitureQueueCount=0;
};
inline Amount ReceivedFurniture(const State& Inventory,Furniture Kind)
{
    if(Index(Kind)>=FurnitureCatalog.size() || Inventory.FurnitureQueueCount>DeliveryLimit) return -1;
    const auto Ordered=Inventory.FurnitureOrders[Index(Kind)], Sold=Inventory.FurnitureSold[Index(Kind)];
    if(Ordered<0 || Ordered>Limit || Sold<0 || Sold>Ordered) return -1;
    Amount Received=Ordered-Sold;
    for(std::size_t I=0;I<Inventory.FurnitureQueueCount;++I) if(Inventory.FurnitureQueue[I]==Kind) --Received;
    return Received;
}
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
    bool CashierUnlocked() const { return ShopLevel()>=2 && S.CheckoutReceipts>=5; }
    void AdjustReputation(int Delta) { S.Reputation=std::clamp<Amount>(S.Reputation+Delta,0,100); }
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
    std::size_t PendingFurniture() const { return S.FurnitureQueueCount; }
    std::size_t PendingParcels() const { return PendingCartons()+PendingFurniture(); }
    Amount ReceivedFurniture(Furniture Kind) const
    {
        return Market::ReceivedFurniture(S,Kind);
    }
    bool ReceiveFurniture(Furniture& Out,std::size_t Parcel=0)
    {
        if(Parcel>=S.FurnitureQueueCount) return false;
        Out=S.FurnitureQueue[Parcel];
        if(Out==Furniture::ReserveRack) S.Reserve.Bays.resize(S.Reserve.Bays.size()+ReserveBays);
        RemoveFurnitureParcel(Parcel);
        return true;
    }
    bool SellReceivedFurniture(Furniture Kind,int RackOrdinal=-1)
    {
        if(ReceivedFurniture(Kind)<=0) return false;
        if(Kind==Furniture::ReserveRack)
        {
            if(RackOrdinal<0 || RackOrdinal>=ReceivedFurniture(Kind)) return false;
            const int First=(RackOrdinal+1)*ReserveBays;
            if(!CanRemoveRack(First)) return false;
            S.Reserve.Bays.erase(S.Reserve.Bays.begin()+First,S.Reserve.Bays.begin()+First+ReserveBays);
            if(S.Reserve.EmployeeBay>=First+ReserveBays) S.Reserve.EmployeeBay-=ReserveBays;
        }
        ++S.FurnitureSold[Index(Kind)];
        S.Cash+=FurnitureResale(Kind);
        return true;
    }
    bool SellQueuedFurniture(std::size_t Parcel)
    {
        if(Parcel>=S.FurnitureQueueCount) return false;
        const auto Kind=S.FurnitureQueue[Parcel];
        RemoveFurnitureParcel(Parcel);
        ++S.FurnitureSold[Index(Kind)];
        S.Cash+=FurnitureResale(Kind);
        return true;
    }
    bool SellNativeFurniture(Furniture Kind)
    {
        if(Index(Kind)>=FurnitureCatalog.size() || S.NativeFurnitureSold[Index(Kind)] ||
            (Kind==Furniture::ReserveRack && !CanRemoveRack(0))) return false;
        S.NativeFurnitureSold[Index(Kind)]=1;
        S.Cash+=FurnitureResale(Kind);
        return true;
    }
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
    Amount CartonCapacity(Product P,BoxCategory Box) const
    {
        const auto UnitLimit=CartonCapacity(P), BoxLimit=BoxCapacity(Box);
        return UnitLimit<BoxLimit?UnitLimit:BoxLimit;
    }
    bool CanStoreBox(int Bay) const
    {
        if(!UsableReserveBay(Bay) || Bay==S.Reserve.EmployeeBay || !S.Carried) return false;
        const auto& Stack=S.Reserve.Bays[Bay];
        return (!Stack.Size || (Stack.SKU==S.CarriedProduct && Stack.Box==S.CarriedBox)) && Stack.Size<RackCapacity(S.CarriedBox);
    }
    bool StoreBox(int Bay)
    {
        if(!CanStoreBox(Bay)) return false;
        auto& Stack=S.Reserve.Bays[Bay];
        Stack.SKU=S.CarriedProduct;
        Stack.Box=S.CarriedBox;
        Stack.Boxes[Stack.Size++]=S.Carried;
        S.Carried=0;
        S.CarriedProduct=Product::Cereals;
        S.CarriedBox=BoxCategory::Medium;
        return true;
    }
    bool RetrieveBox(int Bay)
    {
        if(!UsableReserveBay(Bay) || Bay==S.Reserve.EmployeeBay || HasCartonInHands()) return false;
        auto& Stack=S.Reserve.Bays[Bay];
        if(!Stack.Size) return false;
        S.Carried=Stack.Boxes[--Stack.Size];
        S.CarriedProduct=Stack.SKU;
        S.CarriedBox=Stack.Box;
        Stack.Boxes[Stack.Size]=0;
        if(!Stack.Size) Stack={};
        return true;
    }
    bool EmployeeTakeBox(int Bay)
    {
        if(S.Reserve.EmployeeBay!=-1 || !UsableReserveBay(Bay)) return false;
        auto& Stack=S.Reserve.Bays[Bay];
        if(!Stack.Size) return false;
        S.Reserve.EmployeeBay=Bay;
        S.Reserve.EmployeeUnits=Stack.Boxes[--Stack.Size];
        Stack.Boxes[Stack.Size]=0;
        return true;
    }
    bool EmployeePlaceUnit(Product SKU)
    {
        const int Bay=S.Reserve.EmployeeBay;
        if(Bay<0 || !S.Reserve.EmployeeUnits || S.Reserve.Bays[Bay].SKU!=SKU) return false;
        --S.Reserve.EmployeeUnits;
        AddShelfUnit(SKU);
        return true;
    }
    bool EmployeeReleaseBox()
    {
        const int Bay=S.Reserve.EmployeeBay;
        if(Bay<0) return false;
        auto& Stack=S.Reserve.Bays[Bay];
        if(S.Reserve.EmployeeUnits) Stack.Boxes[Stack.Size++]=S.Reserve.EmployeeUnits;
        if(!Stack.Size) Stack={};
        S.Reserve.EmployeeUnits=0;
        S.Reserve.EmployeeBay=-1;
        return true;
    }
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
        if(Candidate.CheckoutReceipts<0 || Candidate.CheckoutReceipts>Candidate.Sold ||
            Candidate.Reputation<0 || Candidate.Reputation>100) return false;
        if (!R.Valid() || Candidate.Orders < 0 || Candidate.Orders > Limit || Candidate.Sold < 0 || Candidate.Sold > Limit ||
            Candidate.Pending < 0 || (Candidate.Pending && Candidate.Pending != CartonCapacity(Candidate.PendingProduct)) ||
            Candidate.PendingTailCount>Candidate.PendingTail.size() || (Candidate.PendingTailCount && !Candidate.Pending) ||
            !BoxCapacity(Candidate.CarriedBox) || Candidate.Carried < 0 || Candidate.Carried > CartonCapacity(Candidate.CarriedProduct,Candidate.CarriedBox) ||
            Candidate.GroundTailCount>Candidate.GroundTail.size() || (Candidate.GroundTailCount && !Candidate.Dropped && !Candidate.EmptyDroppedCarton) ||
            !BoxCapacity(Candidate.DroppedBox) || Candidate.Dropped < 0 || Candidate.Dropped > CartonCapacity(Candidate.DroppedProduct,Candidate.DroppedBox) ||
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
            if(!ValidProduct(Box.SKU) || !BoxCapacity(Box.Box) || Box.Count<0 || Box.Count>CartonCapacity(Box.SKU,Box.Box) ||
                (Box.Empty ? (Box.Count!=0 || Box.SKU!=Product::Cereals || !Candidate.Orders) : Box.Count==0)) return false;
            OnFloor[Index(Box.SKU)]+=Box.Count;
        }
        const auto& Reserve=Candidate.Reserve;
        const auto InstalledRacks=Market::ReceivedFurniture(Candidate,Furniture::ReserveRack);
        if(InstalledRacks<0 || Reserve.Bays.size()!=std::size_t((1+InstalledRacks)*ReserveBays)) return false;
        if(Reserve.EmployeeBay < -1 || Reserve.EmployeeBay>=int(Reserve.Bays.size()) || Reserve.EmployeeUnits<0 ||
            (Reserve.EmployeeBay<0 && Reserve.EmployeeUnits)) return false;
        BasketContents InReserve{};
        for(int Bay=0;Bay<int(Reserve.Bays.size());++Bay)
        {
            const auto& Stack=Reserve.Bays[Bay];
            const bool Leased=Bay==Reserve.EmployeeBay;
            if(Bay<ReserveBays && Candidate.NativeFurnitureSold[Index(Furniture::ReserveRack)] && (Stack.Size || Leased)) return false;
            if(!ValidProduct(Stack.SKU) || !BoxCapacity(Stack.Box) || Stack.Size<0 || Stack.Size>RackCapacity(Stack.Box)-int(Leased)
                || (!Stack.Size && !Leased && (Stack.SKU!=Product::Cereals || Stack.Box!=BoxCategory::Medium))) return false;
            const auto Capacity=CartonCapacity(Stack.SKU,Stack.Box);
            for(int I=0;I<MaxRackStack;++I)
            {
                const auto Units=Stack.Boxes[I];
                if(I<Stack.Size ? Units<=0 || Units>Capacity : Units!=0) return false;
                InReserve[Index(Stack.SKU)]+=Units;
            }
            if(Leased)
            {
                if(Reserve.EmployeeUnits>Capacity || !Orders[Index(Stack.SKU)]) return false;
                InReserve[Index(Stack.SKU)]+=Reserve.EmployeeUnits;
            }
        }
        Amount Ordered=0, Purchasing=0, PendingUnits=0, FloorUnits=0, ReserveUnits=0;
        for(Product P:Catalog)
        {
            const Amount Units=Orders[Index(P)]*CartonCapacity(P);
            PendingUnits+=InDelivery[Index(P)]; FloorUnits+=OnFloor[Index(P)];
            ReserveUnits+=InReserve[Index(P)];
            const Amount Situated=Stock[Index(P)]+Sold[Index(P)]+InDelivery[Index(P)]
                +(Candidate.CarriedProduct==P?Candidate.Carried:0)+OnFloor[Index(P)]+InReserve[Index(P)];
            if(Units!=Situated) return false;
            Ordered+=Units;
            Purchasing+=Orders[Index(P)]*OrderCost(P);
        }
        if (Ordered>Limit || Ordered!=PendingUnits+Candidate.Carried+FloorUnits+ReserveUnits+Candidate.Shelf+Candidate.Sold)
            return false;
        if ((!Candidate.Pending && Candidate.PendingProduct!=Product::Cereals) ||
            (!Candidate.Carried && Candidate.CarriedProduct!=Product::Cereals) ||
            (!Candidate.Dropped && Candidate.DroppedProduct!=Product::Cereals) ||
            (!Candidate.Carried && !Candidate.EmptyCarriedCarton && Candidate.CarriedBox!=BoxCategory::Medium) ||
            (!Candidate.Dropped && !Candidate.EmptyDroppedCarton && Candidate.DroppedBox!=BoxCategory::Medium) ||
            (Candidate.EmptyCarriedCarton && (Candidate.Carried || !Candidate.Orders)) ||
            (Candidate.EmptyDroppedCarton && (Candidate.Dropped || !Candidate.Orders)))
            return false;
        const Amount HistoricalMin=R.UnitPrice<MinimumPrice()?R.UnitPrice:MinimumPrice();
        for(const Amount PriceOverride : {Candidate.CerealPrice,Candidate.ColaPrice})
            if(PriceOverride && (PriceOverride<MinimumPrice() || PriceOverride>Limit)) return false;
        if(Candidate.GrossSales<Candidate.Sold*HistoricalMin || Candidate.GrossSales>Candidate.Sold*Limit) return false;
        if(Candidate.FurnitureQueueCount>DeliveryLimit ||
            Candidate.PendingTailCount+std::size_t(Candidate.Pending!=0)+Candidate.FurnitureQueueCount>DeliveryLimit) return false;
        FurnitureContents Waiting{};
        for(std::size_t I=0;I<Candidate.FurnitureQueueCount;++I)
        {
            const auto Kind=Candidate.FurnitureQueue[I];
            if(Index(Kind)>=Waiting.size()) return false;
            ++Waiting[Index(Kind)];
        }
        Amount ParcelsPurchased=Candidate.Orders;
        Amount FurnitureProceeds=0;
        for(const auto Kind:FurnitureCatalog)
        {
            const auto N=Candidate.FurnitureOrders[Index(Kind)];
            if(N<Waiting[Index(Kind)] || N>Limit) return false;
            const auto Sales=Candidate.FurnitureSold[Index(Kind)], Native=Candidate.NativeFurnitureSold[Index(Kind)];
            if(Sales<0 || Sales>N-Waiting[Index(Kind)] || (Native!=0 && Native!=1)) return false;
            FurnitureProceeds+=(Sales+Native)*FurnitureResale(Kind);
            ParcelsPurchased+=N;
            Purchasing+=N*FurniturePrice(Kind);
        }
        if(Candidate.DeliveryFeesPaid<0 || Candidate.DeliveryFeesPaid>ParcelsPurchased*Limit) return false;
        const Amount Expected = R.InitialCash - Purchasing - Candidate.DeliveryFeesPaid + Candidate.GrossSales + FurnitureProceeds - (Candidate.Upgraded ? R.UpgradeCost : 0);
        if ((Candidate.ExpansionLicensePaid && (!Candidate.ExpansionLicense || Candidate.Sold<12)) || Candidate.Cash != Expected-(Candidate.ExpansionLicensePaid?ExpansionPrice:0)) return false;
        S = Candidate;
        return true;
    }
    Result Order(Product P=Product::Cereals)
    {
        if (!R.Valid() || !ValidProduct(P)) return Result::InvalidRules;
        if (PendingParcels()>=DeliveryLimit) return Result::DeliveryWaiting;
        if (S.Cash < OrderCost(P)) return Result::InsufficientFunds;
        Amount Ordered=S.Pending+S.Carried+S.Dropped+S.Shelf+S.Sold;
        for(std::size_t I=0;I<S.PendingTailCount;++I) Ordered+=CartonCapacity(S.PendingTail[I]);
        for(std::size_t I=0;I<S.GroundTailCount;++I) Ordered+=S.GroundTail[I].Count;
        Ordered+=S.Reserve.EmployeeUnits;
        for(const auto& Stack:S.Reserve.Bays) for(int I=0;I<Stack.Size;++I) Ordered+=Stack.Boxes[I];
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
        return QuoteBatch(Lines,FurnitureContents{},EachFee,N,Subtotal);
    }
    Result QuoteBatch(const BasketContents& Lines,const FurnitureContents& Fixtures,Amount EachFee,Amount& N,Amount& Subtotal) const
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
        for(const auto Kind:FurnitureCatalog)
        {
            const auto Count=Fixtures[Index(Kind)];
            if(Count<0 || Count>Amount(BatchLimit) || S.FurnitureOrders[Index(Kind)]+Count>Limit) return Result::LimitReached;
            N+=Count;
            Subtotal+=Count*FurniturePrice(Kind);
        }
        if(!N) return Result::NoDelivery;
        if(N>Amount(BatchLimit)) return Result::LimitReached;
        if(N+PendingParcels()>DeliveryLimit) return Result::DeliveryWaiting;
        if(Subtotal+N*EachFee>S.Cash) return Result::InsufficientFunds;
        return Result::Ok;
    }
    Result OrderBatch(const BasketContents& Lines,Amount EachFee)
    {
        return OrderBatch(Lines,FurnitureContents{},EachFee);
    }
    Result OrderBatch(const BasketContents& Lines,const FurnitureContents& Fixtures,Amount EachFee)
    {
        Amount N=0, Subtotal=0;
        const auto Check=QuoteBatch(Lines,Fixtures,EachFee,N,Subtotal);
        if(Check!=Result::Ok) return Check;
        Ledger Next=*this;
        for(Product P:Catalog)
            for(Amount I=0;I<Lines[Index(P)];++I)
            {
                const auto Step=Next.Order(P);
                if(Step!=Result::Ok) return Step;
            }
        for(const auto Kind:FurnitureCatalog)
        {
            const auto Count=Fixtures[Index(Kind)];
            Next.S.FurnitureOrders[Index(Kind)]+=Count;
            Next.S.Cash-=Count*FurniturePrice(Kind);
            for(Amount I=0;I<Count;++I) Next.S.FurnitureQueue[Next.S.FurnitureQueueCount++]=Kind;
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
        S.CarriedBox=BoxForProduct(S.CarriedProduct);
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
        S.CarriedBox=BoxCategory::Medium;
        return true;
    }
    Result Drop()
    {
        if (!HasCartonInHands()) return Result::EmptyHands;
        if (GroundCartons()>=GroundLimit) return Result::GroundOccupied;
        if(HasCartonOnGround()) S.GroundTail[S.GroundTailCount++]={S.CarriedProduct,S.Carried,S.EmptyCarriedCarton,S.CarriedBox};
        else { S.EmptyDroppedCarton=S.EmptyCarriedCarton; S.Dropped=S.Carried; S.DroppedProduct=S.CarriedProduct; S.DroppedBox=S.CarriedBox; }
        S.EmptyCarriedCarton=false;
        S.Carried = 0; S.CarriedProduct=Product::Cereals; S.CarriedBox=BoxCategory::Medium;
        return Result::Ok;
    }
    Result PickupDropped(std::size_t Index=0)
    {
        if (HasCartonInHands()) return Result::HandsFull;
        if (Index>=GroundCartons()) return Result::NoGroundCarton;
        const GroundParcel Parcel=Index ? S.GroundTail[Index-1] : GroundParcel{S.DroppedProduct,S.Dropped,S.EmptyDroppedCarton,S.DroppedBox};
        S.EmptyCarriedCarton=Parcel.Empty; S.Carried=Parcel.Count; S.CarriedProduct=Parcel.SKU;
        S.CarriedBox=Parcel.Box;
        if(!Index)
        {
            const GroundParcel Head=S.GroundTailCount ? S.GroundTail[0] : GroundParcel{};
            S.Dropped=Head.Count; S.DroppedProduct=Head.SKU; S.EmptyDroppedCarton=Head.Empty; S.DroppedBox=Head.Box;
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
        AddShelfUnit(S.CarriedProduct);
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
        if(S.Carried>=CartonCapacity(P,S.CarriedBox)) return Result::CartonFull;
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
        return SellBasket(Items,std::nullopt);
    }
    Result SellBasket(const BasketContents& Items,std::optional<Amount> AcceptedTotal)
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
        const Amount Revenue=AcceptedTotal?*AcceptedTotal:BasketTotal(Items);
        if(Revenue<Total*MinimumPrice() || Revenue>Total*Limit) return Result::InvalidRules;
        S.Shelf-=Total; S.Sold+=Total; S.Cash+=Revenue; S.GrossSales+=Revenue;
        ++S.CheckoutReceipts;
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
        if (!S.Upgraded || S.Orders != 0 || S.Cash >= R.PackCost ||
            S.FurnitureOrders!=FurnitureContents{} || S.NativeFurnitureSold!=FurnitureContents{}) return false;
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
        for(const auto& Stack:S.Reserve.Bays)
            for(int I=0;I<Stack.Size;++I) StockRevenue+=Stack.Boxes[I]*Price(Stack.SKU);
        if(S.Reserve.EmployeeBay>=0) StockRevenue+=S.Reserve.EmployeeUnits*Price(S.Reserve.Bays[S.Reserve.EmployeeBay].SKU);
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
private:
    bool UsableReserveBay(int Bay) const
    {
        return Bay>=0 && std::size_t(Bay)<S.Reserve.Bays.size() && (Bay>=ReserveBays || !S.NativeFurnitureSold[Index(Furniture::ReserveRack)]);
    }
    bool CanRemoveRack(int First) const
    {
        if(S.Reserve.EmployeeBay>=First && S.Reserve.EmployeeBay<First+ReserveBays) return false;
        for(int I=First;I<First+ReserveBays;++I) if(S.Reserve.Bays[I].Size) return false;
        return true;
    }
    void RemoveFurnitureParcel(std::size_t Parcel)
    {
        for(std::size_t I=Parcel+1;I<S.FurnitureQueueCount;++I) S.FurnitureQueue[I-1]=S.FurnitureQueue[I];
        S.FurnitureQueue[--S.FurnitureQueueCount]=Furniture::Shelf;
    }
    void AddShelfUnit(Product P)
    {
        ++S.Shelf;
        if(P==Product::Cola) ++S.ColaShelf;
        else if(P!=Product::Cereals) ++S.Extra[Index(P)-2].Shelf;
    }
};
}
