#pragma once
#include "CoreMinimal.h"
#include "MarketLedger.h"

namespace Market
{
enum class Storage : uint8 { Shelf=0, Fridge=1, Freezer=2 };
inline constexpr int32 StorageCount=3;

struct ProductData
{
    Product Id;
    Storage StorageType;
    const TCHAR* Name;
    const TCHAR* Mesh;
    FVector FallbackDimensions;
    BoxCategory Box;
    double DisplayHeight;
};

inline ProductData Definition(Product P)
{
    if(P==Product::EauMineralePack6)
        return {P,Storage::Shelf,TEXT("PACK MIN\u00C9RALE 6 x 50 cl"),TEXT("SM_ME_EauMineralePack6"),FVector(13.,19.43,22.965),BoxForProduct(P),22.965};
    if(P==Product::EauSourcePack6)
        return {P,Storage::Shelf,TEXT("PACK EAU 6 x 50 cl"),TEXT("SM_ME_EauSourcePack6"),FVector(13.,19.43,22.965),BoxForProduct(P),22.965};
    if(P==Product::EauSource)
        return {P,Storage::Fridge,TEXT("EAU DE SOURCE 50 cl"),TEXT("SM_ME_EauSourceV2"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    if(P==Product::ThePeche)
        return {P,Storage::Fridge,TEXT("TH\u00C9 P\u00CACHE 50 cl"),TEXT("SM_ME_ThePeche_Archive"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    if(P==Product::EauMinerale)
        return {P,Storage::Fridge,TEXT("EAU MIN\u00C9RALE 50 cl"),TEXT("SM_ME_EauMinerale_Archive"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    if(P==Product::Orange)
        return {P,Storage::Fridge,TEXT("ORANGE 50 cl"),TEXT("SM_ME_Orange_Archive"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    if(P==Product::CitronVert)
        return {P,Storage::Fridge,TEXT("CITRON VERT 50 cl"),TEXT("SM_ME_CitronVert_Archive"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    if(P==Product::Cola)
        return {P,Storage::Fridge,TEXT("COLA 50 cl"),TEXT("SM_ME_Cola_Archive"),FVector(6.4,6.4,20.5),BoxForProduct(P),20.5};
    check(P==Product::Cereals);
    return {P,Storage::Shelf,TEXT("C\u00C9R\u00C9ALES"),TEXT("SM_ME_Cereales"),FVector(6.5,16.,24.6),BoxForProduct(P),24.6};
}

struct ShelfSlot
{
    int32 AssignedProductID=INDEX_NONE;
    int32 Count=0;
    bool Accepts(Product P) const { return ValidProduct(P) && (AssignedProductID==INDEX_NONE || AssignedProductID==int32(P)); }
    bool Assigned() const { return AssignedProductID!=INDEX_NONE; }
    bool Place(Product P,int32 Capacity)
    {
        if(!Accepts(P)||Count>=Capacity) return false;
        AssignedProductID=int32(P);
        ++Count;
        return true;
    }
    bool Withdraw()
    {
        if(!Assigned() || Count<=0) return false;
        --Count;
        return true;
    }
    bool RemoveLabel()
    {
        if(!Assigned()||Count!=0) return false;
        AssignedProductID=INDEX_NONE;
        return true;
    }
    bool operator==(const ShelfSlot&) const = default;
};
inline constexpr int32 Lanes=4, Decks=4, SlotsPerFixture=Lanes*Decks;
}
